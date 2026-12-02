# PLAN DE TRABAJO ANATÓMICO

> **Estado Global:** IMPLEMENTACIÓN LOCAL COMPLETADA; VALIDACIÓN DEL USUARIO PENDIENTE
> **Orquestador:** Codex
> **Fecha:** 2026-12-01
> **Fase:** implementación aprobada; compilación y pruebas locales realizadas. TASK-137 espera resultados de Wii U.
> **Ronda:** MSX, Neo Geo/Pocket, CPS, ajustes por ROM en todos los RetroU y rumble N64.
> **Autorización:** el usuario ordenó ejecutar este plan hasta entregar la suite de pruebas el 2026-12-01. No se autorizan publicación, mensajes a terceros, Cemu ni cambios en perfiles personales.

## Alcance vigente

- Seis apps independientes: NES, SNES, GBA y N64 existentes; nuevas **RetroU MSX** y **RetroU FBNeo**. WUHB para Aroma y RPX para Tiramisu.
- MSX: **blueMSX**; MSX/MSX2/MSX2+/turboR, cartuchos, discos, cintas, M3U, teclado y presets por ROM. No existe obligación de escribir configuraciones por juego a mano.
- **RetroU FBNeo** reúne Neo Geo AES/MVS, CD/CDZ, Pocket/Color y CPS-1/2/3 en una sola app con FBNeo como único motor. Se cancela la propuesta Geolith + RACE; no se incorporan esos motores ni MAME a esta ronda. El soporte se declara por revisión y prueba, no por el nombre general del motor.
- No se añade un selector de motores donde solo hay uno. CORE-2 para futuros motores alternativos NES/SNES/GBA queda fuera de esta ronda.
- FBNeo se enlaza estáticamente una sola vez dentro de RetroU FBNeo; no es un RPX de RetroArch. Un solo motor se inicializa por aplicación. Mantener la UI y los datos propios de RetroU.
- ROMs: `sd:/retrou/roms/msx/`; `sd:/retrou/roms/neogeo/` (AES/MVS/CD/CDZ); `sd:/retrou/roms/pocket/` (Pocket/Color); CPS `sd:/retrou/roms/cps/`. RetroU FBNeo reúne neogeo, pocket y cps en una biblioteca. La placa CPS-1/2/3 se identifica mediante driver/DAT; no se obliga al usuario a separarla en carpetas. Subcarpetas por juego CD y filtro por sistema.
- Mantener nombres ZIP/7z exigidos por FBNeo; sus títulos visibles y assets se resuelven por DAT/metadatos. Pocket también exige romset/archivo admitido por FBNeo. No convertir, renombrar ni mover ROMs del usuario. `.neo` no es un formato comprometido con el motor elegido.
- Configuraciones: `sd:/retrou/config/<app>/rom-options/`; se resuelve base general -> preset -> excepción de ROM. Persistir solo diferencias y restaurar la base al cerrar. Conservar mapas `rom-maps/`, favoritos y guardados existentes.
- BIOS/datos: `sd:/retrou/config/msx/system/{Machines,Databases}/`; `sd:/retrou/config/fbneo/system/fbneo/`. El core recibe SYSTEM_DIRECTORY del padre apropiado. Validar requisitos exactos de cada modo y explicar faltantes; no distribuir firmware ni ROMs.
- Desde **Plus en biblioteca**, los ajustes generales conservan su estructura y añaden una única sección **Este juego** para la ROM seleccionada. Mostrar siempre el título y alcance. Personalizar, biblioteca, salida TV/GamePad y frecuencia/búfer de audio siguen siendo generales.
- Desde **HOME durante partida**, configuración permite **solo los ajustes de la ROM ejecutándose**, sin navegación hacia ajustes generales. Mantener pausa e impedir que los botones de UI lleguen al core. HOME en biblioteca/ajustes conserva el menú del sistema.
- Guardado automático de ajustes y restablecimiento sin borrar partidas. Cambios que requieran reinicio se anuncian y ofrecen una acción explícita; no reiniciar a escondidas.
- Puertos y acciones según sistema/juego: GBA y Pocket uno; NES/SNES/MSX dos; N64 cuatro; Neo Geo/CPS hasta lo que anuncie cada contenido con máximo cuatro. Neo Geo A/B/C/D, CPS hasta seis acciones, Start y moneda.
- Rumble N64: preferencia por jugador con herencia por ROM, dispositivos compatibles y Rumble Pak real; no dañar Mem Pak. Detener vibración en pausa, salida, desconexión y cambios de asignación.
- Reutilizar Libretro Named_Boxarts/Named_Snaps y metadatos de cada plataforma. No asumir una portada disponible para todos los juegos ni un catálogo específico inexistente para turboR.
- Las nuevas apps se preparan primero como builds locales. No sustituir/publicar v0.1.0 ni afirmar compatibilidad universal o rendimiento sin Wii U. El usuario realiza pruebas en hardware; el agente no opera Cemu.

## Navegación e icono FBNeo implementados para prueba

- Categorías visibles: Todos, Neo Geo, Pocket y CPS; badges de Neo Geo CD, Pocket/Color y CPS-1/2/3 según los metadatos del juego. Son filtros de una app, no motores separados.
- Propuesta de atajos: ZL/ZR cambia categoría en las tres vistas; en Cards L/R también cambia categoría. En Lista/Carrusel L/R conserva letras/favoritos. La barra también debe ser accesible con D-pad y touch para mandos sin gatillos adicionales. Revisar la separación actual de L/ZL y R/ZR en wpadNavBits antes de implementar; no alterar los otros RetroU sin necesidad.
- Cambiar categoría vuelve al primer juego y reinicia el filtro de letra a All, conservando la vista. Persistir la categoría elegida. Esta interacción es una propuesta para el usuario, no una aprobación implícita de atajos nuevos.
- Icono propuesto: arcade stick legible con referencia secundaria a una portátil Pocket; revisión visual previa. Se generaron e inspeccionaron los iconos con el generador nativo existente; sin collage de logos ajenos.

## Decisión de licencia y patrocinio aún pendiente

El usuario eligió FBNeo y autorizó retirar el botón Sponsor **del proyecto**, conservando el del perfil personal. También propuso añadir una frase invitando a donar en su perfil. La licencia de FBNeo prohíbe solicitar donaciones para apoyar trabajo en cualquier proyecto que use su fuente; no publica una excepción para redirigirlas a otro perfil. Esa frase **no se declara conforme** en este plan. Debe resolverse su omisión en RetroU o una autorización escrita suficiente antes de cerrar LIC-1 y preparar publicación con esa documentación. No se modifican perfiles personales ni se contacta a autores sin instrucción expresa.

## Evidencia y dependencias

