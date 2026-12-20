# Informe Fase 0 — Paso 0.0: Reconocer el código

**Fecha:** 2026-12-19  
**Rama:** feat/netplay  
**Commit base:** e8d73e3

## Resumen

Se localizaron en el repositorio los puntos de entrada/salida del modelo Libretro:
`retro_run`, `retro_set_input_state`, savestates y SRAM.

## Rutas encontradas

### `retro_run`
- **Declaración:** `native/cores/libretro.h` (línea 4651, 8081)
- **Invocación:** `native/src/rpl_core.cpp`
  - Línea 794: `run_ = reinterpret_cast<RunFn>(resolve("retro_run", error));`
  - Línea 884: `run_ = retro_run;`
  - Línea 1285: `run_();` dentro de `RplCore::runFrame()`

### `retro_set_input_state`
- **Declaración:** `native/cores/libretro.h` (línea 7952)
- **Invocación:** `native/src/rpl_core.cpp`
  - Línea 789: `set_input_state_ = reinterpret_cast<SetInputStateFn>(resolve("retro_set_input_state", error));`
  - Línea 878: `set_input_state_ = retro_set_input_state;`

### Savestates (`retro_serialize` / `retro_unserialize`)
- **Declaraciones:** `native/cores/libretro.h`
  - `retro_serialize_size()` — línea 8103
  - `retro_serialize()` — línea 8117
  - `retro_unserialize()` — línea 8126
- **Invocación:** `native/src/rpl_core.cpp`
  - Líneas 886-888: `serialize_size_`, `serialize_`, `unserialize_`
  - `saveState()` (línea ~1400): llama `serialize_size_()` y `serialize_()`
  - `loadState()` (línea ~1450): llama `unserialize_()`

### SRAM (`retro_get_memory_data` / `retro_get_memory_size`)
- **Declaraciones:** `native/cores/libretro.h`
  - `retro_get_memory_data()` — línea 8222
  - `retro_get_memory_size()` — línea 8236
- **Invocación:** `native/src/rpl_core.cpp`
  - `loadSram()` / `saveSram()`: usan `get_memory_data_(RETRO_MEMORY_SAVE_RAM)` y `get_memory_size_(RETRO_MEMORY_SAVE_RAM)`

### Suite de pruebas en host
- **Directorio:** `native/tests/`
- **Archivos de prueba:** 29 archivos (`.cpp`, `.c`, `.hpp`, `.h`, `.py`)
- **Runner:** `native/tests/run-host-tests.cmd`
- **Soporte:** `native/tests/support/` (host_fs.hpp, whb/sdcard.h, curl, curl.h, etc.)

### Test core
- `native/cores/test_core.cpp`: stub mínimo de libretro (sin serialize, sin memory)
- `gx2_core_test_main.cpp`: usa `RplCore` como `FrontendCore`

## Notas

- El frontend usa `RplCore` (clase en `native/src/rpl_core.hpp`) como API unificada para cores `.rpl` y estáticos.
- N64 usa el motor Not64 directamente (`native/src/n64/`) sin Libretro.
- Los savestates de N64 están en `native/src/n64/n64_states.c` (4 slots, con `savestates_job`).
- Los savestates Libretro usan `retro_serialize`/`retro_unserialize` de RplCore.
