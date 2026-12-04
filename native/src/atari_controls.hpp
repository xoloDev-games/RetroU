#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>

namespace retrou {
inline int16_t atariAnalogAxis(float value) {
    if (!std::isfinite(value)) return 0;
    return static_cast<int16_t>(std::lround(std::max(-1.0f, std::min(1.0f, value)) * 32767.0f));
}
inline const char *atariActionName(int action) {
    static const char *const names[16] = {
        "Disparo", "Disparo paleta", "Select", "Reset", "Arriba", "Abajo", "Izquierda", "Derecha",
        "Boton auxiliar 1", "Boton auxiliar 2", "Dificultad izq. A", "Dificultad der. A",
        "Dificultad izq. B", "Dificultad der. B", "Color", "Blanco y negro"};
    return action >= 0 && action < 16 ? names[action] : "?";
}
inline std::string atariOptionName(const std::string &key, const std::string &fallback) {
    if (key == "stella2014_color_depth") return "Profundidad de color (reiniciar)";
    if (key == "stella2014_palette") return "Paleta de colores";
    if (key == "stella2014_mix_frames") return "Mezcla de fotogramas";
    if (key == "stella2014_low_pass_filter") return "Filtro de audio";
    if (key == "stella2014_low_pass_range") return "Intensidad del filtro de audio";
    if (key == "stella2014_paddle_digital_sensitivity") return "Paletas: sensibilidad digital";
    if (key == "stella2014_paddle_analog_sensitivity") return "Paletas: sensibilidad del stick";
    if (key == "stella2014_paddle_analog_response") return "Paletas: respuesta del stick";
    if (key == "stella2014_paddle_analog_deadzone") return "Paletas: zona muerta del stick";
    if (key == "stella2014_stelladaptor_analog_sensitivity") return "Stelladaptor: sensibilidad";
    if (key == "stella2014_stelladaptor_analog_center") return "Stelladaptor: centro";
    return fallback;
}
inline std::string atariOptionLabel(const std::string &value, const std::string &fallback) {
    if (value == "disabled") return "Desactivado";
    if (value == "enabled") return "Activado";
    if (value == "16bit") return "16 bits";
    if (value == "24bit") return "24 bits";
    if (value == "standard") return "Estandar";
    if (value == "linear") return "Lineal";
    if (value == "quadratic") return "Cuadratica";
    if (value == "mix") return "Mezcla simple";
    if (value.rfind("ghost_", 0) == 0) return "Estela CRT (" + value.substr(6) + "%)";
    return fallback;
}
inline const char *atariActionToken(int action) {
    static const char *const names[16] = {
        "Fire", "PaddleFire", "Select", "Reset", "Up", "Down", "Left", "Right",
        "Aux1", "Aux2", "LeftDiffA", "RightDiffA", "LeftDiffB", "RightDiffB", "Color", "BlackWhite"};
    return action >= 0 && action < 16 ? names[action] : "?";
}
}