- blueMSX: `75de53a3c851e1e951f09add6b59314cdf06b46b`; biblioteca Wii U compilada e integrada al frontend; pendiente de validación hardware.
- FBNeo: `20acf9f515c7e3f6efa48c10b5dd5b180db709af`; fuente Libretro revisada. Expone subsistemas `ngp` y `neocd`; la carga explícita evita exigir al usuario carpetas con esos nombres. FBNeo completo está compilado e integrado en esta ronda; catálogo generado de 1.854 drivers de las familias seleccionadas.
- Geolith y RACE se compilaron solo en diagnóstico; el usuario los retiró del alcance. No son dependencias del producto.
- Fuentes: [FBNeo Libretro](https://github.com/libretro/FBNeo), [opciones/subsistemas](https://docs.libretro.com/library/fbneo/), [blueMSX](https://github.com/libretro/blueMSX-libretro), [licencia FBNeo](https://github.com/finalburnneo/FBNeo/blob/master/src/license.txt).
- Toolchain existente: devkitPro/WUT, MSYS2 bash, CMake, SDL2/GX2, Python/Pillow ya usado para assets y empaquetado. Sin necesidad de conectores MCP nuevos.
- Guardar diagnósticos y compilados bajo `native/build/`, `.cores/` y `dist/`, ignorados por Git. Preservar los archivos untracked del usuario en assets y tools/cafeglsl.
- Tareas de esta ronda: **TASK-100 a TASK-137**. Una tarea modifica un único archivo fuente/documento; los builds pueden producir artefactos ignorados. Las tareas de solo declaraciones pueden verificarse sintácticamente; la compilación integrada se exige al conectar implementaciones y en TASK-126. No hacer commits automáticos ni ejecutar agentes/bucles solo porque exista este plan.
- Mantener un punto de control entre contratos, runtime, UI, builds y pruebas del usuario. Si un core no proporciona una capacidad (p. ej. estado, medio o formato), mostrar la limitación y resolver el alcance; no fingir éxito ni ocultar fallos.
- El plan N64 antiguo se conserva íntegro al final como historial. **No ejecutar sus tareas ni tomar su estado antiguo como canónico**; las verificaciones actuales están en PENDIENTES.md.

---

## Cierre local de implementación

TASK-100..136 se marcaron por entrega de código/documentos y verificación local, **no como pruebas de hardware**. Los criterios de interacción Wii U permanecen en la suite y PENDIENTES, sin OK inventados. TASK-102 documenta la restricción y TASK-132 omite la solicitud de apoyo pendiente: LIC-1 no se da por resuelto. TASK-137 queda abierto para registrar la ronda del usuario. Los binarios se entregan solo como paquete local de prueba; publicación fuera de esta ejecución.

- Runtime y UI: seis apps, herencia/deltas y opciones Libretro, teclado/medios MSX, categorías/controles FBNeo y rumble N64.
- Pruebas locales: persistencia/opciones/teclado y catálogo/medios/favoritos, con fixtures sin juegos; compilación WUT de seis WUHB y seis RPX.
- Entrega: `dist/releases/v0.2.0-test.1`, fuentes correspondientes, licencias y SHA-256. Suite: `docs/hardware-validation.md`; uso: `docs/expansion-usage.md`.
- Se añadieron módulos de pruebas/generador de catálogo y avisos completos necesarios como archivos acompañantes de las tareas; se conservan los assets untracked preexistentes del usuario. No hubo commit/push, Cemu, modificación de perfiles ni hibernación.

## Tareas

### [x] Tarea 1: Registrar la ronda en pendientes

- **ID:** TASK-100
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Registrar las nuevas verificaciones sin alterar resultados históricos.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/PENDIENTES.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/PENDIENTES.md`. Conservar todas las filas existentes. Añadir CFG-ROM-1..5 (herencia, biblioteca, menú rápido aislado, reinicio explícito y persistencia), MSX-1..6 (máquinas, medios, teclado, guardados, assets y ciclo de vida), NEO-1..6 (AES/MVS, CD, Pocket/Color, mandos, assets y ciclo de vida), CPS-1..5 (placas, mandos, assets, estados y ciclo de vida), N64-15 (rumble), LIC-1 y REL-4. Dejarlas pendientes; no marcar hardware por compilación. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Los IDs son únicos y ninguna prueba histórica cambia de estado.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 2: Fijar el contrato de esta ampliación

- **ID:** TASK-101
- **Depende de:** TASK-100
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Documentar los contratos de contenido, ajustes y capacidades para las seis aplicaciones.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/expansion-20261201-contract.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/docs/expansion-20261201-contract.md`. Crear el contrato para NES/SNES/GBA/N64 y las nuevas MSX/FBNeo. MSX usa blueMSX; FBNeo agrupa las familias SNK y CPS, con un motor activo por aplicación. Excluir Geolith, RACE y MAME de esta ronda. Fijar las rutas, flujo UI, herencia, guardados, API entre RplCore y GX2, número de puertos por contenido y criterios de rechazo descritos en el alcance de PLAN.md. Especificar firmas y tipos antes de las tareas de código, leyendo solo native/src/rpl_core.hpp, native/src/gx2/retrou_data.hpp y native/src/gx2/gx2_core_test_main.cpp. Las nuevas interfaces deben servir al motor N64 separado sin reintroducir su antigua UI. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Contrato autocontenido con interfaces, rutas, formatos y frontera entre datos de aplicación y de ROM.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 3: Resolver y documentar las licencias nuevas

- **ID:** TASK-102
- **Depende de:** TASK-101
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Registrar las condiciones de blueMSX y FBNeo y la decisión sobre solicitudes de donaciones.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/expansion-licenses.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/docs/expansion-licenses.md`. Auditar las revisiones fijadas en PLAN.md y sus componentes transitivos. Registrar procedencia, titulares, texto de licencia y obligaciones de fuentes y avisos. Señalar que la frase solicitada por el usuario para redirigir donaciones a su perfil no es una excepción publicada de FBNeo. No declararla conforme ni modificar perfiles. Dejar pendiente la decisión entre omitir solicitudes en RetroU u obtener autorización escrita suficiente. No efectuar contactos ni publicaciones. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] La restricción exacta de FBNeo y los componentes revisados son trazables; LIC-1 no se cierra por suposición.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 4: Compilar blueMSX y FBNeo de forma reproducible

- **ID:** TASK-103
- **Depende de:** TASK-101
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Extender el script de bibliotecas estáticas conservando los builds actuales.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/cores/build-static-cores.sh`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/cores/build-static-cores.sh`. Fijar blueMSX 75de53a3c851e1e951f09add6b59314cdf06b46b y FBNeo 20acf9f515c7e3f6efa48c10b5dd5b180db709af. Añadir selección de targets para no recompilar todos en cada iteración. Clonar en .cores, validar revisiones y árbol antes de cualquier checkout, compilar platform=wiiu con devkitPPC y guardar comandos, errores y hashes en native/build/logs. Comenzar con el target FBNeo completo o un subconjunto upstream comprobado que incluya BUILD_NEOGEO, BUILD_PST90S y CPS1/2/3; no asumir que SUBSET=neogeo incluye Pocket. Verificar soporte de CD y las opciones reales de CHD antes de anunciar CHD. No descargar RPX de RetroArch ni añadir Geolith/RACE. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Bibliotecas PowerPC .a generadas; los símbolos y drivers exigidos están presentes; cualquier fallo queda registrado.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 5: Declarar opciones del motor

- **ID:** TASK-104
- **Depende de:** TASK-101
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Definir un almacén tipado de opciones Libretro y sus valores efectivos.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/core_options.hpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/core_options.hpp`. Crear la interfaz definida en el contrato para registrar opciones v0/v1/v2, categorías, valores permitidos, valores generales y excepciones por juego. Separar ajustes que necesitan reinicio y exponer un indicador de actualización. Usar solo C++ estándar y native/cores/libretro.h. No incluir lógica de UI ni abrir archivos de configuración. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] El header compila en una unidad mínima y distingue valores generales, efectivos y excepciones.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 6: Implementar opciones del motor

- **ID:** TASK-105
- **Depende de:** TASK-104
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Resolver las opciones anunciadas por los cores con validación de valores.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/core_options.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/core_options.cpp`. Implementar core_options.hpp. Copiar la información que deba sobrevivir a callbacks; validar valores y claves, admitir las tres versiones de la API, emitir defaults válidos y resolver excepción ROM sobre base general. Preservar la vida útil de las cadenas devueltas a GET_VARIABLE y entregar GET_VARIABLE_UPDATE una vez por cambio. No inventar opciones de motores ni guardar defaults como excepciones. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Casos de defaults, valor inválido, cambio notificado una sola vez y vida útil de cadenas comprobados.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 7: Declarar ajustes por ROM

- **ID:** TASK-106
- **Depende de:** TASK-101
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Definir identidad y herencia de los ajustes específicos de cada contenido.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/rom_settings.hpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/rom_settings.hpp`. Crear la interfaz del contrato: identidad estable basada en familia, plataforma, motor y ruta canónica, excepciones de controles/imagen/opciones del core y preferencias rumble N64 por puerto. Mantener tema, vistas de biblioteca, salida TV/GamePad y frecuencia/búfer de audio fuera del esquema por ROM. Incluir carga, guardado, resolución y restablecimiento sin referencias a SDL/GX2. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Header compilable; la identidad distingue juegos y plataformas con títulos iguales.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 8: Implementar persistencia y herencia

