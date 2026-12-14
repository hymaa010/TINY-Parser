#ifndef TINY_TREE_RENDERER_H
#define TINY_TREE_RENDERER_H

#include <SDL.h>

#include "AST.h"
#include "UiFont.h"

struct TreeMetrics {
    int width;
    int height;
};

TreeMetrics measureSyntaxTree(BitmapFont& font, const ASTNode* root, int scale);

void renderSyntaxTree(SDL_Renderer* renderer,
                      BitmapFont& font,
                      const ASTNode* root,
                      const SDL_Rect& area,
                      int scrollX,
                      int scrollY,
                      int scale,
                      float zoom);

#endif
