#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

namespace retrou {
struct ZipFingerprint { uint32_t size, crc; };

inline bool rawPocketExtension(const std::string &path)
{
    const auto dot = path.find_last_of('.');
    if (dot == std::string::npos) return false;
    std::string ext = path.substr(dot);
    for (char &c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return ext == ".ngp" || ext == ".ngc";
}

inline uint32_t pocketCrc32(uint32_t crc, const char *data, size_t size)
{
    static const auto table = [] {
        std::array<uint32_t, 256> result{};
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t value = i;
            for (unsigned bit = 0; bit < 8; ++bit) value = (value >> 1) ^ ((value & 1) ? 0xedb88320u : 0u);
            result[i] = value;
        }
        return result;
    }();
    crc = ~crc;
    for (size_t i = 0; i < size; ++i) crc = table[(crc ^ static_cast<unsigned char>(data[i])) & 255] ^ (crc >> 8);
    return ~crc;
}

// Full cartridge fingerprint, streamed with a fixed-size buffer (no ROM-sized allocation).
inline bool rawPocketFingerprint(const std::string &path, ZipFingerprint &out)
{
    out = {};
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() <= 0 || input.tellg() > 8 * 1024 * 1024) return false;
    const uint32_t size = static_cast<uint32_t>(static_cast<std::streamoff>(input.tellg())); input.seekg(0);
    ZipFingerprint result{}; char buffer[32768];
    while (input.read(buffer, sizeof(buffer)) || input.gcount()) {
        result.crc = pocketCrc32(result.crc, buffer, static_cast<size_t>(input.gcount()));
        result.size += static_cast<uint32_t>(input.gcount());
        if (result.size > 8 * 1024 * 1024) return false;
    }
    if (!input.eof() || input.bad() || result.size != size) return false;
    out = result; return true;
}

// FBNeo still loads an archive. Store one unmodified cartridge and let the core
// find its member by CRC, as it does for existing Pocket ZIPs. Cache only.
inline bool packagePocketCartridge(const std::string &source, const std::string &target)
{
    if (source == target) return false;
    ZipFingerprint expected{};
    if (!rawPocketFingerprint(source, expected)) return false;
    std::ifstream input(source, std::ios::binary);
    if (!input) return false;
    const std::string temp = target + ".tmp", member = "cartridge.ngp";
    std::ofstream output(temp, std::ios::binary | std::ios::trunc);
    if (!output) return false;
    const auto u16 = [&](uint32_t v) { output.put(static_cast<char>(v)); output.put(static_cast<char>(v >> 8)); };
    const auto u32 = [&](uint32_t v) { u16(v); u16(v >> 16); };
    const auto fields = [&] { u16(20); u16(0); u16(0); u16(0); u16(33); u32(expected.crc); u32(expected.size); u32(expected.size); u16(static_cast<uint32_t>(member.size())); u16(0); };
    u32(0x04034b50); fields(); output.write(member.data(), member.size());
    ZipFingerprint actual{}; char buffer[32768];
    while (input.read(buffer, sizeof(buffer)) || input.gcount()) {
        output.write(buffer, input.gcount());
        actual.crc = pocketCrc32(actual.crc, buffer, static_cast<size_t>(input.gcount()));
        actual.size += static_cast<uint32_t>(input.gcount());
        if (!output || actual.size > expected.size) break;
    }
    const bool readOk = input.eof() && !input.bad() && actual.size == expected.size && actual.crc == expected.crc;
    const uint32_t central = 30 + static_cast<uint32_t>(member.size()) + expected.size;
    u32(0x02014b50); u16(20); fields(); u16(0); u16(0); u16(0); u32(0); u32(0);
    output.write(member.data(), member.size());
    u32(0x06054b50); u16(0); u16(0); u16(1); u16(1); u32(46 + static_cast<uint32_t>(member.size())); u32(central); u16(0);
    output.flush(); output.close();
    if (!readOk || !output) { std::remove(temp.c_str()); return false; }
    // The target is an expendable alias under pocket-cache, never the original.
    std::remove(target.c_str());
    if (std::rename(temp.c_str(), target.c_str())) { std::remove(temp.c_str()); return false; }
    return true;
}
inline uint64_t zipMetadataSignature(std::vector<ZipFingerprint> members, unsigned &count) {
    members.erase(std::remove_if(members.begin(), members.end(), [](const ZipFingerprint &m) { return !m.size || !m.crc; }), members.end());
    std::sort(members.begin(), members.end(), [](const ZipFingerprint &a, const ZipFingerprint &b) { return a.size != b.size ? a.size < b.size : a.crc < b.crc; });
    members.erase(std::unique(members.begin(), members.end(), [](const ZipFingerprint &a, const ZipFingerprint &b) { return a.size == b.size && a.crc == b.crc; }), members.end());
    count = static_cast<unsigned>(members.size());
    uint64_t hash = 14695981039346656037ull;
    for (const auto &m : members) for (uint32_t value : {m.size, m.crc})
        for (unsigned shift = 0; shift < 32; shift += 8) hash = (hash ^ ((value >> shift) & 255)) * 1099511628211ull;
    return hash;
}
// Read metadata only: no extraction, allocations bounded, endian-independent on Wii U.
inline bool zipFingerprints(const std::string &path, std::vector<ZipFingerprint> &out)
{
    out.clear();
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return false;
    const auto length = in.tellg();
    if (length < 22) return false;
    const uint64_t size = static_cast<uint64_t>(length);
    const size_t tailSize = static_cast<size_t>(std::min<uint64_t>(size, 65557));
    std::vector<unsigned char> tail(tailSize);
    in.seekg(static_cast<std::streamoff>(size - tailSize));
    if (!in.read(reinterpret_cast<char *>(tail.data()), tailSize)) return false;
    const auto u16 = [](const unsigned char *p) -> uint32_t { return p[0] | (uint32_t(p[1]) << 8); };
    const auto u32 = [&](const unsigned char *p) -> uint32_t { return u16(p) | (u16(p + 2) << 16); };
    for (size_t pos = tailSize - 22;; --pos) {
        const auto *e = tail.data() + pos;
        if (u32(e) == 0x06054b50 && pos + 22 + u16(e + 20) == tailSize) {
            const uint32_t entries = u16(e + 10), bytes = u32(e + 12), offset = u32(e + 16);
            if (u16(e + 4) || u16(e + 6) || u16(e + 8) != entries ||
                entries > 4096 || bytes > 16 * 1024 * 1024 || uint64_t(offset) + bytes != size - tailSize + pos) return false;
            in.seekg(offset);
            uint64_t consumed = 0;
            for (uint32_t i = 0; i < entries; ++i) {
                unsigned char h[46];
                if (consumed + sizeof(h) > bytes || !in.read(reinterpret_cast<char *>(h), sizeof(h)) ||
                    u32(h) != 0x02014b50 || (u16(h + 8) & 1) || u16(h + 34) ||
                    u32(h + 24) == 0xffffffff || u32(h + 20) == 0xffffffff ||
                    uint64_t(u32(h + 42)) + 30 > offset) return false;
                const uint32_t skip = u16(h + 28) + u16(h + 30) + u16(h + 32);
                consumed += sizeof(h) + skip;
                if (consumed > bytes) return false;
                out.push_back({u32(h + 24), u32(h + 16)});
                in.seekg(skip, std::ios::cur);
            }
            return consumed == bytes;
        }
        if (!pos) break;
    }
    return false;
}

