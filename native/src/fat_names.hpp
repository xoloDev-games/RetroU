#pragma once
// Read-only FAT16/32 names and file access. No disk-write operation exists.
// Uses the on-disk LFN/SFN pair, never guesses a name from a lossy spelling.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace retrou {
struct FatName {
    std::string name, shortName;
    uint32_t cluster = 0, size = 0;
    bool directory = false;
};

class FatNames {
public:
    using Read = std::function<bool(uint64_t, uint32_t, void *)>;
    explicit FatNames(Read read) : read_(std::move(read)) {}
    bool mount() {
        directories_.clear(); fatCache_.clear(); ready_ = false;
        std::array<uint8_t, 512> b{};
        if (!read_(0, 1, b.data())) return false;
        if (boot(b, 0)) return ready_ = true;
        if (u16(&b[510]) != 0xaa55) return false;
        const auto mbr = b;
        for (unsigned i = 0; i < 4; ++i) {
            const auto *part = mbr.data() + 446 + i * 16;
            const uint8_t type = part[4];
            if (type != 0x06 && type != 0x0b && type != 0x0c && type != 0x0e) continue;
            const uint32_t start = u32(part + 8), length = u32(part + 12);
            if (start && length && read_(start, 1, b.data()) && boot(b, start) && total_ <= length)
                return ready_ = true;
        }
        return false;
    }
    bool ready() const { return ready_; }
    uint32_t rootCluster() const { return fat32_ ? root_ : 0; }
    bool list(uint32_t cluster, std::vector<FatName> &out) {
        if (!ready_) return false;
        const auto cached = directories_.find(cluster);
        if (cached != directories_.end()) { out = cached->second; return true; }
        std::vector<FatName> names;
        std::array<uint16_t, 260> lfn{};
        unsigned expected = 0, slots = 0; uint8_t checksum = 0;
        bool ended = false;
        auto sectorEntries = [&](const uint8_t *sector) {
            for (unsigned pos = 0; pos < 512; pos += 32) {
                const auto *e = sector + pos;
                if (!e[0]) { ended = true; break; }
                if (e[0] == 0xe5) { expected = slots = 0; continue; }
                if (e[11] == 0x0f) {
                    const unsigned n = e[0] & 0x1f;
                    if (e[0] & 0x40) {
                        lfn.fill(0xffff); slots = expected = n; checksum = e[13];
                    }
                    if (!n || n > 20 || n != expected || e[13] != checksum ||
                        e[12] || u16(e + 26) || (e[0] & 0xa0)) { expected = slots = 0; continue; }
                    const unsigned offsets[] = {1,3,5,7,9,14,16,18,20,22,24,28,30};
                    for (unsigned j = 0; j < 13; ++j) lfn[(n - 1) * 13 + j] = u16(e + offsets[j]);
                    --expected; continue;
                }
                if (e[11] & 0x08) { expected = slots = 0; continue; }
                FatName entry;
                entry.shortName = shortName(e);
                if (entry.shortName.empty()) { expected = slots = 0; continue; }
                entry.name = entry.shortName;
                if (slots && !expected && sum(e) == checksum) {
                    std::string decoded;
                    if (utf16(lfn, slots * 13, decoded)) entry.name = decoded;
                } else {
                    const auto dot = entry.name.find('.');
                    for (size_t i = 0; i < entry.name.size(); ++i)
                        if (((e[12] & 8) && (dot == std::string::npos || i < dot)) ||
                            ((e[12] & 16) && dot != std::string::npos && i > dot))
                            if (entry.name[i] >= 'A' && entry.name[i] <= 'Z') entry.name[i] += 'a' - 'A';
                }
                expected = slots = 0;
                if (entry.name == "." || entry.name == ".." || entry.name.empty()) continue;
                entry.cluster = u16(e + 26) | (fat32_ ? uint32_t(u16(e + 20)) << 16 : 0);
                entry.size = u32(e + 28); entry.directory = (e[11] & 0x10) != 0;
                if ((entry.directory || entry.size) && !valid(entry.cluster)) return false;
                if (names.size() >= 65536) return false;
                names.push_back(std::move(entry));
            }
            return true;
        };
        std::array<uint8_t, 512> b{};
        if (!fat32_ && !cluster) {
            for (uint32_t i = 0; i < rootSectors_ && !ended; ++i)
                if (!read_(base_ + reserved_ + fats_ * fatSectors_ + i, 1, b.data()) || !sectorEntries(b.data())) return false;
        } else {
            std::set<uint32_t> visited;
            while (!ended && valid(cluster)) {
                if (!visited.insert(cluster).second || visited.size() > 4096) return false;
                for (uint32_t i = 0; i < sectorsPerCluster_ && !ended; ++i)
                    if (!read_(sector(cluster) + i, 1, b.data()) || !sectorEntries(b.data())) return false;
                if (ended) break;
                uint32_t nextCluster;
                if (!next(cluster, nextCluster)) return false;
                if (eoc(nextCluster)) break;
                if (!valid(nextCluster)) return false;
                cluster = nextCluster;
            }
        }
        out = std::move(names);
        return true;
    }
    bool lookup(const std::string &relative, FatName &found, std::string *alias = nullptr) {
        uint32_t cluster = rootCluster(); std::string shortPath;
        if (relative.empty() || relative == "/") {
            found = {}; found.directory = true; found.cluster = cluster;
            if (alias) *alias = "";
            return true;
        }
        size_t pos = relative.front() == '/' ? 1 : 0;
        while (pos < relative.size()) {
            const size_t slash = relative.find('/', pos);
            const std::string component = relative.substr(pos, slash == std::string::npos ? slash : slash - pos);
            if (component.empty() || component == "." || component == "..") return false;
            std::vector<FatName> entries; if (!directory(cluster, entries)) return false;
            const FatName *match = nullptr;
            for (const auto &entry : entries) {
                if (entry.name == component || entry.shortName == component) { match = &entry; break; }
                if (asciiEqual(entry.name, component) || asciiEqual(entry.shortName, component)) {
                    if (match) return false;
                    match = &entry;
                }
            }
            if (!match) return false;
            found = *match;
            if (!shortPath.empty()) shortPath += '/';
            shortPath += match->shortName;
            if (slash == std::string::npos || slash + 1 == relative.size()) {
                if (alias) *alias = shortPath;
                return true;
            }
            if (!match->directory) return false;
            cluster = match->cluster; pos = slash + 1;
        }
        return false;
    }
    bool directory(uint32_t cluster, std::vector<FatName> &out) {
        const auto cached = directories_.find(cluster);
        if (cached != directories_.end()) { out = cached->second; return true; }
        // list may follow a chain; cache under its starting cluster.
        if (!list(cluster, out)) return false;
        directories_[cluster] = out; return true;
    }
    bool readFile(const FatName &file, uint64_t offset, size_t length, void *dest) {
        if (file.directory || offset > file.size || length > file.size - offset) return false;
        if (!length) return true;
        const uint64_t clusterBytes = sectorsPerCluster_ * 512u;
        uint32_t cluster = file.cluster;
        uint64_t skip = offset / clusterBytes;
        if (skip > clusters_) return false;
        while (skip--) { uint32_t n; if (!next(cluster, n) || !valid(n)) return false; cluster = n; }
        std::set<uint32_t> visited;
        visited.insert(cluster);
        auto *output = static_cast<uint8_t *>(dest);
        unsigned within = static_cast<unsigned>(offset % clusterBytes);
        while (length) {
            if (!valid(cluster)) return false;
            const unsigned inSector = within % 512;
            if (!inSector && length >= 512) {
                const auto count = std::min<size_t>((clusterBytes - within) / 512, length / 512);
                if (!read_(sector(cluster) + within / 512, static_cast<uint32_t>(count), output)) return false;
                const size_t bytes = count * 512; output += bytes; length -= bytes; within += static_cast<unsigned>(bytes);
            } else {
                std::array<uint8_t, 512> b{};
                if (!read_(sector(cluster) + within / 512, 1, b.data())) return false;
                const size_t bytes = std::min<size_t>(512 - inSector, length);
                std::memcpy(output, b.data() + inSector, bytes); output += bytes; length -= bytes; within += static_cast<unsigned>(bytes);
            }
            if (length && within == clusterBytes) {
                uint32_t n; if (!next(cluster, n) || !valid(n)) return false;
                if (!visited.insert(n).second) return false;
                cluster = n; within = 0;
            }
        }
        return true;
    }
private:
    static uint16_t u16(const uint8_t *p) { return uint16_t(p[0]) | uint16_t(p[1]) << 8; }
    static uint32_t u32(const uint8_t *p) { return uint32_t(u16(p)) | uint32_t(u16(p + 2)) << 16; }
    static uint8_t sum(const uint8_t *p) {
        uint8_t result = 0; for (int i = 0; i < 11; ++i) result = uint8_t((result >> 1) | (result << 7)) + p[i];
        return result;
    }
    static bool asciiEqual(const std::string &a, const std::string &b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i) {
            auto fold = [](unsigned char c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; };
            if (fold(a[i]) != fold(b[i])) return false;
        }
        return true;
    }
    static std::string shortName(const uint8_t *p) {
        if (p[0] == '.' && (p[1] == ' ' || p[1] == '.')) return p[1] == '.' ? ".." : ".";
        std::string name(reinterpret_cast<const char *>(p), 8), ext(reinterpret_cast<const char *>(p + 8), 3);
        while (!name.empty() && name.back() == ' ') name.pop_back();
        while (!ext.empty() && ext.back() == ' ') ext.pop_back();
        if (!name.empty() && uint8_t(name[0]) == 5) reinterpret_cast<unsigned char *>(&name[0])[0] = 0xe5;
        for (unsigned char c : name + ext)
            if (c < 33 || std::string("\"*+,./:;<=>?[\\]|" ).find(char(c)) != std::string::npos) return {};
        return name + (ext.empty() ? "" : "." + ext);
    }
    static bool utf16(const std::array<uint16_t,260> &input, unsigned size, std::string &out) {
        bool ended = false; unsigned units = 0;
        for (unsigned i = 0; i < size; ++i) {
            uint32_t c = input[i];
            if (ended) { if (c != 0xffff && c) return false; continue; }
            if (!c) { ended = true; continue; }
            if (c == 0xffff || ++units > 255 || c < 32 || c == '/' || c == '\\' ||
                c == ':' || c == '"' || c == '*' || c == '?' || c == '<' || c == '>' || c == '|') return false;
            if (c >= 0xd800 && c <= 0xdbff) {
                if (++i >= size || input[i] < 0xdc00 || input[i] > 0xdfff || ++units > 255) return false;
                c = 0x10000 + ((c - 0xd800) << 10) + input[i] - 0xdc00;
            } else if (c >= 0xdc00 && c <= 0xdfff) return false;
            if (c < 128) out += char(c);
            else if (c < 0x800) { out += char(0xc0 | (c >> 6)); out += char(0x80 | (c & 63)); }
            else if (c < 0x10000) { out += char(0xe0 | (c >> 12)); out += char(0x80 | ((c >> 6) & 63)); out += char(0x80 | (c & 63)); }
            else { out += char(0xf0 | (c >> 18)); out += char(0x80 | ((c >> 12) & 63)); out += char(0x80 | ((c >> 6) & 63)); out += char(0x80 | (c & 63)); }
        }
        return !out.empty() && out != "." && out != "..";
    }
    bool boot(const std::array<uint8_t,512> &b, uint32_t base) {
        if (u16(&b[510]) != 0xaa55 || u16(&b[11]) != 512 || !b[13] || (b[13] & (b[13] - 1)) || b[13] > 128) return false;
        reserved_ = u16(&b[14]); fats_ = b[16]; rootSectors_ = (uint32_t(u16(&b[17])) * 32 + 511) / 512;
        fat32_ = !u16(&b[22]) && !u16(&b[17]); fatSectors_ = fat32_ ? u32(&b[36]) : u16(&b[22]);
        total_ = u16(&b[19]) ? u16(&b[19]) : u32(&b[32]); sectorsPerCluster_ = b[13]; base_ = base;
        const uint64_t overhead = uint64_t(reserved_) + uint64_t(fats_) * fatSectors_ + rootSectors_;
        if (!reserved_ || !fats_ || fats_ > 2 || !fatSectors_ || total_ <= overhead || uint64_t(base) + total_ > UINT32_MAX) return false;
        clusters_ = static_cast<uint32_t>((total_ - overhead) / sectorsPerCluster_); data_ = base_ + overhead;
        if (clusters_ < 4085 || clusters_ > 0x0ffffff4 || (!fat32_ && clusters_ >= 65525)) return false;
        if (uint64_t(clusters_ + 2) * (fat32_ ? 4 : 2) > uint64_t(fatSectors_) * 512) return false;
        root_ = fat32_ ? u32(&b[44]) & 0x0fffffff : 0;
        return !fat32_ || (valid(root_) && u16(&b[42]) == 0);
    }
    bool valid(uint32_t c) const { return c >= 2 && c < clusters_ + 2; }
    bool eoc(uint32_t c) const { return c >= (fat32_ ? 0x0ffffff8u : 0xfff8u); }
    uint64_t sector(uint32_t c) const { return data_ + uint64_t(c - 2) * sectorsPerCluster_; }
    bool next(uint32_t c, uint32_t &value) {
        if (!valid(c)) return false;
        const uint32_t offset = c * (fat32_ ? 4 : 2);
        const uint32_t index = offset / 512;
        auto cached = fatCache_.find(index);
        if (cached == fatCache_.end()) {
            std::array<uint8_t,512> b{};
            if (!read_(base_ + reserved_ + index, 1, b.data())) return false;
            if (fatCache_.size() == 64) fatCache_.erase(fatCache_.begin());
            cached = fatCache_.emplace(index, b).first;
        }
        const auto &b = cached->second;
        value = fat32_ ? u32(b.data() + offset % 512) & 0x0fffffff : u16(b.data() + offset % 512);
        return true;
    }
    Read read_;
    bool ready_ = false, fat32_ = false;
    uint64_t base_ = 0, data_ = 0;
    uint32_t reserved_ = 0, fats_ = 0, fatSectors_ = 0, total_ = 0, clusters_ = 0,
             root_ = 0, rootSectors_ = 0, sectorsPerCluster_ = 0;
    std::map<uint32_t,std::vector<FatName>> directories_;
    std::map<uint32_t,std::array<uint8_t,512>> fatCache_;
};
}
