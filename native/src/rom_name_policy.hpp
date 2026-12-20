#pragma once
#include <algorithm>
#include <map>
#include <string>
#include <vector>

namespace retrou {
inline std::string asciiNameKey(std::string value) {
    for (char &c : value) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return value;
}
inline std::string normalizeRomName(const std::string &name) {
    std::string result;
    for (size_t i = 0; i < name.size();) {
        const unsigned char first = name[i++];
        if (first < 128) { result += char(first); continue; }
        uint32_t point = first & (first < 0xe0 ? 31 : first < 0xf0 ? 15 : 7);
        unsigned continuation = first >= 0xc2 && first <= 0xdf ? 1 :
                                first >= 0xe0 && first <= 0xef ? 2 :
                                first >= 0xf0 && first <= 0xf4 ? 3 : 0;
        if (!continuation || i + continuation > name.size()) return name;
        const unsigned count = continuation;
        while (continuation--) {
            const unsigned char c = name[i++]; if ((c & 0xc0) != 0x80) return name;
            point = (point << 6) | (c & 63);
        }
        if (point < (count == 1 ? 0x80u : count == 2 ? 0x800u : 0x10000u) ||
            point > 0x10ffff || (point >= 0xd800 && point <= 0xdfff)) return name;
        static const std::vector<std::pair<std::string, std::u32string>> groups = {
            {"A", U"\xc0\xc1\xc2\xc3\xc4\xc5"}, {"a", U"\xe0\xe1\xe2\xe3\xe4\xe5"}, {"E", U"\xc8\xc9\xca\xcb"}, {"e", U"\xe8\xe9\xea\xeb"},
            {"I", U"\xcc\xcd\xce\xcf"}, {"i", U"\xec\xed\xee\xef"}, {"O", U"\xd2\xd3\xd4\xd5\xd6\xd8"}, {"o", U"\xf2\xf3\xf4\xf5\xf6\xf8"},
            {"U", U"\xd9\xda\xdb\xdc"}, {"u", U"\xf9\xfa\xfb\xfc"}, {"N", U"\xd1"}, {"n", U"\xf1"},
            {"C", U"\xc7"}, {"c", U"\xe7"}, {"Y", U"\xdd\u0178"}, {"y", U"\xfd\xff"},
            {"'", U"\u2018\u2019"}, {"-", U"\u2013\u2014"}, {" ", U"\u00a0"}};
        bool matched = point >= 0x300 && point <= 0x36f; // decomposed accents
        for (const auto &group : groups) if (group.second.find(char32_t(point)) != std::u32string::npos) {
            result += group.first; matched = true; break;
        }
        // Preserve unsupported scripts rather than inventing a destructive name.
        if (!matched) return name;
    }
    return result.empty() || result == "." || result == ".." ? name : result;
}
struct NameDecision { std::string original, normalized; bool change = false, conflict = false; };
inline std::vector<NameDecision> planRomNames(const std::vector<std::string> &names) {
    std::map<std::string, unsigned> targets;
    for (const auto &name : names) ++targets[asciiNameKey(normalizeRomName(name))];
    std::vector<NameDecision> result;
    for (const auto &name : names) {
        NameDecision decision{name, normalizeRomName(name)};
        decision.change = decision.original != decision.normalized;
        // An existing exact/case-insensitive canonical spelling remains usable.
        // Every candidate that would rename over it (or another candidate) waits.
        decision.conflict = decision.change && targets[asciiNameKey(decision.normalized)] > 1;
        result.push_back(std::move(decision));
    }
    return result;
}
}
