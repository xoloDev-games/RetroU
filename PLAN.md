# PLAN DE TRABAJO ANATÓMICO

> **Estado Global:** IMPLEMENTACIÓN LOCAL COMPLETA; HARDWARE PENDIENTE
> **Orquestador:** Codex
> **Fecha:** 2026-12-03

---

## Tareas

### [x] Tarea 1: native/cores/build-static-cores.sh

- **ID:** TASK-401
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Fijar a5200 40c6f2f1ad4a3145b328d5baaf010fae6c7e752b y ProSystem 8a88014287c7a01cd568067e5a557d0a2b2a051f; compilar con platform=wiiu sin importar RetroArch.
- **Archivos / Recursos Afectados:**
  - `native/cores/build-static-cores.sh`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/cores/build-static-cores.sh. Fijar a5200 40c6f2f1ad4a3145b328d5baaf010fae6c7e752b y ProSystem 8a88014287c7a01cd568067e5a557d0a2b2a051f; compilar con platform=wiiu sin importar RetroArch. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Dos bibliotecas estáticas Wii U verificadas.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 2: tools/isolate_core_symbols.py

- **ID:** TASK-402
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Crear archivos estáticos aislados por prefijo de símbolos globales definidos, conservando referencias externas de libc y símbolos débiles compartidos.
- **Archivos / Recursos Afectados:**
  - `tools/isolate_core_symbols.py`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente tools/isolate_core_symbols.py. Crear archivos estáticos aislados por prefijo de símbolos globales definidos, conservando referencias externas de libc y símbolos débiles compartidos. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] nm comprueba APIs prefijadas y ausencia de APIs Libretro sin prefijo.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 3: native/src/atari_family.hpp

- **ID:** TASK-403
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Definir sistemas 2600/5200/7800, motores, rutas de datos y validación de formatos/cabeceras; no inferir sistema de un BIN sin cabecera fuera de su carpeta.
- **Archivos / Recursos Afectados:**
  - `native/src/atari_family.hpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/src/atari_family.hpp. Definir sistemas 2600/5200/7800, motores, rutas de datos y validación de formatos/cabeceras; no inferir sistema de un BIN sin cabecera fuera de su carpeta. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Fixtures de encabezados válidos, cruzados y truncados; rutas separadas y 2600 legacy intacto.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 4: native/src/atari_core_api.hpp

- **ID:** TASK-404
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Exponer tablas Libretro tipadas para los tres motores aislados dentro de una sola aplicación.
- **Archivos / Recursos Afectados:**
  - `native/src/atari_core_api.hpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/src/atari_core_api.hpp. Exponer tablas Libretro tipadas para los tres motores aislados dentro de una sola aplicación. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Compila y cada tabla apunta exclusivamente a su motor.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 5: native/CMakeLists.txt

- **ID:** TASK-405
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Enlazar tres motores aislados en el target Atari existente, con etiqueta RetroU Atari y una sola salida de app.
- **Archivos / Recursos Afectados:**
  - `native/CMakeLists.txt`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/CMakeLists.txt. Enlazar tres motores aislados en el target Atari existente, con etiqueta RetroU Atari y una sola salida de app. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] WUHB/RPX únicos para Atari; sin duplicar app ni símbolos.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 6: native/src/rpl_core.hpp

- **ID:** TASK-406
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Añadir selección de motor Atari y su identidad, sin permitir cambiar mientras haya una ROM cargada.
- **Archivos / Recursos Afectados:**
  - `native/src/rpl_core.hpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/src/rpl_core.hpp. Añadir selección de motor Atari y su identidad, sin permitir cambiar mientras haya una ROM cargada. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Contrato de selector y estado activo definidos; otros targets compilan.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 7: native/src/rpl_core.cpp

- **ID:** TASK-407
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Cerrar/deinicializar el motor anterior antes de inicializar el siguiente; limpiar callbacks, opciones, vídeo, audio e input; despachar API por sistema.
- **Archivos / Recursos Afectados:**
  - `native/src/rpl_core.cpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/src/rpl_core.cpp. Cerrar/deinicializar el motor anterior antes de inicializar el siguiente; limpiar callbacks, opciones, vídeo, audio e input; despachar API por sistema. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Enlace de tres cores y logs de transiciones; error no ejecuta el motor anterior.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 8: native/src/gx2/retrou_data.cpp

