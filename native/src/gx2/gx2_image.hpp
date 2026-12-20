#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "gx2_renderer.hpp"

namespace retrou::gx2::image {

// Decodes an image (PNG/JPEG) from memory into an RGBA8 GX2 texture.
// Returns -1 on failure.
Texture loadFromMemory(const unsigned char *data, size_t size);
// Same as loadFromMemory/loadFromFile but rounds the corners (alpha) so the
// cover respects the card mask.
Texture loadFromMemoryRounded(const unsigned char *data, size_t size);
Texture loadFromFileRounded(const char *path);
// Loads and box-downscales to smallW x smallH (cheap blur when upscaled).
Texture loadFromFileBlurred(const char *path, int smallW, int smallH);

// Decodes an image file into an RGBA8 GX2 texture. Returns -1 on failure.
Texture loadFromFile(const char *path);

struct ImageRequest {
    int key;
    std::string path;
    int width = 512, height = 640;
    bool contain = true;
};
struct DecodedImage {
    int key = 0, width = 0, height = 0;
    std::vector<unsigned char> pixels;
};
// CPU decoding only. request/take never wait for the worker's mutex: callers
// retry each frame. The UI thread owns texture upload/destruction.
class AsyncLoader {
public:
    AsyncLoader();
    ~AsyncLoader();
    void request(const std::vector<ImageRequest> &visible);
    bool take(DecodedImage &result);
    void reset();
    void stop();
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace retrou::gx2::image
