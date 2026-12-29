#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr int SAMPLE_RATE = 44100;
constexpr uint32_t MAGENTA = 0x00FF00FFu;

void writeU16(std::ofstream& out, uint16_t v) {
    char b[2] = { (char)(v & 0xFFu), (char)((v >> 8) & 0xFFu) };
    out.write(b, 2);
}

void writeU32(std::ofstream& out, uint32_t v) {
    char b[4] = {
        (char)(v & 0xFFu),
        (char)((v >> 8) & 0xFFu),
        (char)((v >> 16) & 0xFFu),
        (char)((v >> 24) & 0xFFu)
    };
    out.write(b, 4);
}

void writeS32(std::ofstream& out, int32_t v) {
    writeU32(out, (uint32_t)v);
}

struct Canvas {
    int w, h;
    std::vector<uint32_t> px;

    Canvas(int width, int height, uint32_t fill = MAGENTA)
        : w(width), h(height), px((size_t)width * (size_t)height, fill) {}

    void set(int x, int y, uint32_t c) {
        if (x < 0 || y < 0 || x >= w || y >= h) return;
        px[(size_t)y * (size_t)w + (size_t)x] = c;
    }

    void rect(int x, int y, int rw, int rh, uint32_t c) {
        for (int j = y; j < y + rh; ++j)
            for (int i = x; i < x + rw; ++i)
                set(i, j, c);
    }

    bool saveBmp24(const std::string& path) const {
        std::ofstream out(path, std::ios::binary);
        if (!out) {
            std::fprintf(stderr, "Failed to open %s for writing\n", path.c_str());
            return false;
        }
        int rowSize = (w * 3 + 3) / 4 * 4;
        uint32_t pixelBytes = (uint32_t)(rowSize * h);
        uint32_t fileSize = 54u + pixelBytes;

        // BITMAPFILEHEADER (14 bytes)
        out.write("BM", 2);
        writeU32(out, fileSize);
        writeU16(out, 0);
        writeU16(out, 0);
        writeU32(out, 54u);

        // BITMAPINFOHEADER (40 bytes)
        writeU32(out, 40u);
        writeS32(out, w);
        writeS32(out, h); // bottom-up standard 24-bit BMP
        writeU16(out, 1);
        writeU16(out, 24);
        writeU32(out, 0); // BI_RGB uncompressed
        writeU32(out, pixelBytes);
        writeS32(out, 2835);
        writeS32(out, 2835);
        writeU32(out, 0);
        writeU32(out, 0);

        std::vector<uint8_t> row((size_t)rowSize, 0);
        for (int y = h - 1; y >= 0; --y) {
            std::fill(row.begin(), row.end(), 0);
            for (int x = 0; x < w; ++x) {
                uint32_t c = px[(size_t)y * (size_t)w + (size_t)x];
                row[x * 3 + 0] = (uint8_t)(c & 0xFFu);         // B
                row[x * 3 + 1] = (uint8_t)((c >> 8) & 0xFFu);  // G
                row[x * 3 + 2] = (uint8_t)((c >> 16) & 0xFFu); // R
            }
            out.write(reinterpret_cast<const char*>(row.data()), rowSize);
        }
        return (bool)out;
    }
};

