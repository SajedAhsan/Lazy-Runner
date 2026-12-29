#pragma once

#include "image.hpp"
#include "renderer.hpp"

#include <cstdint>
#include <string>

namespace lr {

// Bitmap font sheet: 16 columns x 6 rows covering ASCII 32..127, each cell 6x8 pixels.
struct BitmapFont {
    static constexpr int CELL_W = 6;
    static constexpr int CELL_H = 8;
    static constexpr int COLS = 16;
    static constexpr int ROWS = 6;

    Image sheet;

    bool loadFromImage(const Image& img, std::string& error);
    void drawText(Screen& s, const std::string& text, int x, int y,
                  uint32_t color = 0x00FFFFFFu, bool shadow = true) const;
    void drawCentered(Screen& s, const std::string& text, int y,
                      uint32_t color = 0x00FFFFFFu, bool shadow = true) const;
    int textWidth(const std::string& text) const;
};

} // namespace lr