- **ID:** TASK-408
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Escanear carpetas atari2600/atari5200/atari7800 en un catálogo; validar formatos y rechazar cabeceras de otro sistema, conservando favoritos y rutas legacy.
- **Archivos / Recursos Afectados:**
  - `native/src/gx2/retrou_data.cpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/src/gx2/retrou_data.cpp. Escanear carpetas atari2600/atari5200/atari7800 en un catálogo; validar formatos y rechazar cabeceras de otro sistema, conservando favoritos y rutas legacy. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Catálogo de fixtures correcto por sistema, sin ZIP ni BIOS contadas.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 9: native/src/atari_controls.hpp

- **ID:** TASK-409
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Etiquetas y mapas de acciones correctos para joystick/switches 2600, analógico/teclado 5200 y dos botones/switches 7800.
- **Archivos / Recursos Afectados:**
  - `native/src/atari_controls.hpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/src/atari_controls.hpp. Etiquetas y mapas de acciones correctos para joystick/switches 2600, analógico/teclado 5200 y dos botones/switches 7800. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Acciones y ejes coinciden con las fuentes fijadas de cada core.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 10: native/src/gx2/gx2_core_test_main.cpp

- **ID:** TASK-410
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Integrar selector Todos/2600/5200/7800 con cambio de core automático por ROM, rutas y perfiles por motor, opciones vigentes y diagramas de control adecuados.
- **Archivos / Recursos Afectados:**
  - `native/src/gx2/gx2_core_test_main.cpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/src/gx2/gx2_core_test_main.cpp. Integrar selector Todos/2600/5200/7800 con cambio de core automático por ROM, rutas y perfiles por motor, opciones vigentes y diagramas de control adecuados. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Una app, un motor activo; estados/saves/mapas nuevos separados; 2600 conserva datos y ajustes.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 11: native/src/retrou_assets.cpp

- **ID:** TASK-411
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Rutas de catálogo e imágenes Atari por sistema, manteniendo caché existente 2600.
- **Archivos / Recursos Afectados:**
  - `native/src/retrou_assets.cpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/src/retrou_assets.cpp. Rutas de catálogo e imágenes Atari por sistema, manteniendo caché existente 2600. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Pruebas de rutas 2600/5200/7800 y fallos sin pérdida de datos.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 12: tools/generate_console_assets.py

- **ID:** TASK-412
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Cambiar título de splash Atari a identidad familiar, conservando el CX40 autorizado y centrado.
- **Archivos / Recursos Afectados:**
  - `tools/generate_console_assets.py`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente tools/generate_console_assets.py. Cambiar título de splash Atari a identidad familiar, conservando el CX40 autorizado y centrado. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Logo/splash correctos para RetroU Atari.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 13: native/tests/atari_family_test.cpp

- **ID:** TASK-413
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Probar selección, formatos/cabeceras, rutas y rechazo de estados cruzados con fixtures sintéticos, sin juegos descargados.
- **Archivos / Recursos Afectados:**
  - `native/tests/atari_family_test.cpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/tests/atari_family_test.cpp. Probar selección, formatos/cabeceras, rutas y rechazo de estados cruzados con fixtures sintéticos, sin juegos descargados. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Suite host significativa pasa.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 14: native/tests/library_test.cpp

- **ID:** TASK-414
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Añadir catálogo de tres sistemas y colocación equivocada, sin romper las otras consolas.
- **Archivos / Recursos Afectados:**
  - `native/tests/library_test.cpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/tests/library_test.cpp. Añadir catálogo de tres sistemas y colocación equivocada, sin romper las otras consolas. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Prueba de biblioteca pasa con datos Atari y anteriores.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 15: native/tests/assets_test.cpp

- **ID:** TASK-415
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Añadir transporte simulado y rutas de recursos por cada Atari.
- **Archivos / Recursos Afectados:**
  - `native/tests/assets_test.cpp`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/tests/assets_test.cpp. Añadir transporte simulado y rutas de recursos por cada Atari. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Suite de assets pasa y conserva recursos existentes.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 16: native/tests/run-host-tests.cmd

- **ID:** TASK-416
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Incluir la nueva suite de familia Atari.
- **Archivos / Recursos Afectados:**
  - `native/tests/run-host-tests.cmd`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente native/tests/run-host-tests.cmd. Incluir la nueva suite de familia Atari. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Todas las suites host pasan con exit 0.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 17: tools/package_release.py

- **ID:** TASK-417
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Empaquetar una app Atari multicore, fuentes de tres motores/licencias, carpetas y estado experimental sin alterar el release v0.3.0 publicado.
- **Archivos / Recursos Afectados:**
  - `tools/package_release.py`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente tools/package_release.py. Empaquetar una app Atari multicore, fuentes de tres motores/licencias, carpetas y estado experimental sin alterar el release v0.3.0 publicado. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] ZIP local con una sola app Atari, fuentes exactas y sin ROMs/BIOS originales.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 18: LICENSES.md

