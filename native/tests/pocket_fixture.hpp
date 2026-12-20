#pragma once
#include "fbneo_content.hpp"
#include <cassert>
#include <string>

// Synthetic data with a catalogue CRC, never a commercial game. Solve the last
// four bytes over GF(2) so scanner tests are independent of external ROM files.
inline std::string pocketFixture(size_t size, uint32_t expected)
{
    assert(size >= 4);
    std::string result(size, 'R'); result.replace(size - 4, 4, 4, '\0');
    const uint32_t prefix = retrou::pocketCrc32(0, result.data(), size - 4);
    const uint32_t baseline = retrou::pocketCrc32(prefix, result.data() + size - 4, 4);
    uint32_t basis[32]{}, masks[32]{};
    for (unsigned column = 0; column < 32; ++column) {
        char suffix[4]{}; suffix[column / 8] = static_cast<char>(1u << (column % 8));
        uint32_t value = retrou::pocketCrc32(prefix, suffix, 4) ^ baseline, mask = 1u << column;
        for (int bit = 31; bit >= 0; --bit) if (value & (1u << bit)) {
            if (!basis[bit]) { basis[bit] = value; masks[bit] = mask; break; }
            value ^= basis[bit]; mask ^= masks[bit];
        }
    }
    uint32_t remaining = expected ^ baseline, solution = 0;
    for (int bit = 31; bit >= 0; --bit) if (remaining & (1u << bit)) {
        assert(basis[bit]); remaining ^= basis[bit]; solution ^= masks[bit];
    }
    assert(!remaining);
    for (unsigned byte = 0; byte < 4; ++byte) result[size - 4 + byte] = static_cast<char>(solution >> (byte * 8));
    assert(retrou::pocketCrc32(0, result.data(), result.size()) == expected);
    return result;
}
