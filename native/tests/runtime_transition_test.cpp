#include "frame_texture.hpp"
#include "atari_controls.hpp"
#include <limits>
#include "state_file.hpp"
#include <filesystem>
#include <iterator>
#include "action_mapping.hpp"
#include <sstream>
#include <array>
#include "n64/rumble_pulse.hpp"
#include "n64/state_feedback.hpp"
#include "stick_directions.hpp"
#include "frame_clock.hpp"
#include "n64/video_layout.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>
#include <utility>
#include <iostream>

int main()
{
    const uint32_t leftDirections[3][3] = {
        {retrou::kStickSrcLeft | retrou::kStickSrcDown, retrou::kStickSrcDown, retrou::kStickSrcRight | retrou::kStickSrcDown},
        {retrou::kStickSrcLeft, 0, retrou::kStickSrcRight},
        {retrou::kStickSrcLeft | retrou::kStickSrcUp, retrou::kStickSrcUp, retrou::kStickSrcRight | retrou::kStickSrcUp}};
    for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) {
        assert(retrou::gameplayStickSources(x * .8f, y * .8f, 0, 0) == leftDirections[y + 1][x + 1]);
        assert(retrou::gameplayStickSources(0, 0, x * .8f, y * .8f) == leftDirections[y + 1][x + 1] * 16u);
    }
    assert(!retrou::gameplayStickSources(.5f, -.5f, .1f, -.1f));
    assert(!retrou::gameplayStickSources(std::numeric_limits<float>::quiet_NaN(), 0, 0, 0));
    // Ten minutes at the display clock: native Neo Geo frames must retain
    // their own cadence instead of being executed once per 60 Hz scanout.
    for (double fps : {59.18, 59.63, 60.0}) {
        retrou::FrameClock clock;
        unsigned frames = 0;
        for (uint64_t scan = 0; scan < 36000; ++scan) frames += clock.due(scan * 1000000 / 60, fps);
        assert(std::abs(double(frames) - fps * 600) <= 2);
        clock.reset(); assert(clock.due(900000000, fps) == 1);
        assert(clock.due(905000000, fps) == 1); // five-second menu never fast-forwards
        assert(clock.due(905100000, fps) <= 3); // bounded catch-up after a late frame
        assert(clock.due(10, fps) == 1); // counter reset
    }
    // Real scanout examples: 4:3, forced widescreen and integer scaling must
    // produce distinct presentations without cropping the engine framebuffer.
    auto layout = n64VideoLayout(640, 480, 1280, 720, n64VideoOptions(0, 0));
    assert(layout.width == 854 && layout.height == 480 && layout.x == 107 && layout.y == 0);
    auto wide = n64VideoLayout(640, 480, 1280, 720, n64VideoOptions(2, 0));
    assert(wide.width == 640 && wide.height == 480 && !wide.x && !wide.y);
    wide = n64VideoLayout(640, 480, 854, 480, n64VideoOptions(2, 0));
    assert(wide.width == 640 && wide.height == 480 && !wide.x && !wide.y);
    layout = n64VideoLayout(640, 480, 1280, 720, n64VideoOptions(0, 1));
    assert(layout.width == 1280 && layout.height == 720 && layout.x == 320 && layout.y == 120);
    layout = n64VideoLayout(640, 480, 1920, 1080, n64VideoOptions(0, 1));
    assert(layout.width == 960 && layout.height == 540 && layout.x == 160 && layout.y == 30);
    layout = n64VideoLayout(640, 480, 854, 480, n64VideoOptions(0, 1));
    assert(layout.width == 854 && layout.height == 480 && layout.x == 107 && !layout.y);
    // Fit a source larger than the output: integer mode must fall back safely.
    layout = n64VideoLayout(1280, 960, 854, 480, n64VideoOptions(0, 1));
    assert(layout.valid() && layout.width >= 1280 && layout.height >= 960);
    assert(!n64VideoLayout(0, 480, 1280, 720, 0).valid());
    assert(!n64VideoLayout(640, 480, 0, 720, 0).valid());
    assert(!n64VideoLayout(UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX, 0).valid());
    assert(n64VideoOptions(-1, 100) == n64VideoOptions(0, 0));
    const std::pair<uint32_t, uint32_t> sources[] = {{640,480},{320,240},{640,360},{240,320},{1280,960}};
    const std::pair<uint32_t, uint32_t> screens[] = {{854,480},{1280,720},{1920,1080},{720,480}};
    for (auto source : sources) for (auto screen : screens)
        for (int aspect = 0; aspect < 3; ++aspect) for (int scale = 0; scale < 3; ++scale) {
            const auto rect = n64VideoLayout(source.first, source.second, screen.first, screen.second,
                                            n64VideoOptions(aspect, scale));
            assert(rect.valid());
            assert(rect.x + source.first <= rect.width && rect.y + source.second <= rect.height);
            assert(rect.width - source.first - 2 * rect.x <= 1);
            assert(rect.height - source.second - 2 * rect.y <= 1);
            const double displayedW = double(source.first) * screen.first / rect.width;
            const double displayedH = double(source.second) * screen.second / rect.height;
            if (scale == 2) {
                assert(rect.width == source.first && rect.height == source.second);
            } else {
                const auto factor = std::min(screen.first / source.first, screen.second / source.second);
                if (scale == 1 && factor) {
                    assert(std::abs(displayedW - source.first * factor) <= 2);
                    assert(std::abs(displayedH - source.second * factor) <= 2);
                } else {
                    const double ratio = aspect == 1 ? 4.0 / 3 : aspect == 2 ? 16.0 / 9 :
                                         double(source.first) / source.second;
                    assert(std::abs(displayedW - displayedH * ratio) <= 6);
                }
            }
        }
    assert(retrou::atariAnalogAxis(-2.0f) == -32767 && retrou::atariAnalogAxis(2.0f) == 32767);
    assert(retrou::atariAnalogAxis(0.0f) == 0 && retrou::atariAnalogAxis(0.5f) == 16384);
    assert(retrou::atariAnalogAxis(std::numeric_limits<float>::quiet_NaN()) == 0);
    // All high Atari switch bits must survive shared mapping, save and reload.
    uint32_t switches[16] = {}; switches[12] = 1; switches[13] = 2; switches[14] = 4; switches[15] = 8;
    assert(retrou::mappedJoypadState(switches, 16, 15) == 0xf000);
    std::stringstream atariProfile;
    for (auto source : switches) atariProfile << std::hex << source << " ";
    uint32_t restored[16] = {};
    assert(retrou::readActionMasks(atariProfile, restored, 16, 16));
    assert(retrou::mappedJoypadState(restored, 16, 15) == 0xf000);

    struct Backend {
        std::map<int, std::pair<int,int>> sizes;
        int next = 1, creates = 0, updates = 0, destroys = 0;
        bool finished = false;
        std::pair<int,int> size(int id) { auto i = sizes.find(id); return i == sizes.end() ? std::make_pair(0,0) : i->second; }
        void finish() { finished = true; }
        void destroy(int id) { assert(finished); finished = false; assert(sizes.erase(id) == 1); ++destroys; }
        void update(int id, const void *) { assert(sizes.count(id)); ++updates; }
        int create(int w, int h, const void *) { ++creates; sizes[next] = {w,h}; return next++; }
    } backend;
    int texture = -1;
    // Neo Geo -> Pocket -> CPS-2 -> CPS-3 -> Neo Geo, and reverse. Include
    // equal-area/different-stride modes and repeated games at the same size.
    const std::pair<int,int> modes[] = {{320,224},{160,152},{384,224},{384,240},
        {320,224},{384,240},{384,224},{160,152},{320,224},{224,320},{224,320}};
    for (auto mode : modes) {
        std::vector<uint8_t> rgba(mode.first * mode.second * 4, 255);
        texture = retrou::uploadFrameTexture(backend, texture, mode.first, mode.second, rgba.data());
        assert(backend.size(texture) == mode);
        assert(backend.sizes.size() == 1); // no stale allocation remains live
    }
    assert(backend.creates == 10 && backend.destroys == 9 && backend.updates == 1);
    std::string action, values;
    assert(retrou::splitActionBinding("  Stick Izquierda = 0x10000000 none", action, values));
    assert(action == "Stick Izquierda");
    assert(retrou::splitActionBinding("Punch3 = 0x80", action, values) && action == "Punch3");
    std::array<uint32_t, 18> masks{};
    masks[12] = 0x80; masks[13] = 0x100;
    assert(retrou::mappedJoypadState(masks.data(), 18, 0x80) == (1u << 12));
    assert(retrou::mappedJoypadState(masks.data(), 18, 0x180) == ((1u << 12) | (1u << 13)));
    assert(!retrou::mappedJoypadState(masks.data(), 18, 0)); // release both macros
    std::istringstream oldProfile("1 2 3 4 5 6 7 8 9 a b c"); masks.fill(0);
    assert(retrou::readActionMasks(oldProfile, masks.data(), 14, 12) && masks[11] == 12 && !masks[12] && !masks[13]);
    std::istringstream newProfile("1 2 3 4 5 6 7 8 9 a b c 80 100");
    assert(retrou::readActionMasks(newProfile, masks.data(), 14, 12) && masks[12] == 0x80 && masks[13] == 0x100);
    std::istringstream partialProfile("1 2 3 4 5 6 7 8 9 a b c 80");
    assert(!retrou::readActionMasks(partialProfile, masks.data(), 14, 12));
    std::istringstream invalidProfile("1 2 3 4 5 6 7 8 9 a b c 100000000 1");
    assert(!retrou::readActionMasks(invalidProfile, masks.data(), 14, 12));
    N64StateFeedback feedback;
    feedback.begin(true, 0);
    assert(feedback.busy() && feedback.message() == "Guardando estado \xC2\xB7 Ranura 1");
    assert(!feedback.complete(0, 10) && !feedback.tick(4000)); // pending is not success or timeout
    assert(feedback.complete(1, 5000) && !feedback.busy() && !feedback.error());
    assert(feedback.message() == "Estado guardado \xC2\xB7 Ranura 1");
    assert(!feedback.tick(7999) && feedback.tick(8000) && feedback.message().empty());
    assert(!feedback.complete(1, 8001)); // old results cannot produce another toast
    feedback.begin(false, 3);
    assert(feedback.complete(-2, 9000) && feedback.error());
    assert(feedback.message() == "No se pudo cargar \xC2\xB7 Ranura 4");
    feedback.begin(false, 1); // retry/load another slot without dismissing the menu
    assert(!feedback.error() && feedback.busy());
    assert(feedback.complete(1, 0xfffffff0u));
    assert(feedback.message() == "Estado cargado \xC2\xB7 Ranura 2");
    assert(!feedback.tick(0x100u) && feedback.tick(0x1000u)); // SDL tick wrap
    feedback.reset(); assert(!feedback.busy() && feedback.message().empty());
    struct ShortWrite : std::stringbuf {
        std::streamsize xsputn(const char *, std::streamsize count) override { return count ? count - 1 : 0; }
    } shortBuffer;
    std::ostream shortStream(&shortBuffer);
    assert(!retrou::writeStateBuffer(shortStream, "state", 5));
    struct FlushFailure : std::stringbuf { int sync() override { return -1; } } flushBuffer;
    std::ostream flushStream(&flushBuffer);
    assert(!retrou::writeStateBuffer(flushStream, "state", 5));
    std::ostringstream goodStream;
    assert(retrou::writeStateBuffer(goodStream, "state", 5) && goodStream.str() == "state");
    const std::filesystem::path stateDir("native/build/state-write-fixtures");
    std::filesystem::create_directories(stateDir);
    assert(retrou::writeStateFile((stateDir / "slot.state").generic_string(), "state", 5));
    std::ifstream stateFile(stateDir / "slot.state", std::ios::binary);
    assert(std::string(std::istreambuf_iterator<char>(stateFile), {}) == "state");
    assert(!retrou::writeStateFile(stateDir.generic_string(), "state", 5));
    RumblePulse pulse;
    assert(!pulse.active(0));
    pulse.command(true, 100); pulse.command(false, 100); // RE2 same-VI on/off
    assert(pulse.active(100) && pulse.active(116) && !pulse.active(125));
    pulse.command(true, 200); pulse.command(false, 210);
    pulse.command(true, 220); pulse.command(false, 220);
    assert(pulse.active(244) && !pulse.active(245));
    pulse.command(true, 300); assert(pulse.active(1000)); // held motor stays on
    pulse.stop(); assert(!pulse.active(300)); // pause/exit/disconnect is immediate
    std::cout << "OK: N64 video layouts, cross-system texture geometry/lifetime, short rumble pulses, state feedback and verified writes\n";
}