- **ID:** TASK-418
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Registrar licencias a5200, Altirra y ProSystem, conservando avisos ajenos.
- **Archivos / Recursos Afectados:**
  - `LICENSES.md`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente LICENSES.md. Registrar licencias a5200, Altirra y ProSystem, conservando avisos ajenos. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Cada fuente incluida tiene su aviso correspondiente.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 19: CREDITS.md

- **ID:** TASK-419
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Dar crédito a autores a5200/Atari800/Altirra/ProSystem, asistencia IA y compilación Wii U.
- **Archivos / Recursos Afectados:**
  - `CREDITS.md`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente CREDITS.md. Dar crédito a autores a5200/Atari800/Altirra/ProSystem, asistencia IA y compilación Wii U. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Créditos contrastados con fuentes upstream.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 20: docs/atari-multicore-usage.md

- **ID:** TASK-420
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Documentar selector, carpetas/formatos, BIOS opcionales o internas y límites de controles/compatibilidad.
- **Archivos / Recursos Afectados:**
  - `docs/atari-multicore-usage.md`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente docs/atari-multicore-usage.md. Documentar selector, carpetas/formatos, BIOS opcionales o internas y límites de controles/compatibilidad. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Instrucciones coinciden con el código y fuentes primarias.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 21: docs/atari-multicore-validation.md

- **ID:** TASK-421
- **Herramientas MCP / Skills:** `[file_system | git]`
- **Objetivo:** Definir suite física solo WUHB/Aroma, cambios repetidos 2600/5200/7800, estados/controles/BIOS/assets y regresiones.
- **Archivos / Recursos Afectados:**
  - `docs/atari-multicore-validation.md`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, modificar únicamente docs/atari-multicore-validation.md. Definir suite física solo WUHB/Aroma, cambios repetidos 2600/5200/7800, estados/controles/BIOS/assets y regresiones. Respetar el mismo RetroU Atari, un motor activo y datos 2600 existentes."
- **Verificación de Éxito:**
  - [x] Pendientes explícitos sin inventar OK de hardware.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---


## Alcance

v0.3.0 ya publicado bajo xoloDev-games en main/tag bf432d814c5381f5018a623bc7b1a2f93f78d742. Nueva rama codex/atari-multicore. El usuario corrigió expresamente la propuesta de apps separadas: todo Atari va dentro del mismo RetroU con cambio de core. Se conservan las seis apps ajenas y la app/rutas 2600 como actualización compatible. Fuentes primarias: github.com/libretro/a5200, github.com/libretro/prosystem-libretro y docs.libretro.com/library/prosystem/. Las pruebas físicas nuevas quedan pendientes del usuario; no operar Cemu ni escribir en SD.

---

### [x] Tarea 22: Registrar licenses/A5200.txt

- **ID:** TASK-422
- **Herramientas MCP / Skills:** `[file_system]`
- **Objetivo:** Actualizar únicamente licenses/A5200.txt con el alcance Atari multicore y sus avisos/estado.
- **Archivos / Recursos Afectados:**
  - `licenses/A5200.txt`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, actualizar únicamente licenses/A5200.txt con el alcance autorizado: un RetroU Atari 2600/5200/7800, fuentes/licencias y hardware pendiente; mantener intacto v0.3.0 publicado."
- **Verificación de Éxito:**
  - [x] Archivo revisado y diff sin errores de espacios; no declara hardware nuevo aprobado.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 23: Registrar licenses/ProSystem.txt

- **ID:** TASK-423
- **Herramientas MCP / Skills:** `[file_system]`
- **Objetivo:** Actualizar únicamente licenses/ProSystem.txt con el alcance Atari multicore y sus avisos/estado.
- **Archivos / Recursos Afectados:**
  - `licenses/ProSystem.txt`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, actualizar únicamente licenses/ProSystem.txt con el alcance autorizado: un RetroU Atari 2600/5200/7800, fuentes/licencias y hardware pendiente; mantener intacto v0.3.0 publicado."
- **Verificación de Éxito:**
  - [x] Archivo revisado y diff sin errores de espacios; no declara hardware nuevo aprobado.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 24: Registrar licenses/Altirra-5200.txt

- **ID:** TASK-424
- **Herramientas MCP / Skills:** `[file_system]`
- **Objetivo:** Actualizar únicamente licenses/Altirra-5200.txt con el alcance Atari multicore y sus avisos/estado.
- **Archivos / Recursos Afectados:**
  - `licenses/Altirra-5200.txt`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, actualizar únicamente licenses/Altirra-5200.txt con el alcance autorizado: un RetroU Atari 2600/5200/7800, fuentes/licencias y hardware pendiente; mantener intacto v0.3.0 publicado."
