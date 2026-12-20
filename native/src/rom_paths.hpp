#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace retrou {
inline bool hasNonAscii(const std::string &value) {
    for (unsigned char c : value) if (c >= 128) return true;
    return false;
}
inline std::string pathHash(const std::string &path) {
    uint64_t hash = UINT64_C(14695981039346656037);
    for (unsigned char c : path) { hash ^= c; hash *= UINT64_C(1099511628211); }
    char result[17]; std::snprintf(result, sizeof(result), "%016llx", static_cast<unsigned long long>(hash));
    return result;
}
inline std::string legacyRomPath(const std::string &path) {
    std::string result;
    for (size_t i = 0; i < path.size();) {
        const auto c = static_cast<unsigned char>(path[i++]);
        if (c < 128) result += char(c);
        else {
            result += '_';
            while (i < path.size() && (static_cast<unsigned char>(path[i]) & 0xc0) == 0x80) ++i;
        }
    }
    return result;
}
// Installed once after WHB mounts SD. Reads FAT metadata only; standard file
// access uses exact SFN aliases, with a read-only fallback for non-ASCII SFNs.
bool installUnicodeRomPaths(const std::string &sdRoot, std::string &status);
void shutdownUnicodeRomPaths();
struct RomNameChange { std::string original, normalized; bool directory = false; };
bool renameRomPath(const std::string &from, const std::string &to, std::string &error);
struct RomPathEntry { std::string name; uint64_t size = 0; bool directory = false; };
// 1 = names recovered from FAT, 0 = use host/SDK enumeration, -1 = read error.
int nativeRomDirectory(const std::string &path, std::vector<RomPathEntry> &entries);
void beginRomNameScan(const std::string &sdRoot, const std::string &system);
void recordRomNameChange(const RomNameChange &change);
const std::vector<RomNameChange> &romNameChanges();
std::string originalRomPath(const std::string &path);
std::string redirectedRomPath(const std::string &path);
}
