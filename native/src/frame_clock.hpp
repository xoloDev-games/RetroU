#pragma once
#include <cmath>
#include <cstdint>

namespace retrou {
// Clock in microseconds. Bound catch-up and discard paused time, never alter
// the emulated CPU clock. A presentation may repeat the last core frame.
class FrameClock {
    double next_ = 0;
    uint64_t last_ = 0;
    bool ready_ = false;
public:
    void reset() { ready_ = false; }
    unsigned due(uint64_t now, double fps) {
        if (!std::isfinite(fps) || fps < 1 || fps > 1000) fps = 60;
        if (!ready_ || now < last_ || now - last_ > 250000) {
            next_ = static_cast<double>(now); ready_ = true;
        }
        last_ = now;
        const double period = 1000000.0 / fps;
        unsigned count = 0;
        while (next_ <= now && count < 3) { ++count; next_ += period; }
        if (count == 3 && next_ <= now) next_ = now + period;
        return count;
    }
};
}
