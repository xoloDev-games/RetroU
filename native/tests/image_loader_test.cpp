#include "gx2/gx2_image.hpp"
#include <cassert>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

namespace retrou::gx2 {
Texture createTexture(int, int, const void *) {
    assert(false && "The decode worker must never use GX2");
    return -1;
}
}
using namespace retrou::gx2::image;
static DecodedImage awaitImage(AsyncLoader &loader, const std::vector<ImageRequest> &requests) {
    DecodedImage image;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    while (!loader.take(image)) {
        assert(std::chrono::steady_clock::now() < deadline);
        loader.request(requests);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return image;
}
int main(int argc, char **argv) {
    assert(argc == 2);
    std::filesystem::create_directories(argv[1]);
    const std::string path = std::string(argv[1]) + "/cover.ppm";
    { std::ofstream out(path, std::ios::binary); out << "P6\n8 4\n255\n";
      for (int i = 0; i < 32; ++i) { const char rgb[3] = {30, 60, 90}; out.write(rgb, 3); } }
    AsyncLoader loader;
    loader.request({{1, path, 4, 4, true}});
    auto image = awaitImage(loader, {{1, path, 4, 4, true}});
    assert(image.key == 1 && image.width == 4 && image.height == 2 && image.pixels.size() == 32);
    assert(image.pixels[0] == 30 && image.pixels[1] == 60 && image.pixels[3] == 255);
    // Cancel an outstanding generation before replacing the library/session.
    loader.request({{2, path, 4, 4, true}}); loader.reset();
    loader.request({{3, path, 2, 3, false}});
    image = awaitImage(loader, {{3, path, 2, 3, false}}); assert(image.key == 3 && image.width == 2 && image.height == 3);
    loader.request({{4, path + ".missing", 4, 4, true}});
    image = awaitImage(loader, {{4, path + ".missing", 4, 4, true}}); assert(image.key == 4 && image.pixels.empty());
    loader.stop();
    loader.request({{5, path, 512, 640, true}});
    image = awaitImage(loader, {{5, path, 512, 640, true}}); assert(image.key == 5 && image.width == 8 && image.height == 4);
    // Rendering keeps polling while the worker becomes idle/busy and another
    // thread writes downloaded files. Exercise queue saturation and navigation.
    std::atomic<bool> downloading{true};
    std::thread downloader([&] {
        const std::string temporary = std::string(argv[1]) + "/download.tmp";
        const std::string payload(32768, 'x');
        while (downloading) {
            std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
            out.write(payload.data(), payload.size());
        }
    });
    auto longestPoll = std::chrono::steady_clock::duration::zero();
    for (int frame = 0; frame < 3000; ++frame) {
        const auto before = std::chrono::steady_clock::now();
        if (frame % 11 < 5) loader.request({}); // Settings during downloads.
        else loader.request({{10 + frame % 3, path, 4, 4, true},
                             {20, path, 4, 4, true}, {21, path, 4, 4, true}});
        loader.take(image);
        longestPoll = std::max(longestPoll, std::chrono::steady_clock::now() - before);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }
    downloading = false; downloader.join();
    assert(longestPoll < std::chrono::seconds(1));
    loader.reset();
    image = awaitImage(loader, {{30, path, 4, 4, true}}); assert(image.key == 30);
    loader.stop();
    std::cout << "OK: CPU-only decode, aspect/size, cancellation, restart and concurrent download/polling\n";
}