- **ID:** TASK-107
- **Depende de:** TASK-106, TASK-105
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Guardar únicamente las diferencias de cada ROM y restaurar la base al cerrar.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/rom_settings.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/rom_settings.cpp`. Implementar rom_settings.hpp con archivos versionados bajo sd:/retrou/config/<app>/rom-options/. Usar escritura temporal y rename; registrar errores y valores inválidos sin cerrar la app. Resolver generales -> preset del juego -> excepciones; restablecer elimina solo excepciones. Leer los mapas existentes de rom-maps mediante el mecanismo actual sin borrarlos ni migrar silenciosamente sus claves. No tocar SRAM, savestates ni favoritos. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Dos ROMs no comparten excepciones; cambiar la base se propaga a campos heredados; un archivo inválido usa defaults seguros.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 9: Declarar capacidades y carga de contenido

- **ID:** TASK-108
- **Depende de:** TASK-104, TASK-106
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Ampliar el adaptador estático para opciones, subsistemas, medios y hasta cuatro puertos.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/rpl_core.hpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/rpl_core.hpp`. Declarar la API acordada en el contrato para capacidades, opciones, sistema/BIOS por app, callbacks de discos, teclado, retro_load_game_special y metadatos de entrada. Generalizar almacenamiento de puertos a cuatro respetando un puerto GBA/Pocket, dos NES/SNES/MSX y los que anuncie el contenido FBNeo hasta cuatro. Conservar las funciones existentes usadas por N64FrontendCore. No habilitar el loader RPL experimental. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Las declaraciones conservan compatibilidad de los cuatro frontends y expresan subsistemas y capacidades sin un selector de motores innecesario.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 10: Implementar carga y callbacks Libretro

- **ID:** TASK-109
- **Depende de:** TASK-108, TASK-105, TASK-107, TASK-103
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Conectar los nuevos motores conservando el ciclo de vida estable de las apps existentes.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/rpl_core.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/rpl_core.cpp`. Implementar las interfaces de rpl_core.hpp: GET_VARIABLE/UPDATE y registro de opciones v0/v1/v2; GET_SYSTEM_DIRECTORY y GET_SAVE_DIRECTORY; log y mensajes de error; información de subsistemas, mandos y geometría; disk control; entrada de teclado y cuatro puertos. Respetar need_fullpath y block_extract. Cargar CD y Pocket con subsistema explícito cuando corresponda, conservando las carpetas del usuario; no depender de que se llamen ngp/neocd. Controlar AV/FPS y remuestreo del core sin forzar 60 Hz. Restaurar estado de aplicación y liberar medios al fallar, cerrar o reabrir. Mantener input bloqueado en menú/teclado y evitar filtraciones al reanudar. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Pruebas de callbacks/carga fallida y builds sin referencias sin resolver; logs muestran plataforma y subsistema elegidos.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 11: Declarar metadatos de biblioteca

- **ID:** TASK-110
- **Depende de:** TASK-101
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Separar ruta real, identidad, título visible y plataforma de cada juego.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/retrou_data.hpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/gx2/retrou_data.hpp`. Extender RomEntry con los datos mínimos acordados: plataforma concreta, identificador de driver/contenido, título visible y referencias de medios. Conservar compatibilidad de path/title/favorite para las cuatro apps actuales. Definir la selección de catálogo y subsistema sin inferir todo por extensión ni renombrar archivos. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Header compilable y contratos de escaneo claros para CD, Pocket y arcade.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 12: Escanear las carpetas nuevas

- **ID:** TASK-111
- **Depende de:** TASK-110, TASK-103
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Construir las bibliotecas MSX y FBNeo sin listar BIOS ni pistas auxiliares.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/retrou_data.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/gx2/retrou_data.cpp`. MSX lee retrou/roms/msx; FBNeo fusiona retrou/roms/neogeo, retrou/roms/pocket y retrou/roms/cps. Identificar CPS-1/2/3 por driver/DAT sin exigir carpetas adicionales. Aceptar subcarpetas por juego, validar listas M3U y referencias CUE y ocultar sus pistas/medios subordinados. Identificar FBNeo por DAT/driver exacto, incluidos ZIP/7z Pocket; no aceptar indiscriminadamente .ngp/.ngc ni convertir ROMs. Mantener nombres ZIP requeridos. Excluir firmware y distinguir una ROM desconocida de un error de SD. Conservar favoritos y escaneo de las cuatro apps actuales. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Con un fixture local sin ROMs comerciales se obtiene una entrada por juego, sin BIOS/pistas duplicadas ni pérdida de favoritos.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 13: Resolver assets por plataforma

- **ID:** TASK-112
- **Depende de:** TASK-110, TASK-111
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Reutilizar los catálogos Libretro para las nuevas familias.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/retrou_assets.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/retrou_assets.cpp`. Añadir Microsoft - MSX/MSX2, SNK - Neo Geo/Neo Geo CD/Neo Geo Pocket/Neo Geo Pocket Color y los catálogos arcade FBNeo/MAME apropiados. Elegir el catálogo por plataforma, no solo por nombre de app. Resolver nombres cortos FBNeo a nombres de catálogo sin renombrar ROMs. Mantener Named_Boxarts como portada y Named_Snaps como fondo, validación PNG, cola, cancelación y conservación del archivo ante fallo. MSX2+/turboR no reciben un catálogo inventado: documentar fallback a títulos identificados disponibles. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Una muestra de cada catálogo resuelve URL y título; un fallo HTTP no reemplaza una imagen válida.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 14: Declarar teclado MSX

- **ID:** TASK-113
- **Depende de:** TASK-101
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Definir el teclado virtual y perfiles de teclas manejables con mando.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/msx_keyboard.hpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/msx_keyboard.hpp`. Crear el contrato de teclado MSX para navegación con D-pad/stick, A/B, modificadores, tecla sostenida y liberación; permitir mapeo por ROM a códigos RETROK. Separar pulsaciones de UI y teclado emulado. Exponer un estado dibujable por GX2 sin abrir una ventana ni requerir teclado físico. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Header independiente compilable y protocolo explícito para soltar teclas al cerrar.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 15: Implementar teclado MSX

- **ID:** TASK-114
- **Depende de:** TASK-113
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Implementar las pulsaciones y presets de teclado sin teclas pegadas.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/msx_keyboard.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/msx_keyboard.cpp`. Implementar navegación, modificadores y perfiles joystick más Espacio/Enter/F1..F5 según el contrato. Respetar asignaciones por ROM. Liberar todas las teclas al ocultar teclado, pausar, cambiar ROM o perder primer plano. Reutilizar el teclado propio de blueMSX si cubre la necesidad para evitar mostrar dos a la vez; documentar esa decisión en el contrato antes de cambiar la interfaz. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Secuencias de pulsar, mantener y liberar producen estados correctos; cerrar durante una tecla sostenida deja el estado vacío.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 16: Añadir Este juego y su acceso contextual