void drawPlayerFrame(Canvas& c, int ox, int frame) {
    // Palette
    const uint32_t OUT   = 0x00181C2Cu;
    const uint32_t CAP   = 0x00E63946u;
    const uint32_t CAP_D = 0x00B32330u;
    const uint32_t SKIN  = 0x00FFD2A6u;
    const uint32_t EYE   = 0x00181C2Cu;
    const uint32_t SHIRT = 0x003A86FFu;
    const uint32_t SHIRT_L = 0x0066A6FFu;
    const uint32_t SCARF = 0x00FFBE0Bu;
    const uint32_t PANTS = 0x00264653u;
    const uint32_t BOOT  = 0x006D4C41u;

    int bob = 0;
    int scarfDy = 0;
    int legOffsetL = 0, legOffsetR = 0;
    int armSwing = 0;
    int jumpPose = 0; // 0 normal, 1 jump, 2 fall

    if (frame == 0) { bob = 0; scarfDy = 0; }
    else if (frame == 1) { bob = 1; scarfDy = 1; }
    else if (frame == 2) { bob = 0; legOffsetL = -2; legOffsetR = 2; armSwing = 2; scarfDy = -1; }
    else if (frame == 3) { bob = -1; legOffsetL = -1; legOffsetR = 1; armSwing = 1; scarfDy = 0; }
    else if (frame == 4) { bob = 0; legOffsetL = 2; legOffsetR = -2; armSwing = -2; scarfDy = 1; }
    else if (frame == 5) { bob = -1; legOffsetL = 1; legOffsetR = -1; armSwing = -1; scarfDy = 0; }
    else if (frame == 6) { bob = -1; jumpPose = 1; scarfDy = 2; }
    else if (frame == 7) { bob = 0; jumpPose = 2; scarfDy = -2; }

    int y = bob;

    // Flowing scarf behind head
    c.rect(ox + 1, 6 + y + scarfDy, 4, 2, OUT);
    c.rect(ox + 2, 7 + y + scarfDy / 2, 3, 2, SCARF);
    c.set(ox + 1, 7 + y + scarfDy, SCARF);

    // Cap outline + fill + visor pointing right
    c.rect(ox + 4, 1 + y, 8, 4, OUT);
    c.rect(ox + 5, 2 + y, 6, 3, CAP);
    c.rect(ox + 9, 3 + y, 4, 2, CAP_D);
    c.rect(ox + 10, 3 + y, 2, 1, CAP);
    c.rect(ox + 5, 2 + y, 4, 1, 0x00FF6B78u); // cap highlight

    // Head/face
    c.rect(ox + 4, 4 + y, 8, 5, OUT);
    c.rect(ox + 5, 4 + y, 6, 4, SKIN);
    c.set(ox + 9, 5 + y, EYE);
    c.set(ox + 9, 6 + y, EYE);
    c.set(ox + 10, 6 + y, 0x00FFAD99u); // cheek

    // Scarf collar
    c.rect(ox + 4, 8 + y, 8, 2, OUT);
    c.rect(ox + 5, 8 + y, 6, 2, SCARF);

    // Torso
    c.rect(ox + 4, 10 + y, 7, 3, OUT);
    c.rect(ox + 5, 10 + y, 5, 2, SHIRT);
    c.set(ox + 6, 10 + y, SHIRT_L);
    c.set(ox + 7, 10 + y, SHIRT_L);

    // Arms
    if (jumpPose == 1) {
        c.rect(ox + 10, 7 + y, 2, 3, SHIRT_L);
        c.set(ox + 11, 7 + y, SKIN);
        c.rect(ox + 3, 10 + y, 2, 2, SHIRT);
    } else if (jumpPose == 2) {
        c.rect(ox + 2, 8 + y, 2, 2, SHIRT);
        c.set(ox + 2, 7 + y, SKIN);
        c.rect(ox + 11, 8 + y, 2, 2, SHIRT_L);
        c.set(ox + 12, 7 + y, SKIN);
    } else {
        c.rect(ox + 6 + armSwing / 2, 10 + y, 3, 2, SHIRT_L);
        c.set(ox + 8 + armSwing / 2, 11 + y, SKIN);
    }

    // Legs & boots
    if (jumpPose == 1) {
        c.rect(ox + 4, 12 + y, 3, 2, PANTS);
        c.rect(ox + 8, 11 + y, 3, 2, PANTS);
        c.rect(ox + 4, 14 + y, 3, 2, BOOT);
        c.rect(ox + 9, 13 + y, 3, 2, BOOT);
    } else if (jumpPose == 2) {
        c.rect(ox + 4, 12 + y, 2, 3, PANTS);
        c.rect(ox + 9, 12 + y, 2, 3, PANTS);
        c.rect(ox + 3, 14 + y, 3, 2, BOOT);
        c.rect(ox + 9, 14 + y, 3, 2, BOOT);
    } else {
        int lx = ox + 5 + legOffsetL;
        int rx = ox + 8 + legOffsetR;
        c.rect(lx, 12, 2, 2, PANTS);
        c.rect(rx, 12, 2, 2, PANTS);
        c.rect(lx, 14, 3, 2, BOOT);
        c.rect(rx, 14, 3, 2, BOOT);
    }
}

