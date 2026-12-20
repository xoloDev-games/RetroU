#pragma once
#include <cstdint>

// Preserve short emulated pulses until the physical motor can receive them.
// Explicit lifecycle stops bypass the minimum pulse immediately.
class RumblePulse {
public:
    void command(bool on, uint64_t nowMs) {
        requested_ = on;
        if (on) until_ = nowMs + 25;
    }
    bool active(uint64_t nowMs) const { return requested_ || nowMs < until_; }
    void stop() { requested_ = false; until_ = 0; }
private:
    bool requested_ = false;
    uint64_t until_ = 0;
};
