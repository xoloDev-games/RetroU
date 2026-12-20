#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>
#include <fstream>
#include <string>

namespace retrou {
inline bool isAtariSystem(const std::string &system) {
    return system == "atari2600" || system == "atari5200" || system == "atari7800";
}
inline const char *atariEngine(const std::string &system) {
    return system == "atari2600" ? "stella2014" : system == "atari5200" ? "a5200" : system == "atari7800" ? "prosystem" : "";
}
inline std::string atariDataNamespace(const std::string &system) {
    // Preserve published 2600 files; its only engine is Stella 2014.
    return system == "atari2600" ? system : isAtariSystem(system) ? system + "/" + atariEngine(system) : "";
}
inline bool atariExtension(const std::string &path, const std::string &system) {
    auto dot = path.find_last_of('.'); if (dot == std::string::npos) return false;
    std::string ext = path.substr(dot);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c){ return std::tolower(c); });
    if (system == "atari2600") return ext == ".a26" || ext == ".bin" || ext == ".mvc";
    if (system == "atari5200") return ext == ".a52" || ext == ".bin";
    if (system == "atari7800") return ext == ".a78" || ext == ".bin";
    return false;
}
inline bool atariContentHeader(const std::string &path, const std::string &system,
                               const uint8_t *header, size_t count, uint64_t size) {
    if (!atariExtension(path, system) || !size) return false;
    const bool a78 = count >= 10 && std::memcmp(header + 1, "ATARI7800", 9) == 0;
    if (a78) {
        if (system != "atari7800" || count < 128 || size <= 128) return false;
        const uint32_t declared = (uint32_t(header[49]) << 24) | (uint32_t(header[50]) << 16) |
                                  (uint32_t(header[51]) << 8) | header[52];
        return !declared || declared <= size - 128;
    }
    std::string lower = path;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c){ return std::tolower(c); });
    if (lower.size() >= 4 && lower.compare(lower.size()-4, 4, ".a78") == 0) return false;
    if (system == "atari5200") {
        const uint64_t sizes[] = {4096,8192,16384,32768,40960,65536,131072,262144,524288};
        if (std::find(std::begin(sizes), std::end(sizes), size) == std::end(sizes)) return false;
    }
    // a5200 accepts raw a52/bin, not Atari800 CAR containers or other consoles.
    if (count >= 4 && (!std::memcmp(header,"CART",4) || !std::memcmp(header,"NES\x1a",4))) return false;
    return true; // Raw data has no universal system signature: trust its folder.
}
inline bool atariContentFile(const std::string &path, const std::string &system, uint64_t size) {
    std::ifstream in(path, std::ios::binary); if (!in) return false;
    std::array<uint8_t,128> header{};
    in.read(reinterpret_cast<char *>(header.data()), header.size());
    return atariContentHeader(path, system, header.data(), static_cast<size_t>(in.gcount()), size);
}
inline std::string atariStateTag(const std::string &system) {
    return "RETROU-ATARI:" + system + ":" + atariEngine(system) + "\n";
}
inline bool atariStatePayload(const std::string &system, const uint8_t *data, size_t size, size_t &offset) {
    offset = 0;
    if (!isAtariSystem(system) || !size) return false;
    const std::string tag = atariStateTag(system);
    const bool tagged = size >= 13 && !std::memcmp(data, "RETROU-ATARI:", 13);
    if (system == "atari2600" && !tagged) return true; // published raw Stella states
    if (size <= tag.size() || std::memcmp(data, tag.data(), tag.size())) return false;
    offset = tag.size(); return true;
}

}