void drawCoinFrame(Canvas& c, int ox, int frame) {
    const uint32_t OUT  = 0x006B3E00u;
    const uint32_t GOLD = 0x00FFD12Au;
    const uint32_t MID  = 0x00F2A900u;
    const uint32_t HI   = 0x00FFF5A5u;

    int widths[4] = { 10, 6, 2, 6 };
    int w = widths[frame % 4];
    int sx = ox + (16 - w) / 2;

    c.rect(sx + 1, 3, std::max(1, w - 2), 10, OUT);
    if (w >= 4) {
        c.rect(sx, 4, w, 8, OUT);
        c.rect(sx - 1, 5, w + 2, 6, OUT);
        c.rect(sx, 5, w, 6, GOLD);
        c.rect(sx + 1, 4, w - 2, 8, GOLD);
        c.rect(sx + 1, 5, 1, 5, HI);
        if (w >= 8) {
            c.rect(sx + 4, 5, 2, 6, MID);
            c.rect(sx + 4, 6, 1, 4, HI);
        } else {
            c.rect(sx + w - 2, 5, 1, 6, MID);
        }
    } else {
        c.rect(sx, 3, w, 10, OUT);
        c.rect(sx, 4, w, 8, GOLD);
        c.rect(sx, 5, 1, 5, HI);
    }
}

void drawEnemyFrame(Canvas& c, int ox, int frame) {
    // Grumpy crimson slime/crab facing left by default (flipped when dir > 0)
    const uint32_t OUT  = 0x00240E1Du;
    const uint32_t BODY = 0x00D6335Cu;
    const uint32_t HI   = 0x00FF6B8Au;
    const uint32_t SHD  = 0x009E1E3Fu;
    const uint32_t EYEW = 0x00FFFDF5u;
    const uint32_t PUP  = 0x001A0C18u;

    int squish = (frame % 2 == 0) ? 0 : 1;
    int top = 5 + squish;

    c.rect(ox + 2, top, 12, 9 - squish, OUT);
    c.rect(ox + 3, top - 1, 10, 2, OUT);
    c.rect(ox + 3, top, 10, 8 - squish, BODY);
    c.rect(ox + 4, top, 8, 2, HI);
    c.rect(ox + 3, 12, 10, 2, SHD);

    // Eyes facing left
    c.rect(ox + 4, top + 3, 3, 3, EYEW);
    c.rect(ox + 8, top + 3, 3, 3, EYEW);
    c.rect(ox + 4, top + 4, 2, 2, PUP);
    c.rect(ox + 8, top + 4, 2, 2, PUP);
    // Angry brows
    c.rect(ox + 4, top + 2, 2, 1, OUT);
    c.rect(ox + 9, top + 2, 2, 1, OUT);

    // Stubby walking feet
    if (frame % 2 == 0) {
        c.rect(ox + 3, 14, 3, 2, OUT);
        c.rect(ox + 10, 14, 3, 2, OUT);
    } else {
        c.rect(ox + 5, 14, 3, 2, OUT);
        c.rect(ox + 8, 14, 3, 2, OUT);
    }
}