// A temporary canonical filename lets FBNeo select its driver while the original
// path continues to identify favorites, settings and saves. No user ROM is renamed.
inline bool copyPocketAlias(const std::string &source, const std::string &target)
{
    if (source == target) return false;
    std::ifstream input(source, std::ios::binary | std::ios::ate);
    if (!input || input.tellg() <= 0 || input.tellg() > 8 * 1024 * 1024) return false;
    input.seekg(0);
    const std::string temp = target + ".tmp";
    std::ofstream output(temp, std::ios::binary | std::ios::trunc);
    if (!output) return false;
    char buffer[32768];
    while (input.read(buffer, sizeof(buffer)) || input.gcount()) output.write(buffer, input.gcount());
    const bool readOk = input.eof() && !input.bad();
    output.flush(); output.close();
    if (!readOk || !output) { std::remove(temp.c_str()); return false; }
    // Only the expendable alias is replaced, after a complete successful copy.
    std::remove(target.c_str());
    if (std::rename(temp.c_str(), target.c_str())) { std::remove(temp.c_str()); return false; }
    return true;
}

struct FbneoLoadDiagnostics {
    unsigned missing = 0;
    std::string first;
    void reset() { missing = 0; first.clear(); }
    void consume(const std::string &line) {
        const auto start = line.find(" with name "), end = line.find(" is required");
        if (line.find("[FBNeo] ROM at index ") == std::string::npos || start == std::string::npos || end == std::string::npos || end <= start + 11) return;
        ++missing;
        if (first.empty()) first = line.substr(start + 11, end - start - 11);
    }
    std::string error() const {
        return "ROMset incompleto: faltan " + std::to_string(missing) + " archivos. Primero: " + first +
            ". Detalle en retrou/logs/fbneo/retrou_scan.log. BIOS Pocket: retrou/config/fbneo/system/fbneo/ngp.zip";
    }
};
} // namespace retrou
