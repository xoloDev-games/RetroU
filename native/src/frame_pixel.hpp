#pragma once

#include <cstdint>
#include <cstring>

namespace retrou {

// Libretro XRGB8888 is a native-endian integer, not an RGBA byte array.
// Read with memcpy so unaligned core buffers are valid on PowerPC too.
inline void xrgb8888ToRgba(const void *source, std::uint8_t *destination)
{
    std::uint32_t pixel;
    std::memcpy(&pixel, source, sizeof(pixel));
    destination[0] = static_cast<std::uint8_t>(pixel >> 16);
    destination[1] = static_cast<std::uint8_t>(pixel >> 8);
    destination[2] = static_cast<std::uint8_t>(pixel);
    destination[3] = 255;
}

} // namespace retrou