- **Verificación de Éxito:**
  - [x] Archivo revisado y diff sin errores de espacios; no declara hardware nuevo aprobado.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 25: Registrar README.md

- **ID:** TASK-425
- **Herramientas MCP / Skills:** `[file_system]`
- **Objetivo:** Actualizar únicamente README.md con el alcance Atari multicore y sus avisos/estado.
- **Archivos / Recursos Afectados:**
  - `README.md`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, actualizar únicamente README.md con el alcance autorizado: un RetroU Atari 2600/5200/7800, fuentes/licencias y hardware pendiente; mantener intacto v0.3.0 publicado."
- **Verificación de Éxito:**
  - [x] Archivo revisado y diff sin errores de espacios; no declara hardware nuevo aprobado.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 26: Registrar native/README.md

- **ID:** TASK-426
- **Herramientas MCP / Skills:** `[file_system]`
- **Objetivo:** Actualizar únicamente native/README.md con el alcance Atari multicore y sus avisos/estado.
- **Archivos / Recursos Afectados:**
  - `native/README.md`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, actualizar únicamente native/README.md con el alcance autorizado: un RetroU Atari 2600/5200/7800, fuentes/licencias y hardware pendiente; mantener intacto v0.3.0 publicado."
- **Verificación de Éxito:**
  - [x] Archivo revisado y diff sin errores de espacios; no declara hardware nuevo aprobado.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 27: Registrar AGENTS.md

- **ID:** TASK-427
- **Herramientas MCP / Skills:** `[file_system]`
- **Objetivo:** Actualizar únicamente AGENTS.md con el alcance Atari multicore y sus avisos/estado.
- **Archivos / Recursos Afectados:**
  - `AGENTS.md`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, actualizar únicamente AGENTS.md con el alcance autorizado: un RetroU Atari 2600/5200/7800, fuentes/licencias y hardware pendiente; mantener intacto v0.3.0 publicado."
- **Verificación de Éxito:**
  - [x] Archivo revisado y diff sin errores de espacios; no declara hardware nuevo aprobado.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 28: Registrar PENDIENTES.md

- **ID:** TASK-428
- **Herramientas MCP / Skills:** `[file_system]`
- **Objetivo:** Actualizar únicamente PENDIENTES.md con el alcance Atari multicore y sus avisos/estado.
- **Archivos / Recursos Afectados:**
  - `PENDIENTES.md`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, actualizar únicamente PENDIENTES.md con el alcance autorizado: un RetroU Atari 2600/5200/7800, fuentes/licencias y hardware pendiente; mantener intacto v0.3.0 publicado."
- **Verificación de Éxito:**
  - [x] Archivo revisado y diff sin errores de espacios; no declara hardware nuevo aprobado.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 29: Registrar docs/release.md

- **ID:** TASK-429
- **Herramientas MCP / Skills:** `[file_system]`
- **Objetivo:** Actualizar únicamente docs/release.md con el alcance Atari multicore y sus avisos/estado.
- **Archivos / Recursos Afectados:**
  - `docs/release.md`
- **Instrucción para el Worker Local:**
  > "En C:/proyectos/RetroU, actualizar únicamente docs/release.md con el alcance autorizado: un RetroU Atari 2600/5200/7800, fuentes/licencias y hardware pendiente; mantener intacto v0.3.0 publicado."
- **Verificación de Éxito:**
  - [x] Archivo revisado y diff sin errores de espacios; no declara hardware nuevo aprobado.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

Verificación local: cores y alias atari compilados; APIs prefijadas distintas, sin símbolos globales compartidos entre los tres archivos aislados; stage_apps siete pares WUHB/RPX y diez suites host con exit 0. Splash Atari inspeccionado. Catálogos oficiales 5200/7800 respondieron. TASK-417 verificado por CRC/SHA, fuentes, avisos y nueve ROM libres C-BIOS; AT-MC-1..8 esperan Wii U WUHB/Aroma.

Revisión final: protegida la ruta SRAM por ROM al abrir Ajustes durante una partida; el selector no altera rutas mientras hay juego activo. Recompilación Atari con exit 0, suite física AT-MC-5 ampliada. La entrega final se vuelve a empaquetar desde este commit limpio y se contrasta con staging; no implica validación Wii U. [TASK_COMPLETE]

Confirmación del usuario 2026-12-03: todas las pruebas Atari y N64 OK, con nueva incidencia de vídeo N64-20 identificada aparte. Se autoriza liberar v0.4.0 primero, con los binarios validados, y corregir vídeo N64 después. AT-MC-1..8 quedan aprobados en WUHB/Aroma; REL-4 sigue descartado.
