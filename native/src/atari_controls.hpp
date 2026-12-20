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
inline const char *atariActionName(int action, const std::string &system = "atari2600") {
    static const char *const a5200[16] = {"Disparo 2 (P1)", "Tecla * (P1)", "Pausa (P1)", "Start (P1)",
        "Arriba", "Abajo", "Izquierda", "Derecha", "Disparo 1", "Tecla # (P1)",
        "Teclado en pantalla (P1)", "Tecla 0 (P1)", "Tecla 3 (P1)", "Tecla 1 (P1)", "Tecla 7 (P1)", "Tecla 5 (P1)"};
    static const char *const a7800[16] = {"Disparo 1", "Sin funcion", "Select", "Pausa", "Arriba", "Abajo", "Izquierda", "Derecha",
        "Disparo 2", "Reset", "Dificultad izquierda", "Dificultad derecha", "Sin funcion", "Sin funcion", "Sin funcion", "Sin funcion"};
    if (action < 0 || action >= 16) return "?";
    if (system == "atari5200") return a5200[action];
    if (system == "atari7800") return a7800[action];
    static const char *const names[16] = {
        "Disparo", "Disparo paleta", "Select", "Reset", "Arriba", "Abajo", "Izquierda", "Derecha",
        "Boton auxiliar 1", "Boton auxiliar 2", "Dificultad izq. A", "Dificultad der. A",
        "Dificultad izq. B", "Dificultad der. B", "Color", "Blanco y negro"};
    return action >= 0 && action < 16 ? names[action] : "?";
}
inline std::string atariOptionName(const std::string &key, const std::string &fallback) {
    if (key == "a5200_bios") return "BIOS 5200 (reiniciar)";
    if (key == "a5200_analog_sensitivity") return "Sensibilidad del stick 5200";
    if (key == "a5200_analog_deadzone") return "Zona muerta del stick 5200";
    if (key == "prosystem_color_depth") return "Profundidad de color (reiniciar)";
    if (key == "prosystem_low_pass_filter") return "Filtro de audio";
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
inline const char *atariActionToken(int action, const std::string &system = "atari2600") {
    static const char *const a5200[16] = {"Fire2","Star","Pause","Start","Up","Down","Left","Right","Fire1","Hash","Keypad","Key0","Key3","Key1","Key7","Key5"};
    static const char *const a7800[16] = {"Fire1","UnusedY","Select","Pause","Up","Down","Left","Right","Fire2","Reset","LeftDifficulty","RightDifficulty","UnusedL2","UnusedR2","UnusedL3","UnusedR3"};
    if (action < 0 || action >= 16) return "?";
    if (system == "atari5200") return a5200[action];
    if (system == "atari7800") return a7800[action];
    static const char *const names[16] = {
        "Fire", "PaddleFire", "Select", "Reset", "Up", "Down", "Left", "Right",
        "Aux1", "Aux2", "LeftDiffA", "RightDiffA", "LeftDiffB", "RightDiffB", "Color", "BlackWhite"};
    return action >= 0 && action < 16 ? names[action] : "?";
}
}
