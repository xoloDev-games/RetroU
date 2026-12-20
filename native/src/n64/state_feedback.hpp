#pragma once
#include <cstdint>
#include <string>

class N64StateFeedback {
public:
    void reset() { busy_ = false; message_.clear(); error_ = false; }
    void begin(bool saving, int slot) {
        saving_ = saving; slot_ = slot; busy_ = true; error_ = false;
        message_ = std::string(saving ? "Guardando estado" : "Cargando estado") + slotLabel();
    }
    bool complete(int result, uint32_t now) {
        if (!busy_ || result == 0) return false;
        busy_ = false; error_ = result < 0; shownAt_ = now;
        message_ = std::string(error_ ? (saving_ ? "No se pudo guardar" : "No se pudo cargar") :
                                      (saving_ ? "Estado guardado" : "Estado cargado")) + slotLabel();
        return true;
    }
    bool tick(uint32_t now) {
        if (busy_ || message_.empty() || uint32_t(now - shownAt_) < 3000) return false;
        message_.clear(); return true;
    }
    bool busy() const { return busy_; }
    bool saving() const { return saving_; }
    bool error() const { return error_; }
    const std::string &message() const { return message_; }
private:
    std::string slotLabel() const { return " \xC2\xB7 Ranura " + std::to_string(slot_ + 1); }
    bool busy_ = false, saving_ = true, error_ = false;
    int slot_ = 0;
    uint32_t shownAt_ = 0;
    std::string message_;
};
