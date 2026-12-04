# PLAN DE TRABAJO ANATÓMICO

> **Estado Global:** IMPLEMENTACIÓN Y PAQUETE LOCAL VERIFICADOS; hardware pendiente ATARI-1..8/REG-ATARI
> **Orquestador:** Codex
> **Fecha:** 2026-12-03

Alcance autorizado: Atari 2600 con un solo core Stella 2014. Base main v0.2.2; rama codex/atari-2600. Conservar las seis apps y los datos del usuario. Sin PS1, multicore ni netplay: Kaillera queda como posibilidad. El plan SEGA está preservado en native/build/worktrees/sega/PLAN.md y en el stash anterior. El usuario autoriza el código, arte y compilación Atari. No operar Cemu ni escribir en SD; no publicar un release nuevo.

---

## Tareas

### [x] Tarea 1: Build estático Stella 2014

- **ID:** TASK-301
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Build estático Stella 2014.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/cores/build-static-cores.sh`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/cores/build-static-cores.sh. Fijar revisión 7d1361e407e63f29e52892655069e5fb4096e691; añadir atari2600 y compilar platform=wiiu sin modificar upstream. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 2: Arte Atari

- **ID:** TASK-302
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Arte Atari.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/assets/generated/atari2600-controller.png`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/assets/generated/atari2600-controller.png. Generar con imagegen desde la referencia CX40; transparencia, un botón rojo y hotspots coherentes. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 3: Trazabilidad de arte

- **ID:** TASK-303
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Trazabilidad de arte.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/assets/generated/atari2600-prompts.json`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/assets/generated/atari2600-prompts.json. Registrar prompt, herramienta y hashes exactos de referencia y resultado. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 4: Exportación de iconos y splash

- **ID:** TASK-304
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Exportación de iconos y splash.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/tools/generate_console_assets.py`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/tools/generate_console_assets.py. Exportar Atari con identidad RetroU y splash TV/DRC centrados, conservando las otras apps. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 5: Targets Wii U y staging

- **ID:** TASK-305
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Targets Wii U y staging.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/CMakeLists.txt`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/CMakeLists.txt. Añadir retrou_atari2600_gx2 y RetroAtari2600U WUHB/RPX, core estático y assets embebidos. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 6: Biblioteca Atari

- **ID:** TASK-306
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Biblioteca Atari.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/retrou_data.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/gx2/retrou_data.cpp. Escanear atari2600 y extensiones realmente admitidas; aislar rutas y catálogo, reutilizar escaneo asíncrono. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 7: Assets Atari

- **ID:** TASK-307
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Assets Atari.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/retrou_assets.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/retrou_assets.cpp. Añadir catálogo Atari - 2600 y metadata por sistema sin rutas inventadas ni bloqueos UI. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 8: Runtime y entradas Atari

- **ID:** TASK-308
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Runtime y entradas Atari.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/rpl_core.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/rpl_core.cpp. Usar dos puertos, acciones de joystick y switches correctos, opciones por ROM y estados reales; sin netplay. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 9: Interfaz y mapeo Atari

- **ID:** TASK-309
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Interfaz y mapeo Atari.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp. Adaptar nombres, acciones, marcador del joystick CX40 y dos puertos; reutilizar HOME, perfiles, opciones y toasts. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 10: Pruebas de catálogo

- **ID:** TASK-310
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Pruebas de catálogo.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/tests/library_test.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/tests/library_test.cpp. Verificar formatos, aislamiento de carpeta/datos y no regresión del escáner existente. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 11: Pruebas de assets

- **ID:** TASK-311
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Pruebas de assets.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/tests/assets_test.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/tests/assets_test.cpp. Verificar catálogo y URL Atari con transporte simulado y preservar rutas de otras apps. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 12: Licencia de motor

- **ID:** TASK-312
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Licencia de motor.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/licenses/Stella2014.txt`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/licenses/Stella2014.txt. Conservar licencia exacta upstream GPL y avisos de distribución. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 13: Índice de licencias

