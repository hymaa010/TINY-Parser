// ===========================================================================
// GuiApp.cpp  --  OWNER: MEMBER 6 (GUI)
//
// A small immediate-mode desktop GUI built directly on SDL2. Window, textboxes,
// buttons, scrolling, clipboard paste, TokenLoader, the Parser pipeline and the
// generic tree renderer are all integrated. Only the grammar functions owned by
// Members 1-6 remain as honest TODO errors.
//
// Member 6 owns this file but should not need to change it while completing
// parseFactor(); Member 4 helps verify that the rendered tree matches the AST.
// ===========================================================================

#include "GuiApp.h"

#include <SDL.h>

#include <algorithm>
#include <string>
#include <vector>

#include "AST.h"
#include "Parser.h"
#include "Token.h"
#include "TokenLoader.h"
#include "TreeRenderer.h"
#include "UiFont.h"

namespace {

const int kPad = 12;
const int kScale = 2;
const int kWindowMargin = 16;

enum class Tone { Neutral, Good, Bad };

struct GuiState {
    std::string tokenText;
    std::string filePath;
    std::string status;
    std::string errorText;
    Tone tone;

    ASTNode* root;
    int focus;              // 0 = none, 1 = token box, 2 = file path
    size_t tokenCaret;
    size_t pathCaret;
    int tokenScroll;
    int treeScrollX;
    int treeScrollY;
    float treeZoom;
    int splitLeftW;
    bool treePanning;
    bool resizing;
    int panLastX;
    int panLastY;

