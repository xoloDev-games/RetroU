#include "frame_pixel.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>

int main()
{
    // Native integers reproduce Libretro's buffer layout on the host and Wii U.
    // A byte-array copy fails the primary colors on both endiannesses.
    for (unsigned red = 0; red <= 255; red += 17)
        for (unsigned green = 0; green <= 255; green += 17)
            for (unsigned blue = 0; blue <= 255; blue += 17) {
                const std::uint32_t pixel = 0xa5000000u | red << 16 | green << 8 | blue;
                std::array<std::uint8_t, 6> unaligned{};
                std::memcpy(unaligned.data() + 1, &pixel, sizeof(pixel));
                std::array<std::uint8_t, 4> rgba{};
                retrou::xrgb8888ToRgba(unaligned.data() + 1, rgba.data());
                assert(rgba[0] == red && rgba[1] == green && rgba[2] == blue);
                assert(rgba[3] == 255); // X is ignored, never used as alpha.
            }

    // Two pitched rows, including white, red, green and blue. Padding bytes must
    // not leak into the next row; thumbnail sampling uses the same decoder.
    constexpr int width = 3, height = 2, pitch = 17;
    std::array<std::uint8_t, pitch * height> frame{};
    constexpr std::uint32_t values[] = {0x00ffffff, 0x00ff0000, 0x0000ff00,
                                       0x000000ff, 0x00000000, 0x00123456};
    constexpr std::array<std::uint8_t, 4> expected[] = {
        {255, 255, 255, 255}, {255, 0, 0, 255}, {0, 255, 0, 255},
        {0, 0, 255, 255}, {0, 0, 0, 255}, {18, 52, 86, 255}};
    frame.fill(0xcc);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            std::memcpy(frame.data() + y * pitch + x * 4, &values[y * width + x], 4);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            std::array<std::uint8_t, 4> rgba{};
            retrou::xrgb8888ToRgba(frame.data() + y * pitch + x * 4, rgba.data());
            assert(rgba == expected[y * width + x]);
        }
    std::cout << "OK: 4096 XRGB colors, ignored X, unaligned pixels and pitched rows\n";
}