- **ID:** TASK-115
- **Depende de:** TASK-107, TASK-109, TASK-110
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Integrar la sección por ROM en las seis aplicaciones sin cambiar los botones de biblioteca.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`. Desde Plus en biblioteca conservar las secciones generales y añadir una sola entrada Este juego, mostrando la ROM seleccionada y opciones compatibles a la derecha. Desde HOME durante una partida abrir configuración únicamente del juego en ejecución: no permitir navegar a ajustes generales desde esa entrada. Guardar automáticamente excepciones, ofrecer restablecer y reiniciar explícitamente cuando sea necesario. Al salir restaurar generales. Mantener A jugar, B atrás, X favorito, Y vista, Plus ajustes y Minus buscar/filtros. Reutilizar el editor de mapas por ROM y no mostrar opciones no soportadas. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] En biblioteca y partida se conserva el contexto correcto; no se modifican ajustes generales desde el editor del juego.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 17: Añadir presets y gestión de medios MSX

- **ID:** TASK-116
- **Depende de:** TASK-115, TASK-114
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Presentar las funciones MSX dentro de Este juego y del menú rápido.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`. Implementar presets Automático/MSX/MSX2/MSX2+/turboR y edición avanzada de mapper/opciones realmente disponibles. Diferenciar heredado y personalizado basado en preset. Integrar Controles y teclado, discos M3U, expulsar/cambiar/insertar y errores de firmware. Mostrar qué cambios requieren reiniciar. Los scripts de arranque no deben ejecutarse a ciegas ni prometer arranque universal de cintas; usar mecanismos soportados por blueMSX y acción explícita cuando haga falta. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Se puede configurar una ROM antes de abrirla, usar teclado y cambiar disco sin enviar botones al core mientras se navega.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 18: Adaptar mandos y biblioteca de las familias nuevas

- **ID:** TASK-117
- **Depende de:** TASK-116, TASK-111
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Mostrar controles y filtros correctos para MSX, Neo Geo y CPS.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`. Usar la plataforma del contenido para filtros, catálogos y acciones. MSX admite dos puertos; Pocket uno; Neo Geo y CPS usan los puertos anunciados hasta cuatro, sin limitar todos a dos ni inventar mandos en juegos de un jugador. Ofrecer layouts Neo Geo A/B/C/D y CPS hasta seis acciones, Start y moneda. Conservar navegación y orden ya verificados, y mostrar títulos completos manteniendo los nombres de archivo. No reutilizar la imagen de GBA para sistemas nuevos si sus marcadores no corresponden: usar una representación de acciones clara. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Orden y reconexión conservan puertos; los juegos de uno, dos y hasta cuatro jugadores muestran capacidades coherentes.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 19: Declarar preferencias de vibración N64

- **ID:** TASK-118
- **Depende de:** TASK-101
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Exponer habilitación de rumble por puerto sin cambiar el input existente.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/n64/n64_input.hpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/n64/n64_input.hpp`. Añadir la API de preferencia por puerto y estado efectivo compatible con acceso entre UI e hilo del motor. Mantener asignaciones de cuatro mandos y los flags de vibración del juego separados de la preferencia del usuario. Evitar cambiar contratos de polling o HOME ya verificados. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Header compilable; cuatro puertos independientes y separación entre preferencia y orden del juego.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 20: Completar la salida de rumble N64

- **ID:** TASK-119
- **Depende de:** TASK-118
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Aplicar la vibración únicamente al dispositivo asignado y habilitado.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/n64/n64_input.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/n64/n64_input.cpp`. Completar y auditar el puente ya existente hacia VPADControlMotor/VPADStopMotor/WPADControlMotor. Respetar capacidades reales de los mandos; detener el motor anterior antes de reasignar, desconectar, deshabilitar o pausar. Evitar reenviar órdenes incompatibles o patrones que queden activos después de cerrar. No tocar mapas ni la lógica de entrega de botones. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Se pueden activar/desactivar por separado los puertos; todas las rutas de parada dejan los motores apagados.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 21: Declarar el paso de preferencias a la sesión N64

- **ID:** TASK-120
- **Depende de:** TASK-118
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Exponer la configuración por puerto de la sesión con sincronización explícita.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/n64/n64_session.hpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/n64/n64_session.hpp`. Declarar el paso de preferencias de vibración y accesorio N64 si es necesario según la API real del motor. Mantener el callback on_rumble existente. No añadir callbacks WHB ni cambiar la propiedad de GX2 o el protocolo VI. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Contrato compilable sin nuevos callbacks del sistema y sin datos compartidos sin sincronización.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 22: Aplicar rumble en la sesión N64

- **ID:** TASK-121
- **Depende de:** TASK-120, TASK-119
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Conectar preferencias y paradas al ciclo de vida de la ROM.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/n64/n64_session.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/n64/n64_session.cpp`. Aplicar las preferencias a input_ en puntos seguros del hilo del motor. Mantener stopRumble al pausar y al terminar e incluir errores, cambio de primer plano y cancelación de arranque. No reintroducir los fallos ya corregidos de segunda ROM ni registrar otra vez callbacks WHB. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] El recorrido de todas las salidas de la sesión incluye parada de vibración sin alterar los contadores RSP/vídeo.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 23: Auditar y exponer el accesorio N64

- **ID:** TASK-122
- **Depende de:** TASK-101, TASK-121
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Asegurar que el motor emulado puede emitir eventos de Rumble Pak.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/n64/n64_engine.c`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/n64/n64_engine.c`. Revisar la integración existente con .cores/our64/player y la función our64_rumble. Conectar el accesorio Rumble Pak mediante la API real disponible cuando se habilite por puerto; mantener Mem Pak y sus datos cuando corresponda. Si requiere cambios adicionales en fuente externa o en el patch reproducible, documentar archivo y contrato y solicitar el alcance específico antes de editarlo. No reconstruir la UI Our64 ni fingir que vibración física funciona solo por existir el callback. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Se demuestra un recorrido desde la orden del juego al callback y se identifica cualquier cambio externo necesario, sin dañar Mem Pak.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 24: Pasar rumble desde el adaptador N64

- **ID:** TASK-123
- **Depende de:** TASK-121, TASK-122
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Conectar las preferencias generales/por ROM con la sesión N64.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/n64/n64_frontend_core.hpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/n64/n64_frontend_core.hpp`. Exponer los métodos definidos en el contrato y aplicarlos antes de startGame y al cambiar una opción durante la pausa. Mantener el mismo N64FrontendCore para el frontend compartido. Conservar la restauración del contexto al cerrar la ROM y los mapas ya existentes. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] El adaptador transmite las cuatro preferencias y mantiene las firmas usadas por la biblioteca.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 25: Presentar vibración N64 por jugador