- **ID:** TASK-313
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Índice de licencias.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/LICENSES.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/LICENSES.md. Atribuir Stella, licencia combinada y fuentes correspondientes. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 14: Créditos

- **ID:** TASK-314
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Créditos.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/CREDITS.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/CREDITS.md. Atribuir autores de Stella 2014/Libretro y procedencia del arte IA. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 15: Paquete local reproducible

- **ID:** TASK-315
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Paquete local reproducible.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/tools/package_release.py`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/tools/package_release.py. Añadir séptima app/pin/fuentes y rutas Atari con C-BIOS existente; no publicar release ni incluir ROMs. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 16: Suite Atari hardware

- **ID:** TASK-316
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Suite Atari hardware.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/atari2600-validation.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/docs/atari2600-validation.md. Definir ATARI-1..8 y REG-ATARI, WUHB/Aroma y RPX/Tiramisu separados, sin inventar OK hardware. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 17: Guía Atari

- **ID:** TASK-317
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Guía Atari.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/atari2600-usage.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/docs/atari2600-usage.md. Documentar rutas, formatos, switches, controles especiales, límites del core y BIOS reales. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 18: README de producto

- **ID:** TASK-318
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** README de producto.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/README.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/README.md. Anunciar Atari como experimental y enlazar guía/suite; Kaillera solo posibilidad futura. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 19: Build nativo

- **ID:** TASK-319
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Build nativo.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/README.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/README.md. Documentar los siete targets y reconstrucción exacta. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 20: Contexto y decisiones

- **ID:** TASK-320
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Contexto y decisiones.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/AGENTS.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/AGENTS.md. Registrar autorización actual, core, rutas, ramas y límites sin borrar historial. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 21: Pendientes canónicos

- **ID:** TASK-321
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Pendientes canónicos.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/PENDIENTES.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/PENDIENTES.md. Registrar ATARI-1..8 y REG-ATARI implementados localmente pero pendientes de hardware. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 22: Verificación de paquete

- **ID:** TASK-322
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Verificación de paquete.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/build/atari2600-verification.json`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md y PLAN.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/build/atari2600-verification.json. Ejecutar suites, siete pares WUHB/RPX, CRC/hashes/fuentes/avisos, contenido libre y extraer solo en build. No ampliar alcance; comunicar fallos reales. Imprimir [TASK_COMPLETE] solo tras verificar el resultado local."
- **Verificación de Éxito:**
  - [ ] Archivo o recurso verificado mediante lectura, compilación, prueba o inspección visual apropiada; resultados físicos pendientes si aplica.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

## Evidencia local y entrega

Stella 2014 platform=wiiu compilado sin cambios upstream; siete pares WUHB/RPX y stage_apps final con exit 0. Nueve suites host OK; biblioteca y transición/runtime recompiladas tras sus últimos cambios, con exit 0. Arte inspeccionado, alpha/dimensiones/hashes comprobados. Paquete local v0.3.0-atari.1 y fuentes verificados por CRC/SHA-256, catorce ejecutables iguales al staging y solo nueve ROM C-BIOS permitidas; sin juegos/BIOS originales. Evidencia ignorada native/build/atari2600-verification.json. Esta lista completada se refiere al trabajo local, nunca a validación física. ATARI-1..8 y REG-ATARI quedan abiertos con WUHB/Aroma. REL-4 fue descartado por decisión del usuario el 2026-12-03; no se solicitan pruebas RPX/Tiramisu. No se operó Cemu, no se escribió en SD, no se implementó Kaillera ni se publicó release nuevo.

Confirmación del usuario 2026-12-03: ATARI-1..8 y REG-ATARI OK en Wii U WUHB/Aroma. N64-18/NAV-14 son una ronda posterior separada de navegación de estados y eliminación del reinicio redundante; N64-19 fue sustituido sin marcarlo aprobado. Ver PENDIENTES.md. REL-4 sigue descartado.
