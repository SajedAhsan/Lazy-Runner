#include "image.hpp"

#include <cmath>
#include <cstddef>
#include <fstream>
#include <vector>

namespace lr {

namespace {

uint16_t readU16(const uint8_t* p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

uint32_t readU32(const uint8_t* p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

int32_t readS32(const uint8_t* p) {
    return (int32_t)readU32(p);
}

} // namespace

bool loadBmp24FromMemory(const uint8_t* data, size_t size, Image& out, std::string& error,
                         const std::string& label) {
    if (!data || size < 54) {
        error = "Invalid BMP (file too small): " + label;
        return false;
    }
    if (data[0] != 'B' || data[1] != 'M') {
        error = "Invalid BMP (missing BM signature): " + label;
        return false;
    }

    uint32_t dataOffset = readU32(data + 10);
    int32_t width = readS32(data + 18);
    int32_t rawHeight = readS32(data + 22);
    uint16_t planes = readU16(data + 26);
    uint16_t bitDepth = readU16(data + 28);
    uint32_t compression = readU32(data + 30);

    if (planes != 1) {
        error = "Unsupported BMP (planes != 1): " + label;
        return false;
    }
    if (bitDepth != 24) {
        error = "Unsupported BMP (expected 24-bit): " + label;
        return false;
    }
    if (compression != 0) {
        error = "Unsupported BMP (must be uncompressed BI_RGB): " + label;
        return false;
    }
    if (width <= 0 || rawHeight == 0 || width > 4096 || std::abs(rawHeight) > 4096) {
        error = "Invalid BMP dimensions: " + label;
        return false;
    }

    bool topDown = rawHeight < 0;
    int32_t height = topDown ? -rawHeight : rawHeight;
    size_t rowSize = (size_t)((width * 3 + 3) / 4 * 4);
    size_t required = (size_t)dataOffset + rowSize * (size_t)height;
    if (dataOffset < 54 || required > size) {
        error = "Truncated BMP pixel data: " + label;
        return false;
    }

    out.w = width;
    out.h = height;
    out.pixels.assign((size_t)width * (size_t)height, 0);

    for (int y = 0; y < height; ++y) {
        int srcY = topDown ? y : (height - 1 - y);
        const uint8_t* row = data + dataOffset + (size_t)srcY * rowSize;
        uint32_t* dst = out.pixels.data() + (size_t)y * (size_t)width;
        for (int x = 0; x < width; ++x) {
            uint8_t b = row[x * 3 + 0];
            uint8_t g = row[x * 3 + 1];
            uint8_t r = row[x * 3 + 2];
            dst[x] = ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }
    return true;
}

bool loadBmp24(const std::string& path, Image& out, std::string& error) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) {
        error = "Missing image asset: " + path;
        return false;
    }
    std::streamsize sz = in.tellg();
    if (sz <= 0) {
        error = "Empty image asset: " + path;
        return false;
    }
    in.seekg(0, std::ios::beg);
    std::vector<uint8_t> buf((size_t)sz);
    if (!in.read(reinterpret_cast<char*>(buf.data()), sz)) {
        error = "Failed reading image asset: " + path;
        return false;
    }
    return loadBmp24FromMemory(buf.data(), buf.size(), out, error, path);
}

} // namespace lr