- **ID:** TASK-124
- **Depende de:** TASK-123, TASK-117
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Añadir el control de vibración en el jugador seleccionado y en los ajustes de la ROM.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`. Añadir Vibración Sí/No para el puerto seleccionado de N64. La preferencia general se hereda en cada ROM y la excepción se guarda mediante rom_settings. Mantener visible el mando seleccionado y desactivar la acción en dispositivos sin motor. No añadir rumble artificial a NES/SNES/GBA/MSX/CPS. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] La opción distingue jugador y alcance; cambiarla en una ROM no modifica otra ni deja un motor activo.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 26: Generar presentación para las apps nuevas

- **ID:** TASK-125
- **Depende de:** TASK-101
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Producir iconos y splash identificables sin modificar los de las apps existentes.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/tools/generate_console_assets.py`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/tools/generate_console_assets.py`. Añadir generación selectiva de MSX y FBNeo, reutilizando la identidad propia de RetroU y las fuentes ya incluidas. Generar en native/build/generated-assets, sin depender de carpetas untracked del usuario ni descargar logos. Permitir las dimensiones requeridas por WUHB y generar un manifiesto con hashes. No sobrescribir assets NES/SNES/GBA/N64. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Los dos juegos de icono/splash tienen dimensiones correctas, procedencia propia y salida determinista.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 27: Integrar los targets y staging nuevos

- **ID:** TASK-126
- **Depende de:** TASK-103, TASK-109, TASK-112, TASK-114, TASK-117, TASK-124, TASK-125
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Compilar las seis aplicaciones y distribuir cada nueva familia como WUHB/RPX.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/CMakeLists.txt`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/CMakeLists.txt`. Añadir retrou_msx_gx2 con blueMSX y retrou_fbneo_gx2 con FBNeo, una biblioteca para Neo Geo/Pocket/CPS. Enlazar solo un motor en cada app; no introducir carga RPL, selector de Geolith/RACE ni símbolos de motores descartados. Incorporar los módulos nuevos y assets generados. Añadir staging RetroMSXU y RetroFBNeoU a dist/wiiu/apps junto a las cuatro apps existentes. Generar RPX y WUHB. Preservar el build N64 separado y no compilar su versión antigua. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Build Release de las seis WUHB/RPX; staging coincide por SHA-256 con las salidas y no incluye el frontend antiguo Our64.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 28: Verificar herencia y aislamiento de ROMs

- **ID:** TASK-127
- **Depende de:** TASK-107, TASK-105
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Cubrir los riesgos de persistencia compartida con una prueba de escritorio.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/tests/rom_settings_test.cpp`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/tests/rom_settings_test.cpp`. Crear pruebas C++ sin dependencias nuevas usando temporales bajo native/build. Comprobar dos ROMs con título igual y plataformas distintas, herencia después de cambiar generales, excepción mínima, preset modificado, archivo corrupto, restablecer sin borrar saves y escritura fallida. Incluir la comprobación de que salida TV/GamePad y búfer de audio no se serializan por ROM. No crear pruebas que solo copien la implementación. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] El ejecutable de prueba termina con cero y los escenarios adversos conservan los datos previos.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 29: Documentar la matriz de hardware

- **ID:** TASK-128
- **Depende de:** TASK-100, TASK-126, TASK-127
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Preparar pruebas reproducibles y ordenadas para el usuario.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/hardware-validation.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/docs/hardware-validation.md`. Añadir los IDs nuevos de PENDIENTES sin sustituir resultados históricos. Incluir biblioteca/general frente a menú rápido/ROM, reinicio, restauración de defaults, ROM repetida y otra distinta, HOME antes/durante/después, cerrar aplicación, audio prolongado y TV/GamePad. Añadir máquinas/medios/teclado MSX; AES/MVS/CD/Pocket; CPS1/2/3 con juegos de dos y tres/cuatro jugadores según soporte; estados y miniaturas; assets; firmware faltante; rumble por puerto y parada. Pedir al usuario pruebas en hardware con hashes exactos; el agente no ejecuta Cemu. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Cada ID tiene pasos, resultado esperado y logs; ninguna fila nueva se presenta como verificada.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 30: Actualizar créditos

- **ID:** TASK-129
- **Depende de:** TASK-102
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Reconocer los motores y sus autores sin atribuir a RetroU trabajo ajeno.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/CREDITS.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/CREDITS.md`. Añadir blueMSX, FBNeo, autores y procedencia de los componentes realmente enlazados en esta ronda según la auditoría. Mantener los créditos históricos y declaración de asistencia IA. No añadir motores descartados como dependencias ni solicitudes de donaciones. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Créditos contrastados con las revisiones y sin atribuciones falsas.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 31: Actualizar el inventario de licencias

- **ID:** TASK-130
- **Depende de:** TASK-102, TASK-129
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Distinguir aportaciones MIT de código externo y sus condiciones.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/LICENSES.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/LICENSES.md`. Documentar GPL de blueMSX y licencia específica de FBNeo junto con los componentes auditados y sus avisos. No presentar todo el binario como MIT ni como libre de condiciones comerciales. Especificar dónde quedan los textos completos y fuentes correspondientes en el paquete generado por tools/package_release.py. LIC-1 solo puede cerrarse cuando la decisión de solicitudes de apoyo esté resuelta. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Cada dependencia nueva tiene licencia y procedencia; se conserva la restricción de FBNeo sin reinterpretarla como excepción.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 32: Retirar el botón Sponsor del repositorio

- **ID:** TASK-131
- **Depende de:** TASK-102
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Eliminar la configuración de patrocinio del proyecto conservando el perfil personal.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/.github/FUNDING.yml`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/.github/FUNDING.yml`. Retirar el archivo de financiación del repositorio según lo autorizado por el usuario. No modificar la cuenta GitHub, perfiles, otros repositorios ni la configuración personal de Sponsors. Verificar si GitHub hereda una configuración de financiación de cuenta/organización; informar si la retirada local no elimina el botón remoto y no asumir éxito sin comprobarlo al publicar los cambios. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] El diff solo retira la financiación del repositorio; la cuenta personal permanece intacta y el estado remoto no se inventa.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 33: Actualizar la guía de uso y la referencia de apoyo

- **ID:** TASK-132
- **Depende de:** TASK-102, TASK-126, TASK-128, TASK-130, TASK-131
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Documentar las apps, rutas y configuración nuevas y resolver el texto de donaciones.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/README.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/README.md`. Documentar las seis apps, sus motores, ROM paths, BIOS, ZIP/romset Pocket y arcade, medios CD/MSX, Este juego, teclado, HOME y rumble. Retirar la solicitud existente de apoyar RetroU. La frase alternativa propuesta por el usuario que invita a donar en su perfil sigue pendiente de resolver: no incorporarla como supuesta excepción permitida. Antes de esa parte confirmar con el usuario la omisión de solicitudes ligadas a RetroU u obtener permiso escrito suficiente. Conservar enlaces de autoría normales si son pertinentes y no disfrazan solicitudes. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Guía coherente con el comportamiento probado; no anuncia cobertura universal ni autorización de donaciones no obtenida.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 34: Documentar compilación y datos técnicos

- **ID:** TASK-133
- **Depende de:** TASK-126, TASK-130
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Describir el build reproducible y las diferencias entre las apps.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/README.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/native/README.md`. Añadir comandos por target, revisiones, requisitos de BIOS y capacidades de blueMSX/FBNeo, opciones CHD realmente habilitadas, rutas de logs, funcionamiento de retro_load_game_special y pruebas pendientes. Explicar que los RPX son aplicaciones completas. Mantener la prohibición de Cemu por parte del agente y no documentar como validadas las apps nuevas antes del usuario. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Los comandos reproducen el build; las limitaciones coinciden con logs y matriz.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 35: Preparar paquetes y fuentes correspondientes

- **ID:** TASK-134
- **Depende de:** TASK-126, TASK-128, TASK-130, TASK-132, TASK-133
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Empaquetar seis apps sin heredar afirmaciones de pruebas de v0.1.0.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/tools/package_release.py`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/tools/package_release.py`. Añadir las dos apps nuevas y sus motores/revisiones, patches y textos completos de licencias/transitivos en binarios y fuentes. Excluir ROMs, BIOS, logs y datos de usuario; admitir bibliotecas y assets generados reproduciblemente. Sustituir la afirmación fija de hardware probado por un manifiesto explícito por app, formato, revisión y evidencia. Comprobar WUHB/RPX y SHA256SUMS. Generar solo un paquete local con versión nueva; no publicar ni sobrescribir v0.1.0. Una solicitud de apoyo incompatible no debe marcarse como resuelta en el manifiesto. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] ZIP local con seis pares WUHB/RPX, licencias y fuentes verificadas; el manifiesto distingue compilado de probado.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 36: Actualizar la hoja de ruta de motores

