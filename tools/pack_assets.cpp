#include "../src/engine/pack.hpp"

#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace {

bool readFile(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return false;
    std::streamsize sz = in.tellg();
    if (sz < 0) return false;
    in.seekg(0, std::ios::beg);
    out.resize((size_t)sz);
    return (sz == 0) || (bool)in.read(reinterpret_cast<char*>(out.data()), sz);
}

} // namespace

int main() {
    std::vector<std::string> rels = {
        "sprites/player.bmp",
        "sprites/coin.bmp",
        "sprites/enemy.bmp",
        "sprites/tiles.bmp",
        "sprites/font.bmp",
        "audio/jump.wav",
        "audio/coin.wav",
        "audio/stomp.wav",
        "audio/hurt.wav",
        "audio/checkpoint.wav",
        "audio/finish.wav",
        "audio/select.wav",
        "audio/music.wav",
        "levels/level1.txt",
        "levels/level2.txt",
        "levels/level3.txt",
        "levels/custom.txt"
    };
    for (int i = 1; i <= 12; ++i) {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "levels/chunks/chunk_%02d.txt", i);
        rels.push_back(buf);
    }

    std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
    for (const auto& rel : rels) {
        std::string full = "assets/" + rel;
        std::vector<uint8_t> bytes;
        if (!readFile(full, bytes)) {
            std::fprintf(stderr, "Missing asset to pack: %s\n", full.c_str());
            return 1;
        }
        files.push_back({ rel, std::move(bytes) });
    }

    std::string err;
    if (!lr::AssetStore::writePack("assets/assets.pak", files, err)) {
        std::fprintf(stderr, "Pack failed: %s\n", err.c_str());
        return 1;
    }

    std::printf("Packed %u assets into assets/assets.pak\n", (unsigned)files.size());
    return 0;
}
