#include "TreeRenderer.h"

#include <algorithm>
#include <string>
#include <vector>

namespace {

struct LayoutConfig {
    int scale;
    int padX;
    int padY;
    int siblingGap;
    int levelGap;
    int margin;
};

LayoutConfig configFor(int scale) {
    scale = std::max(1, std::min(3, scale));
    return { scale, 5 * scale, 4 * scale, 9 * scale, 15 * scale, 8 * scale };
}

int scaledValue(int value, float zoom) {
    return static_cast<int>(value * zoom + 0.5f);
}

struct LayoutNode {
    const ASTNode* node = nullptr;
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    int subtreeX = 0;
    int subtreeW = 0;
    std::vector<LayoutNode> children;
};

int measure(LayoutNode& layout, BitmapFont& font, const LayoutConfig& cfg) {
    const std::string label = nodeLabel(layout.node);
    layout.w = font.textWidth(label, cfg.scale) + 2 * cfg.padX;
    layout.h = font.glyphHeight(cfg.scale) + 2 * cfg.padY;

    int childTotal = 0;
    for (const ASTNode* child : layout.node->children) {
        if (child == nullptr) {
            continue;
        }
        layout.children.emplace_back();
        layout.children.back().node = child;
        childTotal += measure(layout.children.back(), font, cfg);
    }
    if (!layout.children.empty()) {
        childTotal += cfg.siblingGap * (static_cast<int>(layout.children.size()) - 1);
    }

    layout.subtreeW = std::max(layout.w, childTotal);
    return layout.subtreeW;
}

void place(LayoutNode& layout, int left, int depth, int levelHeight,
           const LayoutConfig& cfg) {
    layout.subtreeX = left;
    layout.y = cfg.margin + depth * levelHeight;
    layout.x = left + (layout.subtreeW - layout.w) / 2;

    if (layout.children.empty()) {
        return;
    }

    int childTotal = 0;
    for (const LayoutNode& child : layout.children) {
        childTotal += child.subtreeW;
    }
    childTotal += cfg.siblingGap * (static_cast<int>(layout.children.size()) - 1);

    int cursor = left + (layout.subtreeW - childTotal) / 2;
    for (LayoutNode& child : layout.children) {
        place(child, cursor, depth + 1, levelHeight, cfg);
        cursor += child.subtreeW + cfg.siblingGap;
    }
}

LayoutNode buildLayout(BitmapFont& font, const ASTNode* root,
                       const LayoutConfig& cfg) {
    LayoutNode layout;
    layout.node = root;
    measure(layout, font, cfg);
    place(layout, cfg.margin, 0, layout.h + cfg.levelGap, cfg);
    return layout;
}

void collectExtent(const LayoutNode& layout, int& contentW, int& contentH) {
    contentW = std::max(contentW, layout.subtreeX + layout.subtreeW);
    contentH = std::max(contentH, layout.y + layout.h);
    for (const LayoutNode& child : layout.children) {
        collectExtent(child, contentW, contentH);
    }
}

void drawConnectors(SDL_Renderer* renderer, const LayoutNode& layout,
                    int originX, int originY, SDL_Color color, float zoom) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    const int parentX =
        originX + scaledValue(layout.x, zoom) + scaledValue(layout.w, zoom) / 2;
    const int parentY =
        originY + scaledValue(layout.y + layout.h, zoom);

    for (const LayoutNode& child : layout.children) {
        const int childX =
            originX + scaledValue(child.x, zoom) + scaledValue(child.w, zoom) / 2;
        const int childY = originY + scaledValue(child.y, zoom);
        SDL_RenderDrawLine(renderer, parentX, parentY, childX, childY);
        drawConnectors(renderer, child, originX, originY, color, zoom);
    }
}

