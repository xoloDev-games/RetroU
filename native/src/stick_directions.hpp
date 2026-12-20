#pragma once
#include <cstdint>

namespace retrou {
static constexpr uint32_t kStickSrcUp = 0x01000000u, kStickSrcDown = 0x02000000u;
static constexpr uint32_t kStickSrcLeft = 0x04000000u, kStickSrcRight = 0x08000000u;
static constexpr uint32_t kStickRSrcUp = 0x10000000u, kStickRSrcDown = 0x20000000u;
static constexpr uint32_t kStickRSrcLeft = 0x40000000u, kStickRSrcRight = 0x80000000u;
inline uint32_t gameplayStickSources(float lx, float ly, float rx, float ry) {
    constexpr float dz = 0.5f;
    uint32_t bits = 0;
    if (ly > dz) bits |= kStickSrcUp;
    else if (ly < -dz) bits |= kStickSrcDown;
    if (lx < -dz) bits |= kStickSrcLeft;
    else if (lx > dz) bits |= kStickSrcRight;
    if (ry > dz) bits |= kStickRSrcUp;
    else if (ry < -dz) bits |= kStickRSrcDown;
    if (rx < -dz) bits |= kStickRSrcLeft;
    else if (rx > dz) bits |= kStickRSrcRight;
    return bits;
}
}
