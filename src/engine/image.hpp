#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lr {

constexpr uint32_t COLOR_TRANSPARENT = 0x00FF00FFu;

struct Image {
    int w = 0;
    int h = 0;
    std::vector<uint32_t> pixels; // 0x00RRGGBB, top row first

    bool valid() const { return w > 0 && h > 0 && (int)pixels.size() == w * h; }
};

bool loadBmp24FromMemory(const uint8_t* data, size_t size, Image& out, std::string& error,
                         const std::string& label = "BMP");
bool loadBmp24(const std::string& path, Image& out, std::string& error);

} // namespace lr
