#include "renderer.hpp"

#include <algorithm>

namespace lr {

uint32_t blendColor(uint32_t dst, uint32_t src, uint8_t alpha) {
    uint32_t inv = 255u - (uint32_t)alpha;
    uint32_t dr = (dst >> 16) & 0xFFu;
    uint32_t dg = (dst >> 8) & 0xFFu;
    uint32_t db = dst & 0xFFu;
    uint32_t sr = (src >> 16) & 0xFFu;
    uint32_t sg = (src >> 8) & 0xFFu;
    uint32_t sb = src & 0xFFu;
    uint32_t rr = (sr * alpha + dr * inv + 127u) / 255u;
    uint32_t rg = (sg * alpha + dg * inv + 127u) / 255u;
    uint32_t rb = (sb * alpha + db * inv + 127u) / 255u;
    return (rr << 16) | (rg << 8) | rb;
}

void clear(Screen& s, uint32_t color) {
    std::fill(s.pixels.begin(), s.pixels.end(), color);
}

void putPixel(Screen& s, int x, int y, uint32_t color) {
    if (x < 0 || y < 0 || x >= s.w || y >= s.h) return;
    s.pixels[(size_t)y * (size_t)s.w + (size_t)x] = color;
}

void putPixelAlpha(Screen& s, int x, int y, uint32_t color, uint8_t alpha) {
    if (x < 0 || y < 0 || x >= s.w || y >= s.h) return;
    uint32_t& dst = s.pixels[(size_t)y * (size_t)s.w + (size_t)x];
    dst = blendColor(dst, color, alpha);
}

void fillRect(Screen& s, int x, int y, int w, int h, uint32_t color) {
    if (w <= 0 || h <= 0) return;
    int x0 = std::max(x, 0);
    int x1 = std::min(x + w, s.w);
    int y0 = std::max(y, 0);
    int y1 = std::min(y + h, s.h);
    for (int j = y0; j < y1; ++j) {
        uint32_t* row = s.pixels.data() + (size_t)j * (size_t)s.w;
        for (int i = x0; i < x1; ++i) {
            row[i] = color;
        }
    }
}

void fillRectAlpha(Screen& s, int x, int y, int w, int h, uint32_t color, uint8_t alpha) {
    if (w <= 0 || h <= 0 || alpha == 0) return;
    if (alpha == 255) {
        fillRect(s, x, y, w, h, color);
        return;
    }
    int x0 = std::max(x, 0);
    int x1 = std::min(x + w, s.w);
    int y0 = std::max(y, 0);
    int y1 = std::min(y + h, s.h);
    for (int j = y0; j < y1; ++j) {
        uint32_t* row = s.pixels.data() + (size_t)j * (size_t)s.w;
        for (int i = x0; i < x1; ++i) {
            row[i] = blendColor(row[i], color, alpha);
        }
    }
}

void drawRectOutline(Screen& s, int x, int y, int w, int h, uint32_t color) {
    if (w <= 0 || h <= 0) return;
    fillRect(s, x, y, w, 1, color);
    fillRect(s, x, y + h - 1, w, 1, color);
    fillRect(s, x, y, 1, h, color);
    fillRect(s, x + w - 1, y, 1, h, color);
}

void drawSpriteRegion(Screen& s, const Image& img, int srcX, int srcY, int sw, int sh,
                      int dstX, int dstY, bool flipX, uint32_t key) {
    if (!img.valid() || sw <= 0 || sh <= 0) return;
    if (srcX < 0 || srcY < 0 || srcX + sw > img.w || srcY + sh > img.h) return;

    int x0 = std::max(dstX, 0);
    int y0 = std::max(dstY, 0);
    int x1 = std::min(dstX + sw, s.w);
    int y1 = std::min(dstY + sh, s.h);

    for (int j = y0; j < y1; ++j) {
        int ry = j - dstY;
        const uint32_t* srcRow = img.pixels.data() + (size_t)(srcY + ry) * (size_t)img.w;
        uint32_t* dstRow = s.pixels.data() + (size_t)j * (size_t)s.w;
        for (int i = x0; i < x1; ++i) {
            int rx = i - dstX;
            int sx = flipX ? (srcX + sw - 1 - rx) : (srcX + rx);
            uint32_t c = srcRow[sx];
            if (c != key) dstRow[i] = c;
        }
    }
}

void drawSprite(Screen& s, const Image& img, int dstX, int dstY, bool flipX, uint32_t key) {
    drawSpriteRegion(s, img, 0, 0, img.w, img.h, dstX, dstY, flipX, key);
}

void drawSpriteTinted(Screen& s, const Image& img, int srcX, int srcY, int sw, int sh,
                      int dstX, int dstY, uint32_t tintColor, uint32_t key) {
    if (!img.valid() || sw <= 0 || sh <= 0) return;
    if (srcX < 0 || srcY < 0 || srcX + sw > img.w || srcY + sh > img.h) return;

    int x0 = std::max(dstX, 0);
    int y0 = std::max(dstY, 0);
    int x1 = std::min(dstX + sw, s.w);
    int y1 = std::min(dstY + sh, s.h);

    for (int j = y0; j < y1; ++j) {
        int ry = j - dstY;
        const uint32_t* srcRow = img.pixels.data() + (size_t)(srcY + ry) * (size_t)img.w;
        uint32_t* dstRow = s.pixels.data() + (size_t)j * (size_t)s.w;
        for (int i = x0; i < x1; ++i) {
            int rx = i - dstX;
            uint32_t c = srcRow[srcX + rx];
            if (c != key) dstRow[i] = tintColor;
        }
    }
}

} // namespace lr
