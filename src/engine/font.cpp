#include "font.hpp"

namespace lr {

bool BitmapFont::loadFromImage(const Image& img, std::string& error) {
    if (!img.valid() || img.w < CELL_W * COLS || img.h < CELL_H * ROWS) {
        error = "Invalid font sheet dimensions (expected at least 96x48)";
        return false;
    }
    sheet = img;
    return true;
}

int BitmapFont::textWidth(const std::string& text) const {
    return (int)text.size() * CELL_W;
}

void BitmapFont::drawText(Screen& s, const std::string& text, int x, int y,
                          uint32_t color, bool shadow) const {
    if (!sheet.valid()) return;
    int cx = x;
    int cy = y;
    for (char ch : text) {
        if (ch == '\n') {
            cx = x;
            cy += CELL_H + 2;
            continue;
        }
        unsigned char uc = (unsigned char)ch;
        if (uc < 32 || uc > 127) uc = '?';
        int idx = (int)uc - 32;
        int col = idx % COLS;
        int row = idx / COLS;
        int sx = col * CELL_W;
        int sy = row * CELL_H;
        if (shadow) {
            drawSpriteTinted(s, sheet, sx, sy, CELL_W, CELL_H, cx + 1, cy + 1, 0x00101420u);
        }
        drawSpriteTinted(s, sheet, sx, sy, CELL_W, CELL_H, cx, cy, color);
        cx += CELL_W;
    }
}

void BitmapFont::drawCentered(Screen& s, const std::string& text, int y,
                              uint32_t color, bool shadow) const {
    int x = (s.w - textWidth(text)) / 2;
    drawText(s, text, x, y, color, shadow);
}

} // namespace lr
