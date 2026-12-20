#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace retrou {
// Only for tiny clock drift, never substantial downsampling (e.g. mGBA).
inline bool nearUnityAudioRates(int input, int output) {
    return input > 0 && output > 0 && input != output &&
        static_cast<double>(input) / output >= 0.995 && static_cast<double>(input) / output <= 1.005;
}
class NearUnityAudio {
    std::vector<int16_t> samples_;
    uint64_t position_ = 0; // Units of 1/output; deterministic across buffer boundaries.
public:
    void reset() { samples_.clear(); position_ = 0; }
    std::vector<int16_t> convert(const int16_t *data, size_t frames, int input, int output, int volume) {
        std::vector<int16_t> result;
        if (!frames || !nearUnityAudioRates(input, output)) return result;
        samples_.insert(samples_.end(), data, data + frames * 2);
        const size_t count = samples_.size() / 2;
        result.reserve((frames + 4) * 2);
        while (position_ / output + 1 < count) {
            const size_t at = static_cast<size_t>(position_ / output);
            const double fraction = static_cast<double>(position_ % output) / output;
            for (size_t channel = 0; channel < 2; ++channel) {
                const double value = (samples_[2 * at + channel] * (1.0 - fraction) +
                    samples_[2 * (at + 1) + channel] * fraction) * volume / 100.0;
                result.push_back(static_cast<int16_t>(std::max(-32768.0, std::min(32767.0, value))));
            }
            position_ += input;
        }
        const size_t consumed = std::min(static_cast<size_t>(position_ / output), count - 1);
        samples_.erase(samples_.begin(), samples_.begin() + consumed * 2);
        position_ -= consumed * output;
        return result;
    }
};
} // namespace retrou
