#define STBI_MAX_DIMENSIONS 8192
#define STBI_NO_THREAD_LOCALS
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#include "gx2_image.hpp"

#include <algorithm>
#include <fstream>
#include <chrono>
#include <deque>
#include <memory>
#include <exception>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

namespace retrou::gx2::image {


static std::mutex decodeMutex;
static std::vector<unsigned char> readImage(const char *path)
{
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return {};
    const auto length = in.tellg();
    if (length <= 0 || length > 16 * 1024 * 1024) return {};
    std::vector<unsigned char> bytes(static_cast<size_t>(length));
    in.seekg(0); in.read(reinterpret_cast<char *>(bytes.data()), bytes.size());
    if (!in) return {};
    return bytes;
}
static unsigned char *decode(const unsigned char *data, size_t size, int &width, int &height)
{
    if (!data || !size || size > 16 * 1024 * 1024) return nullptr;
    std::lock_guard<std::mutex> lock(decodeMutex);
    int channels;
    if (!stbi_info_from_memory(data, static_cast<int>(size), &width, &height, &channels) ||
        width <= 0 || height <= 0 || static_cast<size_t>(width) * height > 16 * 1024 * 1024) return nullptr;
    return stbi_load_from_memory(data, static_cast<int>(size), &width, &height, &channels, 4);
}

static void roundCorners(unsigned char *pixels, int width, int height, int radius)
{
    for (int py = 0; py < radius; ++py) {
        for (int px = 0; px < radius; ++px) {
            const int dx = radius - px;
            const int dy = radius - py;
            if (dx * dx + dy * dy <= radius * radius) continue;
            const int ys[2] = {py, height - 1 - py};
            const int xs[2] = {px, width - 1 - px};
            for (int y : ys) {
                for (int x : xs) {
                    unsigned char *p = pixels + (static_cast<size_t>(y) * width + x) * 4;
                    p[3] = 0;
                }
            }
        }
    }
}

Texture loadFromMemory(const unsigned char *data, size_t size)
{
    int width = 0, height = 0;
    unsigned char *pixels = decode(data, size, width, height);
    if (!pixels) {
        return -1;
    }
    Texture texture = createTexture(width, height, pixels);
    stbi_image_free(pixels);
    return texture;
}

Texture loadFromMemoryRounded(const unsigned char *data, size_t size)
{
    int width = 0, height = 0;
    unsigned char *pixels = decode(data, size, width, height);
    if (!pixels) {
        return -1;
    }
    const int radius = width > 40 ? std::max(4, width * 12 / 235) : 0;
    if (radius > 0 && height > radius * 2) {
        roundCorners(pixels, width, height, radius);
    }
    Texture texture = createTexture(width, height, pixels);
    stbi_image_free(pixels);
    return texture;
}

Texture loadFromFileRounded(const char *path)
{
    const auto data = readImage(path);
    if (data.empty()) return -1;
    return loadFromMemoryRounded(data.data(), data.size());
}

Texture loadFromFileBlurred(const char *path, int smallW, int smallH)
{
    const auto data = readImage(path);
    if (data.empty()) return -1;
    int w = 0, h = 0;
    unsigned char *pixels = decode(data.data(), data.size(), w, h);
    if (!pixels || w <= 0 || h <= 0) {
        return -1;
    }
    std::vector<unsigned char> small(static_cast<size_t>(smallW) * smallH * 4, 0);
    for (int y = 0; y < smallH; ++y) {
        const int sy0 = y * h / smallH;
        const int sy1 = std::max(sy0 + 1, (y + 1) * h / smallH);
        for (int x = 0; x < smallW; ++x) {
            const int sx0 = x * w / smallW;
            const int sx1 = std::max(sx0 + 1, (x + 1) * w / smallW);
            int r = 0, g = 0, b = 0, a = 0, n = 0;
            for (int sy = sy0; sy < sy1 && sy < h; ++sy) {
                for (int sx = sx0; sx < sx1 && sx < w; ++sx) {
                    const unsigned char *p = pixels + (static_cast<size_t>(sy) * w + sx) * 4;
                    r += p[0]; g += p[1]; b += p[2]; a += p[3]; ++n;
                }
            }
            if (n == 0) n = 1;
            unsigned char *q = &small[(static_cast<size_t>(y) * smallW + x) * 4];
            q[0] = static_cast<unsigned char>(r / n);
            q[1] = static_cast<unsigned char>(g / n);
            q[2] = static_cast<unsigned char>(b / n);
            q[3] = static_cast<unsigned char>(a / n);
        }
    }
    stbi_image_free(pixels);
    return createTexture(smallW, smallH, small.data());
}

Texture loadFromFile(const char *path)
{
    const auto data = readImage(path);
    if (data.empty()) return -1;
    return loadFromMemory(data.data(), data.size());
}


static DecodedImage decodeRequest(const ImageRequest &request)
{
    DecodedImage result; result.key = request.key;
    const auto data = readImage(request.path.c_str());
    int w = 0, h = 0;
    std::unique_ptr<unsigned char, decltype(&stbi_image_free)> owned(decode(data.data(), data.size(), w, h), stbi_image_free);
    auto *source = owned.get();
    if (!source) return result;
    int dw = request.width, dh = request.height;
    if (request.contain) {
        const double scale = std::min(1.0, std::min(static_cast<double>(dw) / w, static_cast<double>(dh) / h));
        dw = std::max(1, static_cast<int>(w * scale)); dh = std::max(1, static_cast<int>(h * scale));
    }
    result.width = dw; result.height = dh;
    result.pixels.resize(static_cast<size_t>(dw) * dh * 4);
    for (int y = 0; y < dh; ++y) for (int x = 0; x < dw; ++x) {
        const int x0 = x * w / dw, x1 = std::max(x0 + 1, (x + 1) * w / dw);
        const int y0 = y * h / dh, y1 = std::max(y0 + 1, (y + 1) * h / dh);
        unsigned sums[4]{}; unsigned count = 0;
        for (int sy = y0; sy < y1 && sy < h; ++sy) for (int sx = x0; sx < x1 && sx < w; ++sx) {
            const auto *pixel = source + (static_cast<size_t>(sy) * w + sx) * 4;
            for (int c = 0; c < 4; ++c) sums[c] += pixel[c];
            ++count;
        }
        auto *dest = result.pixels.data() + (static_cast<size_t>(y) * dw + x) * 4;
        for (int c = 0; c < 4; ++c) dest[c] = static_cast<unsigned char>(sums[c] / std::max(1u, count));
    }
    if (request.contain && dw > 40) {
        const int radius = std::max(4, dw * 12 / 235);
        if (dh > radius * 2) roundCorners(result.pixels.data(), dw, dh, radius);
    }
    return result;
}

struct AsyncLoader::Impl {
    std::mutex mutex;
    std::thread thread;
    std::deque<ImageRequest> pending;
    std::deque<DecodedImage> ready;
    std::set<int> wanted;
    unsigned epoch = 0, busyEpoch = 0;
    int busyKey = 0;
    bool stopping = false;
    void run() {
        for (;;) {
            ImageRequest job{}; unsigned generation;
            {
                std::unique_lock<std::mutex> lock(mutex);
                if (stopping) return;
                // Never wake a condition variable from the render thread. The
                // bounded worker sleeps while idle; UI access is best effort.
                if (pending.empty() || ready.size() >= 2) {
                    lock.unlock();
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                    continue;
                }
                job = std::move(pending.front()); pending.pop_front();
                generation = epoch; busyEpoch = epoch; busyKey = job.key;
            }
            DecodedImage image; image.key = job.key;
            try { image = decodeRequest(job); }
            catch (const std::exception &) { /* A failed cover must not stop the library. */ }
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (!stopping && epoch == generation && wanted.count(job.key)) ready.push_back(std::move(image));
                busyKey = 0;
            }
        }
    }
};
AsyncLoader::AsyncLoader() : impl_(new Impl) {}
AsyncLoader::~AsyncLoader() { stop(); }
void AsyncLoader::request(const std::vector<ImageRequest> &visible)
{
    auto &state = *impl_;
    std::unique_lock<std::mutex> lock(state.mutex, std::try_to_lock);
    if (!lock.owns_lock()) return; // Retry on the next frame, never stall rendering.
    state.wanted.clear(); state.pending.clear();
    for (const auto &job : visible) state.wanted.insert(job.key);
    state.ready.erase(std::remove_if(state.ready.begin(), state.ready.end(), [&](const DecodedImage &image) {
        return !state.wanted.count(image.key);
    }), state.ready.end());
    for (const auto &job : visible) {
        if (job.key == state.busyKey && state.busyEpoch == state.epoch) continue;
        if (std::any_of(state.ready.begin(), state.ready.end(), [&](const DecodedImage &image) { return image.key == job.key; })) continue;
        state.pending.push_back(job);
    }
    if (!visible.empty() && !state.thread.joinable()) {
        state.stopping = false;
        state.thread = std::thread([&state] { state.run(); });
    }
}
bool AsyncLoader::take(DecodedImage &result)
{
    auto &state = *impl_;
    std::unique_lock<std::mutex> lock(state.mutex, std::try_to_lock);
    if (!lock.owns_lock()) return false;
    if (state.ready.empty()) return false;
    result = std::move(state.ready.front()); state.ready.pop_front(); return true;
}
void AsyncLoader::reset()
{
    auto &state = *impl_; std::lock_guard<std::mutex> lock(state.mutex);
    ++state.epoch; state.pending.clear(); state.ready.clear(); state.wanted.clear();
}
void AsyncLoader::stop()
{
    { auto &state = *impl_; std::lock_guard<std::mutex> lock(state.mutex);
      state.stopping = true; ++state.epoch; state.pending.clear(); state.ready.clear(); state.wanted.clear(); }
    if (impl_->thread.joinable()) impl_->thread.join();
}

} // namespace retrou::gx2::image