    GuiState()
        : tokenText(
              "x, IDENTIFIER\n"
              ":=, ASSIGN\n"
              "4, NUMBER\n"),
          filePath(),
          status("Ready"),
          errorText("Paste a token list or enter a file path, then press Parse or Load File."),
          tone(Tone::Neutral),
          root(nullptr),
          focus(1),
          tokenCaret(0),
          pathCaret(0),
          tokenScroll(0),
          treeScrollX(0),
          treeScrollY(0),
          treeZoom(1.0f),
          splitLeftW(0),
          treePanning(false),
          resizing(false),
          panLastX(0),
          panLastY(0) {}
};

struct Layout {
    SDL_Rect header;
    SDL_Rect left;
    SDL_Rect right;
    SDL_Rect tokenBox;
    SDL_Rect pathBox;
    SDL_Rect loadBtn;
    SDL_Rect clearBtn;
    SDL_Rect parseBtn;
    SDL_Rect statusPanel;
    SDL_Rect treePanel;
    SDL_Rect treeArea;
    SDL_Rect splitter;
    SDL_Rect fitBtn;
    SDL_Rect zoomInBtn;
    SDL_Rect zoomOutBtn;
    int tokenLabelY;
    int pathLabelY;
};

// ----- small helpers -------------------------------------------------------

bool pointIn(const SDL_Rect& r, int x, int y) {
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

void fillRect(SDL_Renderer* r, const SDL_Rect& rc, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(r, &rc);
}

void strokeRect(SDL_Renderer* r, const SDL_Rect& rc, SDL_Color c) {
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderDrawRect(r, &rc);
}

void strokeRectThick(SDL_Renderer* r, const SDL_Rect& rc, SDL_Color c, int thickness) {
    for (int i = 0; i < thickness; ++i) {
        SDL_Rect t = { rc.x + i, rc.y + i, rc.w - 2 * i, rc.h - 2 * i };
        if (t.w <= 0 || t.h <= 0) {
            break;
        }
        strokeRect(r, t, c);
    }
}

std::string trimCopy(const std::string& s) {
    const char* ws = " \t\r\n";
    const size_t begin = s.find_first_not_of(ws);
    if (begin == std::string::npos) {
        return std::string();
    }
    const size_t end = s.find_last_not_of(ws);
    return s.substr(begin, end - begin + 1);
}

void insertAt(std::string& text, size_t& caret, const std::string& insertion) {
    if (caret > text.size()) {
        caret = text.size();
    }
    text.insert(caret, insertion);
    caret += insertion.size();
}

int lineHeight(const BitmapFont& font) {
    return font.glyphHeight(kScale) + 6;
}

void caretLineCol(const std::string& text, size_t caret, int& line, int& col) {
    line = 0;
    col = 0;
    const size_t limit = std::min(caret, text.size());
    for (size_t i = 0; i < limit; ++i) {
        if (text[i] == '\n') {
            ++line;
            col = 0;
        } else {
            ++col;
        }
    }
}

size_t lineStartOffset(const std::string& text, int targetLine) {
    int line = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (line == targetLine) {
            return i;
        }
        if (text[i] == '\n') {
            ++line;
        }
    }
    return text.size();
}

size_t lineEndOffset(const std::string& text, int targetLine) {
    size_t i = lineStartOffset(text, targetLine);
    while (i < text.size() && text[i] != '\n') {
        ++i;
    }
    return i;
}

int lineCount(const std::string& text) {
    return 1 + static_cast<int>(std::count(text.begin(), text.end(), '\n'));
}

// ----- actions -------------------------------------------------------------

void setStatus(GuiState& s, Tone tone, const std::string& status,
               const std::string& error) {
    s.tone = tone;
    s.status = status;
    s.errorText = error;
}

void actionParse(GuiState& s) {
    s.treeScrollX = 0;
    s.treeScrollY = 0;

    if (trimCopy(s.tokenText).empty()) {
        setStatus(s, Tone::Bad, "Rejected",
                  "Empty input: paste a token list or load a file first.");
        return;
    }

    TokenLoadResult loaded = loadTokensFromText(s.tokenText);
    if (!loaded.success) {
        setStatus(s, Tone::Bad, "Rejected", loaded.errorMessage);
        return;
    }

    Parser parser(loaded.tokens);
    ParseResult result = parser.parse();

    freeTree(s.root);
    s.root = nullptr;

    if (result.success) {
        s.root = result.root;
        setStatus(s, Tone::Good, "Accepted by TINY",
                  "Parsed " + std::to_string(loaded.tokens.size()) + " token(s) successfully.");
    } else {
        freeTree(result.root);
        std::string message = result.errorMessage;
        if (result.errorTokenIndex >= 0 &&
            result.errorTokenIndex < static_cast<int>(loaded.tokens.size())) {
            const Token& t = loaded.tokens[result.errorTokenIndex];
            message += "\nNear token: '" + t.value + "', " + tokenName(t.type) + ".";
        }
        setStatus(s, Tone::Bad, "Rejected by TINY", message);
    }
}

void actionLoad(GuiState& s) {
    const std::string path = trimCopy(s.filePath);
    if (path.empty()) {
        setStatus(s, Tone::Bad, "Load failed", "No file path provided.");
        return;
    }

    TokenLoadResult loaded = loadTokensFromFile(path);
    if (!loaded.success) {
        setStatus(s, Tone::Bad, "Load failed", loaded.errorMessage);
        return;
    }

    s.tokenText = tokensToText(loaded.tokens);
    freeTree(s.root);
    s.root = nullptr;
    s.tokenCaret = s.tokenText.size();
    s.tokenScroll = 0;
    setStatus(s, Tone::Good, "File loaded",
              "Loaded " + std::to_string(loaded.tokens.size()) +
                  " token(s). Press Parse to build the syntax tree.");
}

void actionClear(GuiState& s) {
    s.tokenText.clear();
    s.tokenCaret = 0;
    s.tokenScroll = 0;
    s.treeScrollX = 0;
    s.treeScrollY = 0;
    freeTree(s.root);
    s.root = nullptr;
    setStatus(s, Tone::Neutral, "Ready", "Input cleared.");
}

void resetTreeView(GuiState& s) {
    s.treeScrollX = 0;
    s.treeScrollY = 0;
}

void actionTreeFit(GuiState& s, BitmapFont& font, const Layout& L) {
    const TreeMetrics metrics = measureSyntaxTree(font, s.root, 2);
    if (metrics.width <= 0 || metrics.height <= 0) {
        s.treeZoom = 1.0f;
        resetTreeView(s);
        return;
    }
    const float fitX = static_cast<float>(L.treeArea.w) / metrics.width;
    const float fitY = static_cast<float>(L.treeArea.h) / metrics.height;
    s.treeZoom = std::max(0.2f, std::min(1.0f, std::min(fitX, fitY)));
    resetTreeView(s);
}

void actionTreeZoom(GuiState& s, int delta) {
    const float factor = delta > 0 ? 1.25f : 0.8f;
    s.treeZoom = std::max(0.2f, std::min(2.5f, s.treeZoom * factor));
    resetTreeView(s);
}

// ----- layout --------------------------------------------------------------

Layout computeLayout(int width, int height, const BitmapFont& font,
                     int requestedLeftW) {
    Layout L;
    const int margin = kWindowMargin;
    const int headerH = 58;

    L.header = { 0, 0, width, headerH };

    const int contentY = headerH + margin;
    int contentH = height - contentY - margin;
    if (contentH < 260) {
        contentH = 260;
    }

    const int maxLeftW = std::max(240, width - 3 * margin - 280);
    int leftW = requestedLeftW > 0 ? requestedLeftW : (width - 3 * margin) / 2;
    leftW = std::min(leftW, maxLeftW);
    leftW = std::max(std::min(260, maxLeftW), leftW);

    L.left = { margin, contentY, leftW, contentH };
    const int rightX = margin * 2 + leftW;
    L.right = { rightX, contentY, width - rightX - margin, contentH };
    L.splitter = { L.left.x + L.left.w, contentY, margin, contentH };

    // Left column internals.
    const int px = L.left.x + kPad;
    const int innerW = L.left.w - 2 * kPad;
    const int tokenLabelH = 20;
    const int pathLabelH = 18;
    const int pathBoxH = 36;
    const int buttonH = 40;
    const int reserved = tokenLabelH + 8 + pathLabelH + 4 + pathBoxH + 12 + buttonH + kPad;

    L.tokenLabelY = L.left.y + kPad;
    int tokenTop = L.tokenLabelY + tokenLabelH + 6;
    int tokenH = L.left.h - (tokenTop - L.left.y) - reserved;
    if (tokenH < 120) {
        tokenH = 120;
    }
    L.tokenBox = { px, tokenTop, innerW, tokenH };

    L.pathLabelY = L.tokenBox.y + L.tokenBox.h + 12;
    L.pathBox = { px, L.pathLabelY + pathLabelH + 2, innerW, pathBoxH };

    const int buttonsY = L.pathBox.y + L.pathBox.h + 12;
    const int buttonPad = 4;
    const int gap = 10;
    const int loadW = font.textWidth("Load File", kScale) + 2 * buttonPad;
    const int clearW = font.textWidth("Clear", kScale) + 2 * buttonPad;
    const int parseW = font.textWidth("Parse", kScale) + 2 * buttonPad;
    L.loadBtn = { px, buttonsY, loadW, buttonH };
    L.clearBtn = { px + loadW + gap, buttonsY, clearW, buttonH };
    L.parseBtn = { px + innerW - parseW, buttonsY, parseW, buttonH };

    // Right column internals.
    const int rpx = L.right.x + kPad;
    const int rInnerW = L.right.w - 2 * kPad;
    L.statusPanel = { rpx, L.right.y + kPad, rInnerW, 136 };
    L.treePanel = { rpx, L.statusPanel.y + L.statusPanel.h + 12, rInnerW,
                    L.right.h - (L.statusPanel.h + 12) - 2 * kPad };
    if (L.treePanel.h < 120) {
        L.treePanel.h = 120;
    }
    L.treeArea = { L.treePanel.x + 8, L.treePanel.y + 30,
                   L.treePanel.w - 16, L.treePanel.h - 38 };

    const int treeBtnH = 22;
    const int treeBtnY = L.treePanel.y + 6;
    const int treeBtnGap = 6;
    int treeBtnX = L.treePanel.x + L.treePanel.w - kPad;
    auto placeTreeButton = [&](SDL_Rect& rc, const char* label) {
        const int w = font.textWidth(label, kScale) + 8;
        rc = { treeBtnX - w, treeBtnY, w, treeBtnH };
        treeBtnX -= w + treeBtnGap;
    };
    placeTreeButton(L.zoomOutBtn, "-");
    placeTreeButton(L.zoomInBtn, "+");
    placeTreeButton(L.fitBtn, "Fit");

    return L;
}

// ----- drawing -------------------------------------------------------------

SDL_Color toneColor(Tone tone) {
    switch (tone) {
        case Tone::Good: return SDL_Color{ 30, 140, 80, 255 };
        case Tone::Bad:  return SDL_Color{ 190, 60, 60, 255 };
        default:         return SDL_Color{ 120, 124, 134, 255 };
    }
}

void drawButton(SDL_Renderer* r, BitmapFont& font, const SDL_Rect& rc,
                const std::string& label, bool primary, bool hover) {
    SDL_Color fill;
    SDL_Color border;
    SDL_Color text;
    if (primary) {
        fill = hover ? SDL_Color{ 72, 132, 236, 255 } : SDL_Color{ 45, 110, 220, 255 };
        border = SDL_Color{ 34, 88, 180, 255 };
        text = SDL_Color{ 255, 255, 255, 255 };
    } else {
        fill = hover ? SDL_Color{ 240, 242, 247, 255 } : SDL_Color{ 231, 233, 240, 255 };
        border = SDL_Color{ 200, 203, 212, 255 };
        text = SDL_Color{ 45, 48, 58, 255 };
    }
    fillRect(r, rc, fill);
    strokeRect(r, rc, border);

    const int tw = font.textWidth(label, kScale);
    const int th = font.glyphHeight(kScale);
    font.drawText(r, rc.x + (rc.w - tw) / 2, rc.y + (rc.h - th) / 2,
                  label, kScale, text);
}

void drawTextBox(SDL_Renderer* r, BitmapFont& font, const SDL_Rect& box,
                 bool focused) {
    fillRect(r, box, SDL_Color{ 255, 255, 255, 255 });
    const SDL_Color border = focused ? SDL_Color{ 45, 110, 220, 255 }
                                     : SDL_Color{ 200, 203, 212, 255 };
    if (focused) {
        strokeRectThick(r, box, border, 2);
    } else {
        strokeRect(r, box, border);
    }
}

void drawTokenArea(SDL_Renderer* r, BitmapFont& font, GuiState& s,
                   const SDL_Rect& box) {
    drawTextBox(r, font, box, s.focus == 1);

    const int lineH = lineHeight(font);
    const int advance = font.glyphAdvance(kScale);
    const int textX = box.x + kPad;
    const int textTop = box.y + kPad;

    SDL_Rect clip = box;
    SDL_RenderSetClipRect(r, &clip);

    // Keep the caret visible after edits/typing.
    if (s.focus == 1) {
        int caretLine = 0;
        int caretCol = 0;
        caretLineCol(s.tokenText, s.tokenCaret, caretLine, caretCol);
        const int caretY = textTop + caretLine * lineH - s.tokenScroll;
        const int top = box.y + kPad;
        const int bottom = box.y + box.h - kPad;
        if (caretY < top) {
            s.tokenScroll -= (top - caretY);
        } else if (caretY + lineH > bottom) {
            s.tokenScroll += (caretY + lineH - bottom);
        }
    }
    const int totalLines = lineCount(s.tokenText);
    const int maxScroll = std::max(0, totalLines * lineH - (box.h - 2 * kPad));
    s.tokenScroll = std::max(0, std::min(s.tokenScroll, maxScroll));

    // Draw visible lines.
    int lineNo = 0;
    size_t i = 0;
    while (true) {
        const size_t nl = s.tokenText.find('\n', i);
        const std::string line = s.tokenText.substr(
            i, nl == std::string::npos ? std::string::npos : nl - i);
        const int y = textTop + lineNo * lineH - s.tokenScroll;
        if (y + lineH >= box.y && y <= box.y + box.h) {
            font.drawText(r, textX, y, line, kScale, SDL_Color{ 40, 43, 52, 255 });
        }
        if (nl == std::string::npos) {
            break;
        }
        i = nl + 1;
        ++lineNo;
    }

    // Caret.
    const bool blinkOn = ((SDL_GetTicks() / 500) % 2) == 0;
    if (s.focus == 1 && blinkOn) {
        int caretLine = 0;
        int caretCol = 0;
        caretLineCol(s.tokenText, s.tokenCaret, caretLine, caretCol);
        SDL_Rect caret = { textX + caretCol * advance,
                           textTop + caretLine * lineH - s.tokenScroll,
                           2, font.glyphHeight(kScale) };
        fillRect(r, caret, SDL_Color{ 45, 110, 220, 255 });
    }

    SDL_RenderSetClipRect(r, nullptr);
}

void drawPathArea(SDL_Renderer* r, BitmapFont& font, GuiState& s,
                  const SDL_Rect& box) {
    drawTextBox(r, font, box, s.focus == 2);

    SDL_Rect clip = box;
    SDL_RenderSetClipRect(r, &clip);

    const int advance = font.glyphAdvance(kScale);
    const int maxCols = std::max(1, (box.w - 2 * kPad) / advance);
    int startCol = 0;
    if (static_cast<int>(s.pathCaret) >= maxCols) {
        startCol = static_cast<int>(s.pathCaret) - maxCols + 1;
    }
    const std::string shown =
        s.filePath.substr(std::min(static_cast<size_t>(startCol), s.filePath.size()));
    const int textY = box.y + (box.h - font.glyphHeight(kScale)) / 2;
    font.drawText(r, box.x + kPad, textY, shown, kScale, SDL_Color{ 40, 43, 52, 255 });

    const bool blinkOn = ((SDL_GetTicks() / 500) % 2) == 0;
    if (s.focus == 2 && blinkOn) {
        SDL_Rect caret = { box.x + kPad +
                               (static_cast<int>(s.pathCaret) - startCol) * advance,
                           textY, 2, font.glyphHeight(kScale) };
        fillRect(r, caret, SDL_Color{ 45, 110, 220, 255 });
    }

    SDL_RenderSetClipRect(r, nullptr);
}

void drawStatus(SDL_Renderer* r, BitmapFont& font, const GuiState& s,
                const SDL_Rect& panel) {
    fillRect(r, panel, SDL_Color{ 255, 255, 255, 255 });
    strokeRect(r, panel, SDL_Color{ 205, 208, 216, 255 });

    SDL_Rect stripe = { panel.x, panel.y, 6, panel.h };
    fillRect(r, stripe, toneColor(s.tone));

    SDL_Rect clip = panel;
    SDL_RenderSetClipRect(r, &clip);

    font.drawText(r, panel.x + 18, panel.y + 12, "STATUS", kScale,
                  SDL_Color{ 130, 134, 144, 255 });
    font.drawText(r, panel.x + 18, panel.y + 34, s.status, 3, toneColor(s.tone));

    const int errorY = panel.y + 34 + font.glyphHeight(3) + 8;
    font.drawWrappedText(r, panel.x + 18, errorY, panel.w - 36, s.errorText,
                         kScale, SDL_Color{ 70, 74, 84, 255 });

    SDL_RenderSetClipRect(r, nullptr);
}

void drawScrollbars(SDL_Renderer* r, GuiState& s, const SDL_Rect& area,
                    const TreeMetrics& metrics) {
    const int thickness = 8;

    if (metrics.width > area.w) {
        const int maxScroll = metrics.width - area.w;
        s.treeScrollX = std::max(0, std::min(s.treeScrollX, maxScroll));
        const int thumbW = std::max(24, area.w * area.w / metrics.width);
        const int x = area.x + (area.w - thumbW) * s.treeScrollX / maxScroll;
        fillRect(r, SDL_Rect{ x, area.y + area.h - thickness, thumbW, thickness },
                 SDL_Color{ 150, 156, 170, 255 });
    }

    if (metrics.height > area.h) {
        const int maxScroll = metrics.height - area.h;
        s.treeScrollY = std::max(0, std::min(s.treeScrollY, maxScroll));
        const int thumbH = std::max(24, area.h * area.h / metrics.height);
        const int y = area.y + (area.h - thumbH) * s.treeScrollY / maxScroll;
        fillRect(r, SDL_Rect{ area.x + area.w - thickness, y, thickness, thumbH },
                 SDL_Color{ 150, 156, 170, 255 });
    }
}

void renderFrame(SDL_Renderer* r, BitmapFont& font, GuiState& s, int width,
                 int height, int mouseX, int mouseY) {
    const Layout L = computeLayout(width, height, font, s.splitLeftW);

    fillRect(r, SDL_Rect{ 0, 0, width, height }, SDL_Color{ 28, 30, 38, 255 });
    fillRect(r, L.header, SDL_Color{ 34, 37, 46, 255 });

    font.drawText(r, 20, (L.header.h - font.glyphHeight(3)) / 2, "TINY Parser",
                  3, SDL_Color{ 245, 246, 250, 255 });
    const std::string subtitle = "Recursive-descent parser  |  shared scanner tokens";
    const int subW = font.textWidth(subtitle, kScale);
    font.drawText(r, width - subW - 20,
                  (L.header.h - font.glyphHeight(kScale)) / 2, subtitle, kScale,
                  SDL_Color{ 150, 155, 168, 255 });

    // Panels.
    fillRect(r, L.left, SDL_Color{ 244, 245, 249, 255 });
    strokeRect(r, L.left, SDL_Color{ 56, 60, 72, 255 });
    fillRect(r, L.right, SDL_Color{ 244, 245, 249, 255 });
    strokeRect(r, L.right, SDL_Color{ 56, 60, 72, 255 });
    fillRect(r, L.splitter, SDL_Color{ 56, 60, 72, 255 });
    const int gripY = L.splitter.y + L.splitter.h / 2 - 20;
    for (int i = 0; i < 3; ++i) {
        fillRect(r, SDL_Rect{ L.splitter.x + 5, gripY + i * 10, 6, 4 },
                 SDL_Color{ 150, 156, 170, 255 });
    }

    // Left labels.
    font.drawText(r, L.left.x + kPad, L.tokenLabelY,
                  "TOKEN LIST  (value, TYPE per line)", kScale,
                  SDL_Color{ 78, 82, 94, 255 });
    font.drawText(r, L.left.x + kPad, L.pathLabelY, "TOKEN FILE PATH", kScale,
                  SDL_Color{ 78, 82, 94, 255 });

    drawTokenArea(r, font, s, L.tokenBox);
    drawPathArea(r, font, s, L.pathBox);

    drawButton(r, font, L.loadBtn, "Load File", false,
               pointIn(L.loadBtn, mouseX, mouseY));
    drawButton(r, font, L.clearBtn, "Clear", false,
               pointIn(L.clearBtn, mouseX, mouseY));
    drawButton(r, font, L.parseBtn, "Parse", true,
               pointIn(L.parseBtn, mouseX, mouseY));
    drawButton(r, font, L.fitBtn, "Fit", false,
               pointIn(L.fitBtn, mouseX, mouseY));
    drawButton(r, font, L.zoomInBtn, "+", false,
               pointIn(L.zoomInBtn, mouseX, mouseY));
    drawButton(r, font, L.zoomOutBtn, "-", false,
               pointIn(L.zoomOutBtn, mouseX, mouseY));

    // Right side.
    drawStatus(r, font, s, L.statusPanel);

    fillRect(r, L.treePanel, SDL_Color{ 255, 255, 255, 255 });
    strokeRect(r, L.treePanel, SDL_Color{ 205, 208, 216, 255 });
    font.drawText(r, L.treePanel.x + 12, L.treePanel.y + 9, "SYNTAX TREE",
                  kScale, SDL_Color{ 130, 134, 144, 255 });
    const TreeMetrics logicalMetrics = measureSyntaxTree(font, s.root, 2);
    const TreeMetrics metrics = {
        static_cast<int>(logicalMetrics.width * s.treeZoom + 0.5f),
        static_cast<int>(logicalMetrics.height * s.treeZoom + 0.5f)
    };
    renderSyntaxTree(r, font, s.root, L.treeArea, s.treeScrollX, s.treeScrollY,
                     2, s.treeZoom);
    drawScrollbars(r, s, L.treeArea, metrics);
}

} // namespace

