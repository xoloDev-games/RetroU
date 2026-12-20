#pragma once
#include <algorithm>
#include <cstdint>

// A centered, unscaled copy into a padded canvas. GX2 scales that complete
// canvas to the scanout, including any requested aspect conversion. No CPU
// framebuffer readback or engine framebuffer/projection rebuild is needed.
struct N64VideoLayout {
    uint32_t width = 0, height = 0, x = 0, y = 0;
    bool valid() const { return width && height; }
};
inline uint32_t n64VideoOptions(int aspect, int scale) {
    return uint32_t(aspect >= 0 && aspect <= 2 ? aspect : 0) |
           (uint32_t(scale >= 0 && scale <= 2 ? scale : 0) << 2);
}
inline N64VideoLayout n64VideoLayout(uint32_t sourceWidth, uint32_t sourceHeight,
                                    uint32_t screenWidth, uint32_t screenHeight,
                                    uint32_t options) {
    if (!sourceWidth || !sourceHeight || !screenWidth || !screenHeight ||
        sourceWidth > 8192 || sourceHeight > 8192 || screenWidth > 8192 || screenHeight > 8192) return {};
    const uint32_t aspect = options & 3, scale = (options >> 2) & 3;
    uint64_t width = sourceWidth, height = sourceHeight;
    auto ceilDiv = [](uint64_t a, uint64_t b) { return (a + b - 1) / b; };
    if (scale != 2) { // Stretch ignores aspect, like the other RetroU apps.
        const uint32_t factor = std::min(screenWidth / sourceWidth, screenHeight / sourceHeight);
        if (scale == 1 && factor) { // Integer preserves native pixel geometry.
            width = ceilDiv(screenWidth, factor); height = ceilDiv(screenHeight, factor);
        } else {
            const uint64_t num = aspect == 1 ? 4 : aspect == 2 ? 16 : sourceWidth;
            const uint64_t den = aspect == 1 ? 3 : aspect == 2 ? 9 : sourceHeight;
            const uint64_t a = uint64_t(screenWidth) * den, b = uint64_t(screenHeight) * num;
            // 854x480 is the GamePad's rounded 16:9 raster: don't introduce a
            // spurious border when the requested ratio differs by <1 pixel.
            const uint64_t difference = a > b ? a - b : b - a;
            if (difference > std::max(num, den)) {
                if (a > b) width = ceilDiv(uint64_t(sourceWidth) * a, b);
                else height = ceilDiv(uint64_t(sourceHeight) * b, a);
            }
        }
    }
    // GX2 surface limits and safe copies: malformed geometry cannot overflow
    // a destination or turn into an unbounded allocation.
    if (width > 8192 || height > 8192 || width < sourceWidth || height < sourceHeight) return {};
    N64VideoLayout result;
    result.width = static_cast<uint32_t>(width); result.height = static_cast<uint32_t>(height);
    result.x = (result.width - sourceWidth) / 2;
    result.y = (result.height - sourceHeight) / 2;
    return result;
}