- **ID:** TASK-135
- **Depende de:** TASK-126, TASK-128
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Separar esta ronda del objetivo futuro de integrar más cores.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/libretro-wiiu-roadmap.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/docs/libretro-wiiu-roadmap.md`. Registrar blueMSX para MSX y una app FBNeo para Neo Geo/Pocket/CPS como alcance implementado solo después de compilar y mantener validación hardware pendiente. Geolith/RACE/MAME no forman parte de esta ronda. CORE-2 de motores alternativos NES/SNES/GBA sigue siendo futuro: no añadirlos silenciosamente a este plan ni darlo por completado con un solo motor. Mantener el inventario histórico como tal. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Hoja de ruta sin promesas de motores descartados o pruebas no efectuadas.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 37: Actualizar el contexto operativo

- **ID:** TASK-136
- **Depende de:** TASK-128, TASK-132, TASK-133, TASK-135
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Dejar a futuros agentes el alcance y estado reales de la ampliación.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/AGENTS.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/AGENTS.md`. Actualizar apps, motores, rutas, build, flujos Este juego y capacidades/limitaciones efectivas. Conservar el historial de validación y dejar nuevas pruebas pendientes. Retirar la instrucción desactualizada que configura FUNDING para el proyecto y mantener que el perfil personal no se modifica. No afirmar que la frase de redirección de donaciones está permitida sin resolver LIC-1. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] El contexto coincide con código y documentación sin reabrir fallos históricos ni borrar su evidencia.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 38: Registrar resultados de la ronda del usuario