int runGui() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "TINY Parser", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        1180, 780, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (window == nullptr) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowMinimumSize(window, 820, 600);

    SDL_Renderer* renderer =
        SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer == nullptr) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (renderer == nullptr) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    BitmapFont font;
    if (!font.init(renderer)) {
        SDL_Log("BitmapFont init failed: %s", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    GuiState state;
    bool running = true;

    while (running) {
        int width = 0;
        int height = 0;
        SDL_GetWindowSize(window, &width, &height);
        const Layout layout = computeLayout(width, height, font, state.splitLeftW);

        int mouseX = 0;
        int mouseY = 0;
        SDL_GetMouseState(&mouseX, &mouseY);

        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = false;
                continue;
            }

            if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                const int mx = e.button.x;
                const int my = e.button.y;
                if (pointIn(layout.splitter, mx, my)) {
                    state.resizing = true;
                    continue;
                }
                if (pointIn(layout.tokenBox, mx, my)) {
                    state.focus = 1;
                    const int lineH = lineHeight(font);
                    const int advance = font.glyphAdvance(kScale);
                    int line = (my - (layout.tokenBox.y + kPad) + state.tokenScroll) / lineH;
                    if (line < 0) {
                        line = 0;
                    }
                    int col = (mx - (layout.tokenBox.x + kPad)) / advance;
                    if (col < 0) {
                        col = 0;
                    }
                    const size_t start = lineStartOffset(state.tokenText, line);
                    const size_t end = lineEndOffset(state.tokenText, line);
                    state.tokenCaret =
                        std::min(start + static_cast<size_t>(col), end);
                } else if (pointIn(layout.pathBox, mx, my)) {
                    state.focus = 2;
                    const int advance = font.glyphAdvance(kScale);
                    const int maxCols =
                        std::max(1, (layout.pathBox.w - 2 * kPad) / advance);
                    int startCol = 0;
                    if (static_cast<int>(state.pathCaret) >= maxCols) {
                        startCol = static_cast<int>(state.pathCaret) - maxCols + 1;
                    }
                    int col = startCol + (mx - (layout.pathBox.x + kPad)) / advance;
                    if (col < 0) {
                        col = 0;
                    }
                    state.pathCaret = std::min(static_cast<size_t>(col),
                                               state.filePath.size());
                } else if (pointIn(layout.loadBtn, mx, my)) {
                    actionLoad(state);
                } else if (pointIn(layout.clearBtn, mx, my)) {
                    actionClear(state);
                } else if (pointIn(layout.parseBtn, mx, my)) {
                    actionParse(state);
                } else if (pointIn(layout.fitBtn, mx, my)) {
                    actionTreeFit(state, font, layout);
                } else if (pointIn(layout.zoomInBtn, mx, my)) {
                    actionTreeZoom(state, 1);
                } else if (pointIn(layout.zoomOutBtn, mx, my)) {
                    actionTreeZoom(state, -1);
                } else if (pointIn(layout.treeArea, mx, my)) {
                    state.treePanning = true;
                    state.panLastX = mx;
                    state.panLastY = my;
                    state.focus = 0;
                } else {
                    state.focus = 0;
                }
                continue;
            }

            if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
                state.resizing = false;
                state.treePanning = false;
                continue;
            }

            if (e.type == SDL_MOUSEMOTION) {
                if (state.resizing) {
                    const int maxLeftW = std::max(240, width - 3 * kWindowMargin - 280);
                    const int desired = e.motion.x - kWindowMargin;
                    state.splitLeftW = std::max(std::min(260, maxLeftW),
                                                std::min(desired, maxLeftW));
                } else if (state.treePanning) {
                    state.treeScrollX += state.panLastX - e.motion.x;
                    state.treeScrollY += state.panLastY - e.motion.y;
                    state.panLastX = e.motion.x;
                    state.panLastY = e.motion.y;
                }
                continue;
            }

            if (e.type == SDL_MOUSEWHEEL) {
                const int step = (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED)
                                     ? -e.wheel.y
                                     : e.wheel.y;
                if (pointIn(layout.tokenBox, mouseX, mouseY)) {
                    const int lineH = lineHeight(font);
                    state.tokenScroll -= step * lineH * 3;
                    const int totalLines = lineCount(state.tokenText);
                    const int maxScroll =
                        std::max(0, totalLines * lineH -
                                        (layout.tokenBox.h - 2 * kPad));
                    state.tokenScroll =
                        std::max(0, std::min(state.tokenScroll, maxScroll));
                } else if (pointIn(layout.treePanel, mouseX, mouseY)) {
                    if ((SDL_GetModState() & KMOD_SHIFT) != 0) {
                        state.treeScrollX =
                            std::max(0, state.treeScrollX - step * 40);
                    } else {
                        state.treeScrollY =
                            std::max(0, state.treeScrollY - step * 40);
                    }
                }
                continue;
            }

            if (e.type == SDL_TEXTINPUT) {
                std::string text = e.text.text;
                if (state.focus == 1) {
                    insertAt(state.tokenText, state.tokenCaret, text);
                } else if (state.focus == 2) {
                    text.erase(std::remove(text.begin(), text.end(), '\n'), text.end());
                    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
                    insertAt(state.filePath, state.pathCaret, text);
                }
                continue;
            }

            if (e.type == SDL_KEYDOWN) {
                const SDL_Keycode key = e.key.keysym.sym;
                const bool ctrl = (e.key.keysym.mod & KMOD_CTRL) != 0;

                if (ctrl && key == SDLK_v) {
                    char* raw = SDL_GetClipboardText();
                    if (raw != nullptr) {
                        std::string clip = raw;
                        SDL_free(raw);
                        if (state.focus == 1) {
                            insertAt(state.tokenText, state.tokenCaret, clip);
                        } else if (state.focus == 2) {
                            clip.erase(std::remove(clip.begin(), clip.end(), '\n'),
                                       clip.end());
                            clip.erase(std::remove(clip.begin(), clip.end(), '\r'),
                                       clip.end());
                            insertAt(state.filePath, state.pathCaret, clip);
                        }
                    }
                    continue;
                }
                if (ctrl && (key == SDLK_RETURN || key == SDLK_KP_ENTER)) {
                    actionParse(state);
                    continue;
                }
                if (key == SDLK_TAB) {
                    state.focus = (state.focus == 1) ? 2 : 1;
                    continue;
                }
                if (key == SDLK_ESCAPE) {
                    state.focus = 0;
                    continue;
                }

                if (state.focus == 1) {
                    if (key == SDLK_BACKSPACE) {
                        if (state.tokenCaret > 0 &&
                            state.tokenCaret <= state.tokenText.size()) {
                            state.tokenText.erase(state.tokenCaret - 1, 1);
                            --state.tokenCaret;
                        }
                    } else if (key == SDLK_DELETE) {
                        if (state.tokenCaret < state.tokenText.size()) {
                            state.tokenText.erase(state.tokenCaret, 1);
                        }
                    } else if (key == SDLK_LEFT) {
                        if (state.tokenCaret > 0) {
                            --state.tokenCaret;
                        }
                    } else if (key == SDLK_RIGHT) {
                        if (state.tokenCaret < state.tokenText.size()) {
                            ++state.tokenCaret;
                        }
                    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                        insertAt(state.tokenText, state.tokenCaret, "\n");
                    } else if (key == SDLK_HOME) {
                        int line = 0;
                        int col = 0;
                        caretLineCol(state.tokenText, state.tokenCaret, line, col);
                        state.tokenCaret = lineStartOffset(state.tokenText, line);
                    } else if (key == SDLK_END) {
                        int line = 0;
                        int col = 0;
                        caretLineCol(state.tokenText, state.tokenCaret, line, col);
                        state.tokenCaret = lineEndOffset(state.tokenText, line);
                    } else if (key == SDLK_UP || key == SDLK_DOWN) {
                        int line = 0;
                        int col = 0;
                        caretLineCol(state.tokenText, state.tokenCaret, line, col);
                        const int total = lineCount(state.tokenText);
                        if (key == SDLK_UP && line > 0) {
                            --line;
                        } else if (key == SDLK_DOWN && line + 1 < total) {
                            ++line;
                        }
                        const size_t start = lineStartOffset(state.tokenText, line);
                        const size_t end = lineEndOffset(state.tokenText, line);
                        state.tokenCaret =
                            std::min(start + static_cast<size_t>(col), end);
                    }
                } else if (state.focus == 2) {
                    if (key == SDLK_BACKSPACE) {
                        if (state.pathCaret > 0 &&
                            state.pathCaret <= state.filePath.size()) {
                            state.filePath.erase(state.pathCaret - 1, 1);
                            --state.pathCaret;
                        }
                    } else if (key == SDLK_DELETE) {
                        if (state.pathCaret < state.filePath.size()) {
                            state.filePath.erase(state.pathCaret, 1);
                        }
                    } else if (key == SDLK_LEFT) {
                        if (state.pathCaret > 0) {
                            --state.pathCaret;
                        }
                    } else if (key == SDLK_RIGHT) {
                        if (state.pathCaret < state.filePath.size()) {
                            ++state.pathCaret;
                        }
                    } else if (key == SDLK_HOME) {
                        state.pathCaret = 0;
                    } else if (key == SDLK_END) {
                        state.pathCaret = state.filePath.size();
                    } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                        actionLoad(state);
                    }
                }
                continue;
            }
        }

        renderFrame(renderer, font, state, width, height, mouseX, mouseY);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    freeTree(state.root);
    font.shutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
