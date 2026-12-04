# RetroU v0.3.0 — Atari 2600 y menú N64

- Nueva app RetroU Atari 2600 con Stella 2014, dos mandos, switches de consola, paletas y teclado numérico según cartucho/core.
- Biblioteca RetroU con vistas, búsqueda, favoritos, carátulas, fondos y configuración por juego; arte CX40 creado con asistencia de IA desde la referencia del usuario.
- Atari conserva guardados, cuatro estados con miniaturas, confirmaciones, HOME y datos separados de las otras consolas.
- N64 vuelve al menú rápido principal tras guardar o cargar, conservando pausa, miniaturas y toast; se descartan pulsaciones pendientes al finalizar la operación.
- Retirada la opción redundante «Reiniciar y aplicar» de N64. Se conserva en las seis apps Libretro para aplicar sus opciones guardadas al nuevo arranque.

Siete WUHB y siete RPX, fuentes correspondientes de siete motores, avisos y C-BIOS libre MSX integrada. Descomprimir en la raíz de la SD combinando carpetas y conservando datos. ROMs Atari 2600: `sd:/retrou/roms/atari2600/`, `.a26`, `.bin`, `.mvc` sin comprimir. No se incluyen juegos ni BIOS originales.

El usuario confirmó ATARI-1..8, REG-ATARI, N64-18 y NAV-14 en Wii U WUHB/Aroma el 2026-12-03. Pruebas físicas RPX/Tiramisu descartadas por decisión del usuario; no se declaran aprobadas.

Hecho con asistencia de IA (OpenAI Codex), dirigido y publicado por xoloDev-games. Aportaciones propias MIT; motores y dependencias conservan sus licencias, incluidas restricciones no comerciales de Snes9x y FBNeo. Stella 2014 conserva GPL v2 o posterior. Créditos y fuentes incluidos. No se añade patrocinio al repositorio.

Atari 5200/7800 y cambio de core se desarrollarán en una rama posterior dentro del mismo RetroU Atari; no están incluidos en v0.3.0. Kaillera sigue como posibilidad futura. No se implementa netplay.