void drawNodeBoxes(SDL_Renderer* renderer, BitmapFont& font,
                   const LayoutNode& layout, int originX, int originY,
                   const LayoutConfig& cfg, float zoom) {
    SDL_Rect box = { originX + scaledValue(layout.x, zoom),
                     originY + scaledValue(layout.y, zoom),
                     scaledValue(layout.w, zoom), scaledValue(layout.h, zoom) };

    SDL_Color fill = { 236, 240, 248, 255 };
    SDL_Color border = { 86, 100, 128, 255 };
    if (layout.node->children.empty()) {
        fill = SDL_Color{ 228, 244, 234, 255 };
        border = SDL_Color{ 70, 140, 96, 255 };
    }

    SDL_SetRenderDrawColor(renderer, fill.r, fill.g, fill.b, fill.a);
    SDL_RenderFillRect(renderer, &box);
    SDL_SetRenderDrawColor(renderer, border.r, border.g, border.b, border.a);
    SDL_RenderDrawRect(renderer, &box);

    const std::string label = nodeLabel(layout.node);
    const int textW = scaledValue(font.textWidth(label, cfg.scale), zoom);
    const int textH = scaledValue(font.glyphHeight(cfg.scale), zoom);
    const int textX = box.x + (box.w - textW) / 2;
    const int textY = box.y + (box.h - textH) / 2;
    SDL_RenderSetScale(renderer, zoom, zoom);
    font.drawText(renderer, static_cast<int>(textX / zoom),
                  static_cast<int>(textY / zoom), label, cfg.scale,
                  SDL_Color{ 38, 42, 52, 255 });
    SDL_RenderSetScale(renderer, 1.0f, 1.0f);

    for (const LayoutNode& child : layout.children) {
        drawNodeBoxes(renderer, font, child, originX, originY, cfg, zoom);
    }
}

} // namespace

TreeMetrics measureSyntaxTree(BitmapFont& font, const ASTNode* root, int scale) {
    if (root == nullptr) {
        return { 0, 0 };
    }
    const LayoutConfig cfg = configFor(scale);
    const LayoutNode layout = buildLayout(font, root, cfg);

    int contentW = 0;
    int contentH = 0;
    collectExtent(layout, contentW, contentH);
    return { contentW + cfg.margin, contentH + cfg.margin };
}

void renderSyntaxTree(SDL_Renderer* renderer,
                      BitmapFont& font,
                      const ASTNode* root,
                      const SDL_Rect& area,
                      int scrollX,
                      int scrollY,
                      int scale,
                      float zoom) {
    if (renderer == nullptr) {
        return;
    }

    SDL_Rect clip = area;
    SDL_RenderSetClipRect(renderer, &clip);

    SDL_SetRenderDrawColor(renderer, 250, 250, 252, 255);
    SDL_RenderFillRect(renderer, &area);

    SDL_SetRenderDrawColor(renderer, 228, 230, 236, 255);
    const int grid = 24;
    for (int x = area.x; x < area.x + area.w; x += grid) {
        for (int y = area.y; y < area.y + area.h; y += grid) {
            SDL_RenderDrawPoint(renderer, x, y);
        }
    }

    const LayoutConfig cfg = configFor(scale);
    const float drawZoom = std::max(0.1f, zoom);
    if (root == nullptr) {
        const std::string message = "No syntax tree yet.";
        const int textW = font.textWidth(message, cfg.scale);
        font.drawText(renderer, area.x + (area.w - textW) / 2,
                      area.y + area.h / 2, message, cfg.scale,
                      SDL_Color{ 120, 124, 134, 255 });
        SDL_RenderSetClipRect(renderer, nullptr);
        return;
    }

    const LayoutNode layout = buildLayout(font, root, cfg);

    int contentW = 0;
    int contentH = 0;
    collectExtent(layout, contentW, contentH);
    contentW += cfg.margin;
    contentH += cfg.margin;

    const int viewW = scaledValue(contentW, drawZoom);
    const int viewH = scaledValue(contentH, drawZoom);
    const int maxScrollX = std::max(0, viewW - area.w);
    const int maxScrollY = std::max(0, viewH - area.h);
    scrollX = std::max(0, std::min(scrollX, maxScrollX));
    scrollY = std::max(0, std::min(scrollY, maxScrollY));

    const int offsetX = (viewW <= area.w) ? (area.w - viewW) / 2 : -scrollX;
    const int offsetY = (viewH <= area.h) ? (area.h - viewH) / 2 : -scrollY;
    const int originX = area.x + offsetX;
    const int originY = area.y + offsetY;

    drawConnectors(renderer, layout, originX, originY,
                   SDL_Color{ 150, 156, 170, 255 }, drawZoom);
    drawNodeBoxes(renderer, font, layout, originX, originY, cfg, drawZoom);

    SDL_RenderSetClipRect(renderer, nullptr);
}
