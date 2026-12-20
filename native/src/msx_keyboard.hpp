#pragma once
#include <libretro.h>
#include <array>
#include <cstdint>
namespace retrou {
// blueMSX supplies its own gamepad-operated OSK (Select). This helper adds
// per-ROM shortcut keys without a second keyboard overlay.
class MsxKeyboard {
public:
    void map(unsigned action, unsigned key);
    void update(uint16_t buttons, std::array<bool, RETROK_LAST> &keys) const;
    static const char *keyName(unsigned key);
private:
    std::array<unsigned, 16> bindings_{};
};
}
