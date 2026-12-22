# Trucos Libretro en NES, SNES, GBA/GB/GBC y MSX

Fecha: 2026-12-21. Implementación local; pendiente de validación en Wii U
WUHB/Aroma. Este documento resume la investigación de los cores y el panel
añadido.

## Investigación por core

| App / core | `retro_cheat_reset` / `retro_cheat_set` | Formato que acepta | Fuente libretro-database |
|---|---|---|---|
| NES / FCEUmm | Sí, implementados | RAW `xxxx:xx`, `xxxx?xx:xx`, Game Genie y Pro Action Replay (varios códigos separados por `+`, `,`, `;`, `_` o espacio) | `Nintendo - Nintendo Entertainment System` (2265 `.cht`) |
| SNES / Snes9x | Sí, implementados | Pro Action Replay / Game Genie | `Nintendo - Super Nintendo Entertainment System` (2773 `.cht`) |
| GBA / mGBA | Sí, implementados | GameShark/Code Breaker/Game Genie; admite varios códigos con `+` | `Nintendo - Game Boy Advance` (517), `Game Boy` (1496) y `Game Boy Color` (960) |
| MSX / blueMSX | Sí, implementados | Formato MFC (`0,addr,val` o `addr:val:size`); hook de lectura en `SlotManager` | `Microsoft - MSX` (553) y `Microsoft - MSX2` (185) |
| FBNeo | **No**: `retro_cheat_reset()` y `retro_cheat_set()` son vacíos en el core Libretro fijado | — | — |
| Atari (Stella 2014, a5200, ProSystem) | **No**: `retro_cheat_reset()` y `retro_cheat_set()` son vacíos | — | — |

El motor interno de FBNeo (`cheat.cpp`/`conc.cpp`) carga sus propios formatos
(`.ini`, `.dat`, `cheat.dat` en `support/cheats`) y los expone como opciones de
core, no mediante la API Libretro de trucos. Por eso el panel de RetroU FBNeo
—y el de Atari— muestran «Trucos no disponibles» y no descargan archivos.

## Implementación

- `native/src/libretro_cheat_panel.hpp` replica el flujo del panel N64:
  descarga un `.cht`, valida que contenga trucos, permite seleccionar códigos,
  activar/desactivar, guardar selección y «Activar automáticamente» por ROM en
  un `.conf` junto al `.cht` (con huella SHA-256 del catálogo para invalidar
  selecciones si cambia el archivo).
- `native/src/libretro_cheat_catalog.hpp` fija la revisión
  `2e90a30e1d9c97d254d4a8cf1a73c0c92a33c6d8` de `libretro/libretro-database` y
  contiene solo nombres de archivo, sin contenido de trucos. La búsqueda prueba
  título normalizado exacto y, si no, título base sin etiquetas de región solo
  cuando hay una coincidencia única.
- Los `.cht` de libretro-database usan el formato RetroArch `cheatN_desc` /
  `cheatN_code`; en MSX las entradas `address`/`value` se convierten al formato
  MFC decimal `0,addr,val`.
- `RplCore` expone `cheatReset()`, `cheatSet()` y `cheatsSupported()`; en las
  apps Libretro llaman a las funciones del core estático y en Atari a las
  variantes aisladas por prefijo.
- Acceso: `X` en biblioteca → «Opciones de la ROM» → «Trucos», y en partida
  `HOME` → «Trucos». Los cambios se aplican en caliente mientras el juego está
  pausado o en marcha. En la biblioteca, para que un truco quede activo al
  lanzar la ROM hay que marcar «Activar trucos» o «Activar automáticamente»,
  igual que en N64.
- Ruta local: `sd:/retrou/config/<app>/cheats/<archivo>.cht`. Los archivos
  descargados usan el nombre saneado del catálogo; también se puede copiar un
  `.cht` con el nombre del título de la ROM.

## Pruebas locales

- `native/tests/libretro_cheats_test.cpp`: parseo de `.cht` NES/SNES/GBA, HTML
  básico, omisión de códigos vacíos, conversión MSX address/value a MFC,
  catálogo y resolución de archivo, selección/activación/automático, descarga
  simulada y mensaje de no soportado para FBNeo.
- Compilación de las seis apps Libretro/Atari con el panel integrado.
- Pendiente de validar en Wii U: descarga real, aplicación en cada core
  (FCEUmm, Snes9x, mGBA y blueMSX), activación en caliente y persistencia por
  ROM.

## Ajustes 2026-12-21 (segunda ronda)

- Con la ROM en ejecución el panel ya no muestra la fila «Descargar trucos» ni
  permite iniciar descargas (también en N64); las descargas pendientes se
  cancelan al lanzar la ROM. La descarga desde la biblioteca (`X` → Trucos)
  sigue disponible.
- En partida online NES/SNES el host es autoritativo en trucos: sus códigos
  activos viajan como claves `cheat.N` dentro del perfil de netplay, se aplican
  en el guest antes de sincronizar el estado y se reenvían si el host los
  cambia durante la partida (antes de reanudar). El guest no puede modificar
  trucos durante una partida online.
- La UI/estado de trucos en el guest muestra los trucos locales, pero los
  aplicados en el core son los del perfil del host mientras dure la sesión
  online.
- Protocolo de netplay actualizado a v5: Cemu y la SD deben usar el mismo
  build; mezclar v4 y v5 provoca rechazo por versión de protocolo distinta.
