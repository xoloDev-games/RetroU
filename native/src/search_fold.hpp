#pragma once
// ROM-NORM-1: normalizacion de titulos para la busqueda de la biblioteca.
// Independiente de mayusculas, tildes y signos: "pokemon" encuentra "Pokémon",
// "mario-kart" y "mario kart" encuentran "Mario Kart". Compartida por todas
// las apps y probada en native/tests/search_fold_test.cpp.
#include <cctype>
#include <map>
#include <string>

namespace retrou {
inline std::string searchFold(const std::string &s)
{
    static const std::map<unsigned, std::string> extra = {
        {0x00C6, "ae"}, {0x00E6, "ae"}, {0x0152, "oe"}, {0x0153, "oe"}, {0x00DF, "ss"},
        {0x00D0, "d"}, {0x00F0, "d"}, {0x00D8, "o"}, {0x00F8, "o"}, {0x0110, "d"}, {0x0111, "d"},
        {0x0106, "c"}, {0x0107, "c"}, {0x010C, "c"}, {0x010D, "c"}, {0x010E, "d"}, {0x010F, "d"},
        {0x011A, "e"}, {0x011B, "e"}, {0x0141, "l"}, {0x0142, "l"}, {0x0143, "n"}, {0x0144, "n"},
        {0x0158, "r"}, {0x0159, "r"}, {0x0160, "s"}, {0x0161, "s"}, {0x0164, "t"}, {0x0165, "t"},
        {0x017D, "z"}, {0x017E, "z"}, {0x0179, "z"}, {0x017A, "z"}, {0x017B, "z"}, {0x017C, "z"},
    };
    std::string r;
    r.reserve(s.size());
    auto add = [&](char c) {
        if (std::isalnum(static_cast<unsigned char>(c))) r += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        else if (!r.empty() && r.back() != ' ') r += ' ';
    };
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) { add(static_cast<char>(c)); continue; }
        unsigned cp = 0; int extraBytes = 0;
        if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extraBytes = 1; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extraBytes = 2; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extraBytes = 3; }
        else continue;
        if (i + extraBytes >= s.size()) break;
        bool valid = true;
        for (int k = 1; k <= extraBytes; ++k) {
            const unsigned char cc = static_cast<unsigned char>(s[i + k]);
            if ((cc & 0xC0) != 0x80) { valid = false; break; }
            cp = (cp << 6) | (cc & 0x3F);
        }
        if (!valid) continue;
        i += extraBytes;
        const auto found = extra.find(cp);
        if (found != extra.end()) { r += found->second; continue; }
        // Latin-1 y Latin Extended-A mas frecuentes se pliegan a su letra base.
        if (cp >= 0x00C0 && cp <= 0x017F) {
            if ((cp >= 0x00C0 && cp <= 0x00C5) || (cp >= 0x00E0 && cp <= 0x00E5)) r += 'a';
            else if (cp == 0x00C7 || cp == 0x00E7) r += 'c';
            else if ((cp >= 0x00C8 && cp <= 0x00CB) || (cp >= 0x00E8 && cp <= 0x00EB)) r += 'e';
            else if ((cp >= 0x00CC && cp <= 0x00CF) || (cp >= 0x00EC && cp <= 0x00EF)) r += 'i';
            else if (cp == 0x00D1 || cp == 0x00F1) r += 'n';
            else if ((cp >= 0x00D2 && cp <= 0x00D6) || (cp >= 0x00F2 && cp <= 0x00F6)) r += 'o';
            else if ((cp >= 0x00D9 && cp <= 0x00DC) || (cp >= 0x00F9 && cp <= 0x00FC)) r += 'u';
            else if (cp == 0x00DD || cp == 0x00FD || cp == 0x00FF) r += 'y';
            else if (!r.empty() && r.back() != ' ') r += ' ';
            continue;
        }
        if (!r.empty() && r.back() != ' ') r += ' ';
    }
    while (!r.empty() && r.back() == ' ') r.pop_back();
    return r;
}
} // namespace retrou