void drawTiles(Canvas& c) {
    // Tile 0: Grass-top soil block
    const uint32_t GRASS_T = 0x0052D669u;
    const uint32_t GRASS_M = 0x0033B252u;
    const uint32_t GRASS_D = 0x001E7D3Au;
    const uint32_t DIRT_L  = 0x009B6A44u;
    const uint32_t DIRT_M  = 0x007C5032u;
    const uint32_t DIRT_D  = 0x00593620u;

    c.rect(0, 0, 16, 16, DIRT_M);
    c.rect(0, 0, 16, 4, GRASS_M);
    c.rect(0, 0, 16, 2, GRASS_T);
    for (int x = 0; x < 16; ++x) {
        int drop = (x * 7 + 3) % 3;
        c.rect(x, 4, 1, drop, GRASS_M);
        c.set(x, 4 + drop, GRASS_D);
        if (x % 3 == 0) c.set(x, 1, GRASS_T);
    }
    // Dirt speckles and subtle shading
    for (int y = 6; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            int h = (x * 37 + y * 17) % 13;
            if (h == 0) c.set(x, y, DIRT_L);
            else if (h == 1 || h == 2) c.set(x, y, DIRT_D);
        }
    }
    c.rect(0, 15, 16, 1, DIRT_D);

    // Tile 1: Underground stone-brick tile (x offset 16)
    int bx = 16;
    c.rect(bx, 0, 16, 16, DIRT_D);
    for (int y = 0; y < 16; ++y) {
        for (int x = 0; x < 16; ++x) {
            bool mortarH = (y == 0 || y == 8);
            int shift = (y < 8) ? 0 : 4;
            bool mortarV = ((x + shift) % 8 == 0);
            if (!mortarH && !mortarV) {
                uint32_t col = ((x * 13 + y * 29) % 11 == 0) ? DIRT_L : DIRT_M;
                if (y == 1 || y == 9) col = 0x008C5F3Eu;
                c.set(bx + x, y, col);
            }
        }
    }

    // Tile 2: Spikes (x offset 32)
    int sx = 32;
    const uint32_t SPK_O = 0x00222633u;
    const uint32_t SPK_M = 0x00B8C5D6u;
    const uint32_t SPK_H = 0x00EEF5FFu;
    const uint32_t SPK_B = 0x006A788Au;
    for (int i = 0; i < 3; ++i) {
        int px = sx + 1 + i * 5;
        for (int h = 0; h < 10; ++h) {
            int rowY = 15 - h;
            int half = (10 - h) / 4;
            int cx = px + 2;
            if (h == 9) {
                c.set(cx, rowY, SPK_O);
            } else if (h == 8) {
                c.rect(cx - 1, rowY, 3, 1, SPK_O);
                c.set(cx, rowY, SPK_H);
            } else {
                c.rect(cx - half - 1, rowY, half * 2 + 3, 1, SPK_O);
                c.rect(cx - half, rowY, half * 2 + 1, 1, SPK_M);
                c.set(cx - half, rowY, SPK_H);
                if (h < 3) c.set(cx + half, rowY, SPK_B);
            }
        }
    }
    c.rect(sx, 14, 16, 2, SPK_O);
    c.rect(sx + 1, 15, 14, 1, SPK_B);

    // Tile 3: Checkpoint inactive (x offset 48)
    int cpx = 48;
    c.rect(cpx + 7, 2, 2, 14, 0x002B3140u);
    c.rect(cpx + 7, 2, 1, 14, 0x006E788Au);
    c.rect(cpx + 6, 1, 4, 2, 0x008A95A8u);
    c.rect(cpx + 9, 3, 5, 4, 0x00555E6Eu);
    c.rect(cpx + 5, 14, 6, 2, 0x003D4554u);

    // Tile 4: Checkpoint active (x offset 64)
    int cax = 64;
    c.rect(cax + 7, 2, 2, 14, 0x001E352Eu);
    c.rect(cax + 7, 2, 1, 14, 0x00D8F5E8u);
    c.rect(cax + 6, 1, 4, 2, 0x00FFE156u);
    c.rect(cax + 9, 3, 6, 5, 0x002ED573u);
    c.rect(cax + 9, 3, 6, 1, 0x008CFFC0u);
    c.rect(cax + 5, 14, 6, 2, 0x002ED573u);

    // Tile 5: Finish pole base (x offset 80)
    int fx = 80;
    c.rect(fx + 7, 0, 2, 14, 0x00EAEFF5u);
    c.rect(fx + 8, 0, 1, 14, 0x009AA8B8u);
    for (int i = 0; i < 4; ++i) {
        c.rect(fx + 2 + i * 3, 13, 3, 3, (i % 2 == 0) ? 0x00FFFFFFu : 0x001C2230u);
    }
    c.rect(fx + 2, 12, 12, 1, 0x00FFE156u);
}

