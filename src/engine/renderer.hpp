#pragma once

#include "image.hpp"
#include "math.hpp"

#include <cstdint>
#include <vector>

namespace lr {

struct Screen {
    int w;
    int h;
    std::vector<uint32_t> pixels;

    explicit Screen(int width = SCREEN_W, int height = SCREEN_H)
        : w(width), h(height), pixels((size_t)width * (size_t)height, 0) {}
};

void clear(Screen& s, uint32_t color);
void putPixel(Screen& s, int x, int y, uint32_t color);
void putPixelAlpha(Screen& s, int x, int y, uint32_t color, uint8_t alpha);
void fillRect(Screen& s, int x, int y, int w, int h, uint32_t color);
void fillRectAlpha(Screen& s, int x, int y, int w, int h, uint32_t color, uint8_t alpha);
void drawRectOutline(Screen& s, int x, int y, int w, int h, uint32_t color);
void drawSprite(Screen& s, const Image& img, int dstX, int dstY, bool flipX = false,
                uint32_t key = COLOR_TRANSPARENT);
void drawSpriteRegion(Screen& s, const Image& img, int srcX, int srcY, int sw, int sh,
                      int dstX, int dstY, bool flipX = false,
                      uint32_t key = COLOR_TRANSPARENT);
void drawSpriteTinted(Screen& s, const Image& img, int srcX, int srcY, int sw, int sh,
                      int dstX, int dstY, uint32_t tintColor,
                      uint32_t key = COLOR_TRANSPARENT);
uint32_t blendColor(uint32_t dst, uint32_t src, uint8_t alpha);

} // namespace lr