- **ID:** TASK-137
- **Depende de:** TASK-128, TASK-134, TASK-136
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Cerrar únicamente las pruebas que el usuario confirme en Wii U.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/PENDIENTES.md`
- **Instrucción para el Worker Local:**
  > "Leer el alcance y contrato de esta ronda; modificar únicamente `C:/proyectos/RetroU/PENDIENTES.md`. Tras entregar builds locales y recibir los resultados del usuario, marcar solo los IDs confirmados con fecha y hash de los artefactos. Distinguir Aroma/WUHB y Tiramisu/RPX y mantener errores o pruebas no ejecutadas pendientes. Registrar métricas/observaciones de rendimiento CPS3, CD y turboR sin extrapolar soporte a todo el catálogo. Al finalizar cada lote de cambios entregar la lista actual de pruebas pendientes. No ampliar el alcance ni ejecutar tareas siguientes. Imprimir `[TASK_COMPLETE]` solo al superar la verificación; en caso contrario informar el bloqueo sin marcar éxito."
- **Verificación de Éxito:**
  - [ ] Cada marca de hardware tiene evidencia explícita del usuario y el listado pendiente está actualizado.
  - [ ] `git diff --name-only` del cambio de la tarea contiene únicamente el archivo indicado; artefactos de diagnóstico quedan ignorados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

## Archivo histórico N64 (solo consulta)

<details>
<summary>Plan original de noviembre de 2026, conservado sin reactivar sus pendientes</summary>

# PLAN DE TRABAJO ANATÓMICO

> **Estado Global:** EN PROCESO (N64-2 permanece pendiente)
> **Orquestador:** Codex
> **Fecha:** 2026-11-13
> **Ejecución:** el usuario autorizó TASK-001–011, luego TASK-012–016 y finalmente TASK-017–021 el 2026-11-13. AUD-2 y AUD-3 de GBA quedan aplazados.
> **Avance:** TASK-001–020 produjeron una WUHB provisional basada en la aplicación Our64. El 2026-11-14 el usuario precisó el destino: el frontend completo debe ser el de RetroU y de Our64 solo se conserva el motor N64. Por ello estas tareas no cierran N64-2; la nueva frontera y secuencia de integración constan en `docs/n64-port-contract.md`. TASK-021 y la matriz de Wii U siguen pendientes.

## Registro de commits de esta ronda

| Tarea | Repositorio | Commit |
|---|---|---|
| Plan | RetroU | `beeda76` |
| TASK-001 | RetroU | `432a1e5` |
| TASK-002 | Our64 | `93d365d` |
| TASK-003 | Our64 | `9ae8d2c` |
| TASK-004 | Our64 | `fc0b3ed` |
| TASK-005 | Our64 | `826e701` |
| TASK-006 | Our64 | `e855885` |
| TASK-007 | Our64 | `d2c11a5` |
| TASK-008 | Our64 | `c4a3cf3` |
| TASK-009 | Our64 | `7122e99` |
| TASK-010 | Our64 | `a2072c5` |
| TASK-011 | Our64 | `26c26a3` |
| Render bajo demanda de TASK-010 | Our64 | `ad07ca5` |
| TASK-012 | Our64 | `cd50bfa` |
| TASK-013 | Our64 | `73ca4d3` |
| TASK-014 | Our64 | `f7acfc5` |
| TASK-015 | Our64 | `5992648` |
| TASK-016 | Our64 | `0773b5f` |
| Contraste de diálogos TASK-015 | Our64 | `7b72e99` |
| TASK-017 | Our64 | `869861d` |
| Compatibilidad WUT 1.9.2 usada por TASK-017 | Our64 | `29de243` |
| TASK-018 | RetroU | `d1cc7c2` |
| TASK-019 | RetroU | `9cf0e3b` |
| TASK-020 | RetroU | `ac8062d` |

Compilación final: `C:/proyectos/Our64/player/build-release/logs/build-20261113-212647.log`.
WUHB copiada: `dist/wiiu/apps/RetroN64U/RetroN64U.wuhb`, SHA-256
`9d5a7dabeb0b079f3e14192bf84437cfef5450ca4889e37bba43c37ea9b3190b`.
La WUHB anterior se conservó como `RetroN64U.previous.wuhb`, SHA-256
`5f822245644f1634f05ff982561383b8d0bc15068328219d45118ee072b42177`.
La prueba de capturas de escritorio no pudo arrancar en MSYS2 por falta de
`freetype2`, `libpng`, `libturbojpeg` y `zlib`; la compilación Wii U y la prueba
portátil `test_covers` sí pasaron. Cemu arrancó y mostró la biblioteca, pero el
perfil de entrada disponible no permitió abrir ajustes para inspección visual.
La nueva WUHB volvió a arrancar en Cemu y generó `sd:/retrou/n64/retrou_n64.log`.
TASK-016 amplió los cambios a la biblioteca y al menú de descarga porque el
flujo anterior solo enumeraba juegos sin portada y omitía fondos faltantes.

---

## Tareas

### [ ] Tarea 1: Fijar contrato y línea base del port

- **ID:** TASK-001
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Documentar la frontera entre el motor N64 funcional y la interfaz RetroU, junto con la procedencia y las rutas de datos.
- **Archivos / Recursos Afectados:**
  - `docs/n64-port-contract.md`
- **Instrucción para el Worker Local:**
  > "Crear únicamente `C:/proyectos/RetroU/docs/n64-port-contract.md`. Registrar el hash y estado de `C:/proyectos/Our64`, el hash de `C:/proyectos/RetroU`, el checksum de `dist/wiiu/apps/RetroN64U/RetroN64U.wuhb` y las licencias de Our64, Not64, GLideN64 y libgui. Definir que la WUHB N64 conserva Not64 + GLideN64 + audio AX, `video_call`/`ui_show`, hasta reemplazar solo la presentación y el flujo de menús. Precisar rutas destino: `sd:/retrou/roms/n64`, `sd:/retrou/n64/{config,saves,states,art,backdrops}` y `sd:/retrou/n64/retrou_n64.log`; preservar los datos de `sd:/wiiu/our64`. Describir una WUHB independiente `RetroU N64` y commits reversibles en el repositorio donde se edite cada archivo. No implementar el port. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] El documento contiene hashes, licencias, frontera técnica, rutas y estrategia de reversión sin cambios de código.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 2: Hacer trazable la compilación N64

- **ID:** TASK-002
- **Depende de:** TASK-001
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Guardar un log por compilación y comprobar el staging de la WUHB N64.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/tools/build-retrou-n64.sh`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/tools/build-retrou-n64.sh`: registrar comando, revisión Git, fecha, resultado, checksum de entrada y salida en un log con fecha dentro del build ignorado; conservar `make -C player RELEASE=1` y el destino `C:/proyectos/RetroU/dist/wiiu/apps/RetroN64U/RetroN64U.wuhb`. Fallar si la compilación o copia falla. No tocar NES, SNES ni GBA. Compilar la línea base y confirmar checksum de origen y destino idénticos. Crear un commit descriptivo en Our64. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Compilación base exitosa, log conservado y WUHB copiada con checksum idéntico.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 3: Mover la raíz de datos N64

- **ID:** TASK-003
- **Depende de:** TASK-002
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Establecer `sd:/retrou/n64` como raíz de escritura de Our64 y preservar los datos anteriores.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/bench/source/report.c`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/bench/source/report.c` para que `report_sd_root()` monte la SD y cree `sd:/retrou/n64` en lugar de `sd:/wiiu/our64`; mantener el guardado incremental del log. No borrar ni mover datos antiguos. Registrar fallo de montaje. Compilar y verificar que `report_sd_root()` alimenta las rutas existentes sin truncamientos. Crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] El arranque escribe bajo `sd:/retrou/n64` y deja intacto `sd:/wiiu/our64`.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 4: Abrir la biblioteca N64 desde RetroU

- **ID:** TASK-004
- **Depende de:** TASK-003
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Leer ROMs desde la ruta canónica de RetroU y conservar acceso a la colección anterior.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/library_wiiu.c`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/library_wiiu.c`: usar `sd:/retrou/roms/n64` por defecto; si no hay ROMs allí y existe `sd:/wiiu/our64/roms`, ofrecer esa carpeta como origen compatible sin copiar ROMs. Mantener lectura USB opcional, favoritos, orden y carga diferida de portadas; escribir datos nuevos solo en `sd:/retrou/n64`. Limitar tamaños de rutas y registrar carpeta elegida y número de ROMs. Compilar y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Catálogo abre ROMs de la ruta nueva y de la antigua, sin duplicarlas ni borrar archivos.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 5: Preservar partidas N64 existentes

- **ID:** TASK-005
- **Depende de:** TASK-003
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Leer guardados antiguos y escribir los nuevos bajo RetroU.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/saves_wiiu.c`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/saves_wiiu.c`: buscar primero `sd:/retrou/n64/saves/<id>.<ext>` y, solo si falta, leer `sd:/wiiu/our64/saves/<id>.<ext>`; al guardar, escribir de forma segura en la ruta nueva sin eliminar el original. Conservar formatos `.eep`, `.sra`, `.fla` y `.mpk`, límites de nombre y log de ruta usada. Compilar y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Una partida antigua se carga y se guarda después en RetroU sin modificar su archivo original.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 6: Preservar estados N64 existentes

- **ID:** TASK-006
- **Depende de:** TASK-003
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Leer autosaves y slots anteriores sin cambiar su formato.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/states_wiiu.c`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/states_wiiu.c`: preferir `sd:/retrou/n64/states/<id>`, usar `sd:/wiiu/our64/states/<id>` solo como lectura compatible si falta el nuevo, y escribir estados nuevos únicamente en RetroU. Mantener los cuatro slots, miniaturas, autosave y garantías de escritura actuales. Registrar carga y fallo con ruta. Compilar y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Un estado antiguo restaura el juego y un estado nuevo reaparece tras reiniciar.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 7: Ajustar el puente gráfico a las pantallas RetroU

- **ID:** TASK-007
- **Depende de:** TASK-004, TASK-005, TASK-006
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Conservar la sincronización GX2 de Our64 al mostrar y ocultar los menús nuevos.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/ui_wiiu.cpp`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/ui_wiiu.cpp`: adaptar carga de recursos y ciclo de pantalla de RetroU manteniendo `video_call`, `video_set_hold`, último frame congelado, TV/GamePad y restauración del estado GX2 de GLideN64. No sustituir `video.cpp`, Not64 ni audio AX. Verificar entrada y salida repetidas del menú con logs y compilar; crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Las pantallas se muestran y vuelven al juego sin perder imagen ni bloquear la GPU.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 8: Definir el modelo de vistas RetroU N64

- **ID:** TASK-008
- **Depende de:** TASK-007
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Exponer al dibujado la grilla, la lista, el carrusel y los estados de assets sin mezclar lógica de emulación.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/ui.h`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/ui.h`: ampliar `roms_view`/`ui_view` con modo grilla/lista/carrusel, rango visible, selección, generación de portadas y backdrop, progreso de descarga y estado de sidebar, manteniendo el contrato C/C++ de `ui_show` y el tamaño de memoria acotado. No incorporar un segundo renderizador ni cambiar Not64. Compilar las pruebas de interfaz existentes y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] El modelo compila en C y C++, representa las tres vistas y limita recursos visibles.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 9: Alimentar las vistas de biblioteca RetroU

- **ID:** TASK-009
- **Depende de:** TASK-004, TASK-008
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Publicar selección, filtros, recursos visibles y progreso de assets en el modelo de vista N64.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/library_wiiu.c`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/library_wiiu.c`: llenar el nuevo `roms_view` de `ui.h` para grilla/lista/carrusel, favoritos junto a All, índice #/A-Z, búsqueda, rango visible, portada y backdrop del seleccionado y progreso de descarga. Conservar lectura diferida con límite de memoria, procesar `covers_take_saved`/`library_cover_saved` y la generación de backdrops para refrescar durante la sesión. No bloquear el hilo de dibujo con lectura SD. Compilar, comprobar catálogo grande y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Los cambios de filtro, portada y backdrop actualizan la vista sin reiniciar y sin crecimiento continuo de memoria.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 10: Dibujar la biblioteca y navegación RetroU

- **ID:** TASK-010
- **Depende de:** TASK-007, TASK-008, TASK-009
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Sustituir la presentación de Our ROMs por la biblioteca RetroU.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/ui_draw.cpp`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/ui_draw.cpp`: dibujar biblioteca RetroU con grilla, lista, carrusel, estrella junto a All, índice #/A-Z, búsqueda, portadas y backdrop sin recorte; consumir el modelo de vista de `ui.h` y preservar el render bajo demanda. Mantener el motor de imagen de libgui en esta ronda, sin abrir un segundo dueño de GX2. Comparar con `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp` y las referencias de `C:/proyectos/RetroU/ejemplos`. Ejecutar las pruebas de dibujo de Our64, compilar y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Capturas de biblioteca N64 coinciden con la jerarquía visual RetroU y las tres vistas caben en TV y GamePad.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 11: Cambiar el flujo de arranque y regreso

- **ID:** TASK-011
- **Depende de:** TASK-010
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Abrir directamente la biblioteca RetroU y regresar allí al cerrar un juego.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/main.c`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/main.c`: sustituir el prompt inicial de Our64 por biblioteca RetroU; conservar selección TV/GamePad en ajustes, carga de ROM, cierre ProcUI, guardado ordenado y retorno a biblioteca tras salir del core. Registrar etapas `boot`, `library`, `load`, `run`, `pause`, `save` y `exit` en el log N64. No alterar emulación, audio AX ni utilidades de diagnóstico. Compilar y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Arranque → biblioteca → juego → menú → biblioteca → HOME funciona sin cierre inesperado.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 12: Unificar navegación y mandos N64

- **ID:** TASK-012
- **Depende de:** TASK-011
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Navegar la interfaz RetroU con GamePad, Pro, Classic, Wiimote y Nunchuk sin perder los cuatro puertos N64.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/input_wiiu.c`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/input_wiiu.c`: traducir navegación RetroU con D-Pad/sticks, A, B, Plus y atajos de menú por familia de mando, manteniendo reconexión, orden y hasta cuatro puertos del core N64. Conservar el esquema N64 de A/B/Z/C/Start/stick; no leer directamente `control-map.conf` v2 de NES/SNES/GBA. Registrar conexión, desconexión y reasignación. Probar la lógica pura de `input.c`, compilar y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Un Pro o Classic reconectado conserva su puerto y puede abrir el menú sin tomar el GamePad.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 13: Integrar controles y ajustes N64

- **ID:** TASK-013
- **Depende de:** TASK-012
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Incorporar a RetroU los ajustes de orden y mapeo propios de N64.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/setup_wiiu.c`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/setup_wiiu.c`: ofrecer desde el sidebar RetroU controles N64, cambiar orden de 1–4 jugadores, capturar y añadir/desasignar botones por GamePad/Pro/Classic/Wiimote/Nunchuk, perfiles y acceso a sonido/video/juegos. Guardar configuración N64 en `sd:/retrou/n64/config`, con lectura compatible de `sd:/wiiu/our64/config` cuando no exista la nueva. No sobrescribir ajustes de NES/SNES/GBA. Compilar y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Orden, mapeo y ajustes N64 persisten tras reiniciar y no afectan a las otras WUHB.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 14: Integrar el menú en partida

- **ID:** TASK-014
- **Depende de:** TASK-012
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Dar al menú pausado N64 el flujo de RetroU conservando sus operaciones de guardado.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/pause_wiiu.c`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/pause_wiiu.c`: organizar el menú en partida como RetroU, con continuar, cuatro slots con miniatura, cargar, guardar, controles y salir a biblioteca o Wii U. Mantener pausa del core y confirmaciones antes de operaciones destructivas; no cambiar el formato `.o64s`. Registrar cada operación y resultado. Compilar y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Guardar, cargar, reanudar y salir funcionan de forma repetida sin perder el frame ni el audio.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 15: Dibujar ajustes y menú en partida

- **ID:** TASK-015
- **Depende de:** TASK-013, TASK-014
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Completar la identidad visual RetroU en ajustes, controles y pausa.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/ui_draw.cpp`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/ui_draw.cpp`: dibujar sidebar, ajustes, orden, mapeo N64 y menú en partida en estilo RetroU; mantener feedback de captura, botón seleccionado sobre imagen de control, miniaturas y leyendas según dispositivo. Conservar estados `ui.h`, contraste y escala TV/GamePad. Ejecutar `tests/ui_shots.cpp`, inspeccionar capturas, compilar y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Las pantallas previstas están completas y son legibles en TV y GamePad, sin controles cortados.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 16: Completar portadas y backdrops

- **ID:** TASK-016
- **Depende de:** TASK-010
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Descargar portadas y backdrops faltantes, actualizar la vista y detener las tareas al salir.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/source/covers_wiiu.c`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/source/covers_wiiu.c`: mantener descarga de portadas faltantes bajo `sd:/retrou/n64/art`, añadir backdrops faltantes bajo `sd:/retrou/n64/backdrops`, informar terminadas/fallidas y publicar generación nueva para que la biblioteca refresque sin reinicio. Conservar la cancelación y unión del hilo al salir al menú Wii U, la tabla de identificadores de Our64 y el límite de memoria. No descargar a `retroarch`. Registrar inicio, progreso, cancelación y resultado. Compilar y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] Portada y backdrop aparecen sin reiniciar y el cierre con descarga activa termina sin colgar la consola.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 17: Finalizar nombre, recursos y log N64

- **ID:** TASK-017
- **Depende de:** TASK-015, TASK-016
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Empaquetar la WUHB como RetroU N64 con recursos y log separados.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/Our64/player/Makefile`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/Our64/player/Makefile`: mantener `APP_NAME`/`APP_SHORTNAME` como `RetroU N64`, integrar los recursos autorizados de `C:/proyectos/RetroU/assets/console/n64` y `assets/controles/n64.png`, compilar el log como `retrou_n64.log` dentro de `sd:/retrou/n64`, y conservar Not64, GLideN64, AX y sus licencias. No incluir SDL/Libretro ni alterar los otros targets. Compilar RELEASE=1 y crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [x] WUHB arranca en Cemu, se identifica como RetroU N64 y genera log N64 propio.
- **Implementación real:** además del Makefile se registraron los tres PNG de
  metadata, la imagen del mando integrada y el filtro de logs `INPUT:`,
  `PAUSE:` y `ASSETS:`; los cuatro parches WUT existentes quedaron en un
  commit separado para que el código de la WUHB tenga una revisión fija.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 18: Actualizar el resumen del proyecto

- **ID:** TASK-018
- **Depende de:** TASK-017
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Documentar arquitectura, rutas y alcance real de RetroU N64.
- **Archivos / Recursos Afectados:**
  - `README.md`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/RetroU/README.md`: describir N64 como WUHB independiente basada en Not64 + GLideN64 + AX y con interfaz RetroU; registrar build en Our64, staging, rutas nuevas bajo `retrou`, lectura compatible de datos anteriores y prueba en hardware pendiente o confirmada según evidencia. Aclarar que N64 no usa Libretro y que AUD-2/AUD-3 de GBA siguen pendientes. Crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [x] README coincide con el binario construido y no declara verificación inexistente.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 19: Actualizar instrucciones de compilación nativa

