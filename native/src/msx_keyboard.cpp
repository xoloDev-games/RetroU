#include "msx_keyboard.hpp"
namespace retrou {
void MsxKeyboard::map(unsigned action, unsigned key)
{ if (action < bindings_.size() && key < RETROK_LAST) bindings_[action] = key; }
void MsxKeyboard::update(uint16_t buttons, std::array<bool, RETROK_LAST> &keys) const
{
    keys.fill(false);
    for (unsigned i = 0; i < bindings_.size(); ++i)
        if (bindings_[i] && (buttons & (1u << i))) keys[bindings_[i]] = true;
}
const char *MsxKeyboard::keyName(unsigned key)
{
    switch (key) {
    case RETROK_SPACE: return "Espacio";
    case RETROK_RETURN: return "Enter";
    case RETROK_F1: return "F1";
    case RETROK_F2: return "F2";
    case RETROK_F3: return "F3";
    case RETROK_F4: return "F4";
    case RETROK_F5: return "F5";
    case RETROK_ESCAPE: return "Escape";
    default: return "Sin tecla";
    }
}
}
