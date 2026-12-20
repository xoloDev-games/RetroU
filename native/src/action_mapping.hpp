#pragma once
#include <algorithm>
#include <cstdint>
#include <istream>
#include <string>

namespace retrou {
inline bool splitActionBinding(const std::string &line, std::string &action, std::string &values)
{
    const auto equals = line.find('=');
    if (equals == std::string::npos) return false;
    action = line.substr(0, equals);
    const auto first = action.find_first_not_of(" \t"), last = action.find_last_not_of(" \t");
    if (first == std::string::npos) return false;
    action = action.substr(first, last - first + 1);
    values = line.substr(equals + 1);
    return true;
}
inline bool readActionMasks(std::istream &in, uint32_t *masks, int count, int legacyCount)
{
    for (int i = 0; i < count; ++i) {
        unsigned long long value = 0;
        if (!(in >> std::hex >> value)) return i == legacyCount && in.eof();
        if (value > 0xffffffffULL) return false;
        masks[i] = static_cast<uint32_t>(value);
    }
    return true;
}
inline uint16_t mappedJoypadState(const uint32_t *sources, int count, uint32_t held)
{
    uint16_t state = 0;
    for (int action = 0; action < std::min(count, 16); ++action)
        if (sources[action] & held) state |= static_cast<uint16_t>(1u << action);
    return state;
}
}
