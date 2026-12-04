# Validación de RetroU v0.3.0

El usuario confirma pruebas en Wii U física con WUHB/Aroma el 2026-12-03.

| IDs | Resultado |
|---|---|
| ATARI-1..8 | OK: arranque, catálogo, navegación/assets, mandos/periféricos, estados, HOME/reapertura, audio/imagen e instalación |
| REG-ATARI | OK de la ronda de siete apps; cambios posteriores N64 verificados por separado |
| N64-18 | OK: estados vuelven a la raíz del menú rápido, con pausa, miniaturas y toast |
| NAV-14 | OK: reinicio redundante retirado de N64; navegación y ajustes conservados |
| N64-19 | Sustituido por NAV-14; no se declara probado el reinicio eliminado |
| REL-4 | Descartado por el usuario: no se solicitan ni afirman pruebas físicas RPX/Tiramisu |

Suite detallada: atari2600-validation.md y n64-menu-validation.md. Las suites históricas conservan su contexto, y este registro prevalece para v0.3.0. Las verificaciones host/build no sustituyen la confirmación física. No quedan pruebas funcionales WUHB pendientes para esta liberación; la ampliación Atari multicore es trabajo posterior.
