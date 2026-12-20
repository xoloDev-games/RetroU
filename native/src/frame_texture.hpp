#pragma once

namespace retrou {
// A backend owns the GPU lifetime. Compare both dimensions before copying
// pixels: equal byte counts alone do not imply equal row strides.
template<class Backend>
int uploadFrameTexture(Backend &backend, int previous, int width, int height, const void *rgba)
{
    const auto size = backend.size(previous);
    if (size.first == width && size.second == height) {
        backend.update(previous, rgba);
        return previous;
    }
    if (size.first > 0) {
        backend.finish();
        backend.destroy(previous);
    }
    return backend.create(width, height, rgba);
}
}