// Compact 5x7 font bitmaps (each uint8_t = 5 bits wide row, top to bottom).
const uint8_t* glyph5x7(char ch) {
    static const uint8_t BLANK[7] = { 0,0,0,0,0,0,0 };
    static const struct { char ch; uint8_t r[7]; } TABLE[] = {
        {'!', {0x04,0x04,0x04,0x04,0x04,0x00,0x04}},
        {'"', {0x0A,0x0A,0x00,0x00,0x00,0x00,0x00}},
        {'#', {0x0A,0x0A,0x1F,0x0A,0x1F,0x0A,0x0A}},
        {'$', {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04}},
        {'%', {0x18,0x19,0x02,0x04,0x08,0x13,0x03}},
        {'&', {0x0C,0x12,0x14,0x08,0x15,0x12,0x0D}},
        {'\'',{0x04,0x04,0x00,0x00,0x00,0x00,0x00}},
        {'(', {0x02,0x04,0x08,0x08,0x08,0x04,0x02}},
        {')', {0x08,0x04,0x02,0x02,0x02,0x04,0x08}},
        {'*', {0x00,0x04,0x15,0x0E,0x15,0x04,0x00}},
        {'+', {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}},
        {',', {0x00,0x00,0x00,0x00,0x04,0x04,0x08}},
        {'-', {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}},
        {'.', {0x00,0x00,0x00,0x00,0x00,0x04,0x00}},
        {'/', {0x01,0x01,0x02,0x04,0x08,0x10,0x10}},
        {'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}},
        {'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
        {'2', {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}},
        {'3', {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}},
        {'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}},
        {'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
        {'6', {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}},
        {'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
        {'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}},
        {'9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
        {':', {0x00,0x04,0x00,0x00,0x00,0x04,0x00}},
        {';', {0x00,0x04,0x00,0x00,0x04,0x04,0x08}},
        {'<', {0x02,0x04,0x08,0x10,0x08,0x04,0x02}},
        {'=', {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}},
        {'>', {0x08,0x04,0x02,0x01,0x02,0x04,0x08}},
        {'?', {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}},
        {'@', {0x0E,0x11,0x17,0x15,0x17,0x10,0x0E}},
        {'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}},
        {'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
        {'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}},
        {'D', {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}},
        {'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}},
        {'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
        {'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0E}},
        {'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
        {'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}},
        {'J', {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
        {'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11}},
        {'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
        {'M', {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}},
        {'N', {0x11,0x19,0x15,0x13,0x11,0x11,0x11}},
        {'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}},
        {'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
        {'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}},
        {'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
        {'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}},
        {'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
        {'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}},
        {'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
        {'W', {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}},
        {'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
        {'Y', {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}},
        {'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
        {'[', {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}},
        {'\\',{0x10,0x10,0x08,0x04,0x02,0x01,0x01}},
        {']', {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}},
        {'^', {0x04,0x0A,0x11,0x00,0x00,0x00,0x00}},
        {'_', {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}},
        {'`', {0x08,0x04,0x00,0x00,0x00,0x00,0x00}},
        {'{', {0x02,0x04,0x04,0x08,0x04,0x04,0x02}},
        {'|', {0x04,0x04,0x04,0x04,0x04,0x04,0x04}},
        {'}', {0x08,0x04,0x04,0x02,0x04,0x04,0x08}},
        {'~', {0x00,0x00,0x08,0x15,0x02,0x00,0x00}}
    };

    char up = ch;
    if (up >= 'a' && up <= 'z') up = (char)(up - ('a' - 'A'));
    for (const auto& entry : TABLE) {
        if (entry.ch == up) return entry.r;
    }
    return BLANK;
}

void drawFontSheet(Canvas& c) {
    for (int ascii = 32; ascii <= 127; ++ascii) {
        int idx = ascii - 32;
        int col = idx % 16;
        int row = idx / 16;
        int ox = col * 6;
        int oy = row * 8;
        const uint8_t* g = glyph5x7((char)ascii);
        for (int y = 0; y < 7; ++y) {
            for (int x = 0; x < 5; ++x) {
                if (g[y] & (1u << (4 - x))) {
                    c.set(ox + x, oy + y, 0x00FFFFFFu);
                }
            }
        }
    }
}

bool saveWav16Mono(const std::string& path, const std::vector<int16_t>& samples) {
    std::ofstream out(path, std::ios::binary);
    if (!out) {
        std::fprintf(stderr, "Failed to open %s for writing\n", path.c_str());
        return false;
    }
    uint32_t dataSize = (uint32_t)(samples.size() * sizeof(int16_t));
    out.write("RIFF", 4);
    writeU32(out, 36u + dataSize);
    out.write("WAVE", 4);

    out.write("fmt ", 4);
    writeU32(out, 16u);
    writeU16(out, 1u); // PCM
    writeU16(out, 1u); // mono
    writeU32(out, (uint32_t)SAMPLE_RATE);
    writeU32(out, (uint32_t)(SAMPLE_RATE * 2));
    writeU16(out, 2u);
    writeU16(out, 16u);

    out.write("data", 4);
    writeU32(out, dataSize);
    if (!samples.empty()) {
        out.write(reinterpret_cast<const char*>(samples.data()), (std::streamsize)dataSize);
    }
    return (bool)out;
}

int16_t clampS16(double v) {
    if (v > 32767.0) return 32767;
    if (v < -32768.0) return -32768;
    return (int16_t)v;
}

double sqWave(double phase) {
    double s = std::fmod(phase, 1.0);
    if (s < 0.0) s += 1.0;
    return (s < 0.5) ? 1.0 : -1.0;
}

double triWave(double phase) {
    double s = std::fmod(phase, 1.0);
    if (s < 0.0) s += 1.0;
    return (s < 0.5) ? (4.0 * s - 1.0) : (3.0 - 4.0 * s);
}

std::vector<int16_t> makeSweep(double f0, double f1, double dur, double amp, bool square) {
    size_t n = (size_t)(dur * SAMPLE_RATE);
    std::vector<int16_t> s(n);
    double phase = 0.0;
    for (size_t i = 0; i < n; ++i) {
        double t = (double)i / (double)n;
        double f = f0 + (f1 - f0) * t;
        phase += f / SAMPLE_RATE;
        double env = (1.0 - t) * std::min(1.0, t * 25.0);
        double w = square ? sqWave(phase) : std::sin(phase * 2.0 * PI);
        s[i] = clampS16(w * env * amp * 32767.0);
    }
    return s;
}

std::vector<int16_t> makeArp(const std::vector<double>& freqs, double noteDur, double amp, bool square) {
    size_t perNote = (size_t)(noteDur * SAMPLE_RATE);
    std::vector<int16_t> out(perNote * freqs.size());
    double phase = 0.0;
    for (size_t k = 0; k < freqs.size(); ++k) {
        for (size_t i = 0; i < perNote; ++i) {
            double t = (double)i / (double)perNote;
            phase += freqs[k] / SAMPLE_RATE;
            double env = std::exp(-t * 4.5) * std::min(1.0, t * 40.0);
            double w = square ? (0.65 * sqWave(phase) + 0.35 * triWave(phase))
                              : std::sin(phase * 2.0 * PI);
            out[k * perNote + i] = clampS16(w * env * amp * 32767.0);
        }
    }
    return out;
}

double midiToHz(int midi) {
    if (midi <= 0) return 0.0;
    return 440.0 * std::pow(2.0, (midi - 69) / 12.0);
}

std::vector<int16_t> makeMusic() {
    // Upbeat 8-bar loop at 128 BPM (eighth-note steps = 64 steps).
    const double stepDur = 60.0 / 128.0 / 2.0; // ~0.234375 s
    const int steps = 64;
    const size_t stepSamples = (size_t)(stepDur * SAMPLE_RATE);
    const size_t total = stepSamples * (size_t)steps;

    // C major / A minor warm adventure progression: C - G - Am - F - C - G - F - G
    const int melody[steps] = {
        76, 0, 79, 76,  72, 74, 76, 0,
        74, 0, 79, 74,  71, 72, 74, 0,
        72, 0, 76, 72,  69, 71, 72, 0,
        77, 76, 74, 72, 74, 0,  0,  0,

        76, 79, 81, 79, 76, 72, 74, 76,
        79, 0,  76, 74, 71, 0,  74, 76,
        77, 0,  72, 77, 81, 79, 77, 76,
        74, 0,  71, 74, 79, 76, 74, 0
    };
    const int bass[steps] = {
        48, 0, 48, 55, 48, 0, 52, 55,
        43, 0, 43, 50, 43, 0, 47, 50,
        45, 0, 45, 52, 45, 0, 48, 52,
        41, 0, 41, 48, 43, 0, 47, 50,

        48, 0, 52, 55, 48, 0, 55, 52,
        43, 0, 47, 50, 43, 0, 50, 47,
        41, 0, 45, 48, 41, 0, 48, 45,
        43, 0, 47, 50, 43, 50, 47, 43
    };

    std::vector<int16_t> out(total, 0);
    double melPhase = 0.0;
    double bassPhase = 0.0;
    uint32_t noise = 0x12345678u;

    for (int st = 0; st < steps; ++st) {
        double mf = midiToHz(melody[st]);
        double bf = midiToHz(bass[st]);
        bool snare = (st % 4 == 2);
        bool kick = (st % 4 == 0);

        for (size_t i = 0; i < stepSamples; ++i) {
            double t = (double)i / (double)stepSamples;
            double sample = 0.0;

            if (mf > 0.0) {
                melPhase += mf / SAMPLE_RATE;
                double env = std::min(1.0, t * 30.0) * std::exp(-t * 3.2);
                double w = 0.55 * sqWave(melPhase) + 0.45 * triWave(melPhase);
                sample += w * env * 0.20;
            }
            if (bf > 0.0) {
                bassPhase += bf / SAMPLE_RATE;
                double env = std::min(1.0, t * 35.0) * std::exp(-t * 4.0);
                sample += triWave(bassPhase) * env * 0.30;
            }
            if (kick && t < 0.25) {
                double kt = t / 0.25;
                double kf = 125.0 * (1.0 - kt * 0.72);
                sample += std::sin(kt * 0.25 * kf * 2.0 * PI) * std::exp(-kt * 6.5) * 0.22;
            }
            if (snare && t < 0.16) {
                noise = noise * 1664525u + 1013904223u;
                double nval = ((double)((noise >> 16) & 0xFFFFu) / 32768.0) - 1.0;
                double nt = t / 0.16;
                sample += nval * std::exp(-nt * 9.0) * 0.07;
            }

            out[(size_t)st * stepSamples + i] = clampS16(sample * 32767.0);
        }
    }
    return out;
}

} // namespace

int main() {
    Canvas player(128, 16);
    for (int f = 0; f < 8; ++f) drawPlayerFrame(player, f * 16, f);
    if (!player.saveBmp24("assets/sprites/player.bmp")) return 1;

    Canvas coin(64, 16);
    for (int f = 0; f < 4; ++f) drawCoinFrame(coin, f * 16, f);
    if (!coin.saveBmp24("assets/sprites/coin.bmp")) return 1;

    Canvas enemy(32, 16);
    for (int f = 0; f < 2; ++f) drawEnemyFrame(enemy, f * 16, f);
    if (!enemy.saveBmp24("assets/sprites/enemy.bmp")) return 1;

    Canvas tiles(96, 16);
    drawTiles(tiles);
    if (!tiles.saveBmp24("assets/sprites/tiles.bmp")) return 1;

    Canvas font(96, 48);
    drawFontSheet(font);
    if (!font.saveBmp24("assets/sprites/font.bmp")) return 1;

    if (!saveWav16Mono("assets/audio/jump.wav", makeSweep(220.0, 560.0, 0.14, 0.45, true))) return 1;
    if (!saveWav16Mono("assets/audio/coin.wav", makeArp({ 987.77, 1318.51 }, 0.07, 0.48, true))) return 1;
    if (!saveWav16Mono("assets/audio/stomp.wav", makeSweep(340.0, 80.0, 0.13, 0.55, true))) return 1;
    if (!saveWav16Mono("assets/audio/hurt.wav", makeSweep(240.0, 75.0, 0.28, 0.55, true))) return 1;
    if (!saveWav16Mono("assets/audio/checkpoint.wav", makeArp({ 523.25, 659.25, 783.99, 1046.5 }, 0.07, 0.42, true))) return 1;
    if (!saveWav16Mono("assets/audio/finish.wav", makeArp({ 523.25, 659.25, 783.99, 1046.5, 1318.51 }, 0.10, 0.48, true))) return 1;
    if (!saveWav16Mono("assets/audio/select.wav", makeSweep(580.0, 760.0, 0.045, 0.30, true))) return 1;
    if (!saveWav16Mono("assets/audio/music.wav", makeMusic())) return 1;

    std::printf("Generated all sprites and audio assets successfully.\n");
    return 0;
}
