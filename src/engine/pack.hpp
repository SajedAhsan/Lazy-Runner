#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace lr {

// Simple asset pack format:
//   4 bytes magic: "LPAK"
//   uint32 entryCount
//   Repeated entryCount times:
//     uint16 nameLen
//     char[nameLen] normalized relative path (forward slashes)
//     uint32 offset
//     uint32 size
//   Raw concatenated entry payloads
struct PackEntry {
    std::string name;
    uint32_t offset = 0;
    uint32_t size = 0;
};

class AssetStore {
public:
    explicit AssetStore(const std::string& baseDir = "assets");

    bool tryOpenPack(const std::string& packPath);
    bool loadBytes(const std::string& relPath, std::vector<uint8_t>& out, std::string& error) const;
    bool loadText(const std::string& relPath, std::string& out, std::string& error) const;
    const std::string& baseDir() const { return baseDir_; }
    bool hasPack() const { return !entries_.empty(); }

    static bool writePack(const std::string& outPath,
                          const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files,
                          std::string& error);

private:
    std::string baseDir_;
    std::string packPath_;
    std::vector<PackEntry> entries_;
};

} // namespace lr
