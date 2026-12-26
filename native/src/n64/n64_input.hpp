#pragma once

#include "input.h" // evaluador genérico del motor N64

#include "rumble_pulse.hpp"
#include <array>
#include <cstdint>
#include <vpad/input.h>

class N64InputBridge {
public:
    N64InputBridge();

    // -1: libre, 0: GamePad, 1..4: slot lógico de mando externo de RetroU.
    void assign(int port, int device);
    int assignedPortCount() const {
        int count = 0;
        for (int p = 0; p < 4; ++p) if (devices_[p] >= 0) ++count;
        return count;
    }
    void setChannel(int slot, int channel); // canal físico KPAD o -1
    void setMap(int type, const input_map &map);
    void poll(uint32_t ports[4], bool suppressConfirm = false); // una vez por VI
    uint32_t menuPressed(); // A=1, B=2, arriba=4, abajo=8, izq=16, der=32
    bool menuConfirmHeld() const;
    bool homePressed();
    uint32_t gamepadButtons() const { return gamepad_present_ ? last_pad_.hold : 0; }
    void rumble(int port, bool enabled);
    void setRumbleAllowed(int port, bool allowed);
    void stopRumble();
    uint32_t physicalSources(int port) const;
    uint32_t deviceSources(int device) const;
    int pressedADevice() const { return pressed_a_device_; }
    unsigned connectedDevices() const;

private:
    std::array<int, 4> devices_{{0, -1, -1, -1}};
    std::array<int, 4> channels_{{-1, -1, -1, -1}};
    std::array<int, 4> types_{{-1, -1, -1, -1}};
    std::array<int, 4> present_{{-1, -1, -1, -1}};
    std::array<RumblePulse, 4> rumble_{};
    void updateMotor(int port, bool active);
    std::array<bool, 4> rumble_allowed_{{true, true, true, true}};
    std::array<bool, 4> motor_on_{{false, false, false, false}};
    std::array<input_map, INPUT_TYPES> maps_{};
    VPADStatus last_pad_{};
    bool gamepad_present_ = false;
    int pressed_a_device_ = -1;
    std::array<uint32_t, 5> last_menu_bits_{};
    std::array<bool, 5> last_home_{};
};
