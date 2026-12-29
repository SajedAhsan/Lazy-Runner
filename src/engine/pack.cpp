#include "pack.hpp"

#include <algorithm>
#include <fstream>

namespace lr {

namespace {

std::string normalizeRel(std::string p) {
    std::replace(p.begin(), p.end(), '\\', '/');
    return p;
}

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

bool readU16(std::ifstream& in, uint16_t& v) {
    unsigned char b[2];
    if (!in.read(reinterpret_cast<char*>(b), 2)) return false;
    v = (uint16_t)(b[0] | ((uint16_t)b[1] << 8));
    return true;
}

bool readU32(std::ifstream& in, uint32_t& v) {
    unsigned char b[4];
    if (!in.read(reinterpret_cast<char*>(b), 4)) return false;
    v = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
    return true;
}

} // namespace

AssetStore::AssetStore(const std::string& baseDir)
    : baseDir_(baseDir) {}

bool AssetStore::tryOpenPack(const std::string& packPath) {
    entries_.clear();
    packPath_.clear();

    std::ifstream in(packPath, std::ios::binary);
    if (!in) return false;

    char magic[4];
    if (!in.read(magic, 4)) return false;
    if (magic[0] != 'L' || magic[1] != 'P' || magic[2] != 'A' || magic[3] != 'K') return false;

    uint32_t count = 0;
    if (!readU32(in, count) || count > 4096) return false;

    std::vector<PackEntry> parsed;
    parsed.reserve(count);
    for (uint32_t i = 0; i < count; ++i) {
        uint16_t nameLen = 0;
        if (!readU16(in, nameLen) || nameLen == 0 || nameLen > 512) return false;
        std::string name(nameLen, '\0');
        if (!in.read(&name[0], nameLen)) return false;
        uint32_t offset = 0, size = 0;
        if (!readU32(in, offset) || !readU32(in, size)) return false;
        parsed.push_back({ normalizeRel(name), offset, size });
    }

    entries_ = std::move(parsed);
    packPath_ = packPath;
    return true;
}

bool AssetStore::loadBytes(const std::string& relPath, std::vector<uint8_t>& out,
                           std::string& error) const {
    std::string norm = normalizeRel(relPath);
    std::string diskPath = baseDir_.empty() ? norm : (baseDir_ + "/" + norm);

    // Prefer loose files in assets/ so level edits and asset iteration reflect immediately.
    {
        std::ifstream in(diskPath, std::ios::binary | std::ios::ate);
        if (in) {
            std::streamsize sz = in.tellg();
            if (sz >= 0) {
                in.seekg(0, std::ios::beg);
                out.resize((size_t)sz);
                if (sz == 0 || in.read(reinterpret_cast<char*>(out.data()), sz)) {
                    return true;
                }
            }
        }
    }

    // Fallback to packed assets.pak if present.
    if (!packPath_.empty()) {
        for (const auto& e : entries_) {
            if (e.name == norm) {
                std::ifstream in(packPath_, std::ios::binary);
                if (!in) break;
                in.seekg((std::streamoff)e.offset, std::ios::beg);
                out.resize(e.size);
                if (e.size == 0 || in.read(reinterpret_cast<char*>(out.data()), e.size)) {
                    return true;
                }
                break;
            }
        }
    }

    error = "Missing asset file: " + diskPath;
    if (!packPath_.empty()) {
        error += " (also not found in " + packPath_ + ")";
    }
    return false;
}

bool AssetStore::loadText(const std::string& relPath, std::string& out, std::string& error) const {
    std::vector<uint8_t> bytes;
    if (!loadBytes(relPath, bytes, error)) return false;
    out.assign(bytes.begin(), bytes.end());
    return true;
}

bool AssetStore::writePack(const std::string& outPath,
                           const std::vector<std::pair<std::string, std::vector<uint8_t>>>& files,
                           std::string& error) {
    std::ofstream out(outPath, std::ios::binary);
    if (!out) {
        error = "Could not create pack file: " + outPath;
        return false;
    }

    uint32_t dataStart = 4u + 4u;
    for (const auto& f : files) {
        std::string norm = normalizeRel(f.first);
        if (norm.size() > 512) {
            error = "Asset path too long: " + norm;
            return false;
        }
        dataStart += 2u + (uint32_t)norm.size() + 4u + 4u;
    }

    out.write("LPAK", 4);
    writeU32(out, (uint32_t)files.size());

    uint32_t cursor = dataStart;
    for (const auto& f : files) {
        std::string norm = normalizeRel(f.first);
        writeU16(out, (uint16_t)norm.size());
        out.write(norm.data(), (std::streamsize)norm.size());
        writeU32(out, cursor);
        writeU32(out, (uint32_t)f.second.size());
        cursor += (uint32_t)f.second.size();
    }

    for (const auto& f : files) {
        if (!f.second.empty()) {
            out.write(reinterpret_cast<const char*>(f.second.data()), (std::streamsize)f.second.size());
        }
    }

    if (!out) {
        error = "Failed writing pack file: " + outPath;
        return false;
    }
    return true;
}

} // namespace lr