- **ID:** TASK-019
- **Depende de:** TASK-017
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Explicar el build y la recuperación de N64 sin mezclarlo con CMake Libretro.
- **Archivos / Recursos Afectados:**
  - `native/README.md`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/RetroU/native/README.md`: documentar que NES/SNES/GBA salen de CMake y que N64 sale de `C:/proyectos/Our64/tools/build-retrou-n64.sh`, con versión fijada, log de build, destino `dist/wiiu/apps/RetroN64U/RetroN64U.wuhb`, log runtime N64 y procedimiento de volver al hash/WUHB previo. No sugerir un core Libretro N64. Crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [x] Las instrucciones de build reproducen N64 sin tocar los tres targets GX2.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [x] Tarea 20: Documentar la ronda de hardware N64

- **ID:** TASK-020
- **Depende de:** TASK-017
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Dejar una matriz reproducible de validación antes de sustituir la WUHB funcional.
- **Archivos / Recursos Afectados:**
  - `docs/hardware-validation.md`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/RetroU/docs/hardware-validation.md`: agregar pruebas N64 en Wii U para arranque, ROMs `.z64/.n64/.v64`, grilla/lista/carrusel, favoritos, búsqueda, portadas, GamePad/Pro/Classic/Wiimote/Nunchuk, 1–4 jugadores, reconexión, atajos de menú, guardado SRAM, cuatro estados, audio AX, retorno y HOME, salida con descarga activa y datos antiguos. Anotar hash de cada WUHB, hash del commit Our64 y ruta `sd:/retrou/n64/retrou_n64.log`. No afirmar que pasó ninguna prueba no realizada. Crear commit descriptivo. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [x] La matriz diferencia claramente pruebas en Cemu, en hardware y pendientes.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 21: Cerrar N64-2 tras confirmación real

- **ID:** TASK-021
- **Depende de:** TASK-020, TASK-018, TASK-019 y confirmación de hardware del usuario
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Marcar terminado N64-2 solo después de superar la matriz de hardware.
- **Archivos / Recursos Afectados:**
  - `PENDIENTES.md`
- **Instrucción para el Worker Local:**
  > "Modificar solo `C:/proyectos/RetroU/PENDIENTES.md` una vez que el usuario confirme toda la ronda N64 en Wii U: marcar N64-2 como ✅ con fecha y hashes de build/commits. Si falla algo, dejar N64-2 🔧, describir el fallo y conservar la WUHB N64 anterior como rollback. No cambiar AUD-2 ni AUD-3: el audio GBA se retomará en otra actividad. Crear commit descriptivo y mostrar el hash. Imprimir `[TASK_COMPLETE]` al finalizar."
- **Verificación de Éxito:**
  - [ ] N64-2 solo figura ✅ con evidencia de hardware; AUD-2 y AUD-3 siguen abiertos.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

</details>
