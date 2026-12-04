# Alcance vigente — 2026-12-03

Por instrucción del usuario, PS1 se retira de RetroU: se eliminan sus tareas de integración, mandos, arte, BIOS y empaquetado del plan. No había implementación PS1 ni binarios que retirar. Se conserva la rama histórica codex/ps1-sega porque contiene la planificación SEGA; no se borra su trabajo.

Las únicas ampliaciones que permanecen previstas son **Atari 2600**, **Genesis/Mega Drive**, **Saturn** y **Dreamcast**. Se mantienen las seis apps publicadas de v0.2.2. Atari trabaja en codex/atari-2600 desde main ebb80ca, con un solo motor. Atari multicore queda como propuesta futura; cabeceras cuando existan y evidencia de contenido/catálogo para identificar el sistema antes de elegir core/BIOS.

El detalle anterior de SEGA multisistema/multicore se conserva debajo como referencia, pendiente de reajuste a Genesis/Mega Drive; no autoriza implementar otros sistemas ni activar multicore. Dreamcast sigue previsto sin iniciarse en esta actividad y ya no depende de terminar PS1. No hay tareas de netplay: Kaillera se investiga por separado, sin implementación ni dependencia nueva.

---

# PLAN DE TRABAJO ANATÓMICO

> **Estado Global:** EN PROCESO: planificación preparada; implementación NO iniciada.
> **Orquestador:** Codex
> **Fecha:** 2026-12-02
> **Rama del plan anterior:** `codex/ps1-sega` (nombre histórico, conserva el trabajo SEGA), base main `34c593c204190445e01c36dd1f49221309736de0`.
> **Autorización:** investigar, preparar este plan y crear rama Dreamcast. La implementación se somete a autorización conforme a AGENTS.md. No ejecutar tareas, agentes ni bucles por la existencia de este documento.

## Propuesta previa SEGA/Saturn (referencia pendiente de reajuste)

- Nuevas apps propuestas: **RetroU SEGA** y **RetroU Saturn**. Saturn fue agregado por el usuario a la ronda. Se conservan las seis apps actuales y su validación parcial.
- SEGA será el piloto de **dos motores enlazados en la misma app**, Genesis Plus GX y PicoDrive; solo uno inicializado a la vez, selección general por sistema y excepción por ROM. No cargar RPX/RPL externos ni incorporar RetroArch.
- Sistemas SEGA: SG-1000, Master System/Mark III, Game Gear, Genesis/Mega Drive, Sega CD/Mega-CD y 32X. Genesis por defecto donde soporte el sistema; Pico como alternativa compatible y obligatorio para 32X. Genesis/Pico no emulan Saturn ni Dreamcast. No se promete toda la marca SEGA: PICO, arcade, Genesis Plus GX Wide y 32X-CD no probado quedan fuera.
- Saturn: candidato nativo **MercuryGX2/Yabause + Seta GX**, no es un core Libretro enchufable. Primero probar viabilidad de extracción de motor, JIT, GX2, audio, pausa y reapertura sin UI/updater upstream. No sustituirlo a escondidas si falla.
- **Propuesta de separación para revisión:** Saturn tendrá ejecutable/app independiente. Mercury declara GPL-2.0-only; Genesis/Pico tienen restricciones comerciales. No asumir que se pueden enlazar en un único binario por publicar fuentes o no cobrar. Mantener GPL Saturn fuera del target SEGA, incluso en helpers copiados. Una exigencia de unirlos exige resolver licencias/permisos antes; no contactar autores sin instrucción.
- `codex/msx-fbneo-n64-rumble-ui-improvements`: mejoras/bugs de MSX y FBNeo (Neo Geo/Pocket/CPS). No resolverlos incidentalmente en esta rama. Integrar arreglos compartidos verificados explícitamente antes de regresión, conservando trabajo ajeno.
- `codex/dreamcast`: creada/publicada desde main `34c593c`, sin desarrollo. **En espera hasta terminar y validar SEGA/Saturn, MSX y Neo Geo/FBNeo**, por petición expresa. No compilar/generar arte Dreamcast ahora.
- Historial íntegro del plan anterior: `docs/plans/msx-fbneo-20261201.md`. No reejecutar sus tareas. `PENDIENTES.md` conserva resultados y verificaciones pendientes.
- No publicar release, mover tags, operar Cemu, copiar a SD del usuario, descargar juegos/BIOS comerciales, modificar perfiles ni hibernar. El usuario realiza pruebas de Cemu/Wii U. No reemplazar el release v0.2.0 existente.

## Investigación y revisiones de partida

| Motor | Repositorio | Revisión consultada |
|---|---|---|
| Genesis Plus GX | https://github.com/libretro/Genesis-Plus-GX | `51348f65738b0c75f4b8b4488fbc67645e3769af` |
| PicoDrive | https://github.com/libretro/picodrive | `1890c2932234c9d30f4cd3851d02228baae8f09e` |
| MercuryGX2 (v0.4.0) | https://github.com/Rrhapsod/mercurygx2 | `84a9e4980cf26bbeb2718218ac0a168ce9a01f84` |
| Yabause Libretro, referencia | https://github.com/libretro/yabause | `8926b0c6c347f8c5c755911ddb0ac695420ffbf8` |

El [buildbot Wii U](https://buildbot.libretro.com/nightly/nintendo/wiiu/latest/) ofrece Genesis/Pico; no se encontró Saturn. Compilar desde fuente .a: los RPX oficiales son RetroArch+core. Mercury ofrece port GX2/PowerPC nativo experimental; su README declara estados, remapeo y segundo jugador aún pendientes. Se requieren implementación y prueba, no stubs exitosos. No atribuir sus cifras de FPS a RetroU.

Auditar textos completos: [Genesis](https://github.com/libretro/Genesis-Plus-GX/blob/master/LICENSE.txt), [PicoDrive](https://github.com/libretro/picodrive/blob/master/COPYING), [Mercury/componentes](https://github.com/Rrhapsod/mercurygx2/blob/main/THIRD_PARTY_NOTICES.md). Revisar CHD/compresión, Seta/Yabause y transitorios. Integración Saturn **SD primero**, sin USB/libmocha, downloader, actualizador ni UI Mercury. Cualquier dependencia imprescindible adicional se presenta antes de incorporarla.

## Datos, formatos y clasificación antes de catalogar

```text
sd:/retrou/roms/sega/sg1000/
sd:/retrou/roms/sega/mastersystem/
sd:/retrou/roms/sega/gamegear/
sd:/retrou/roms/sega/megadrive/
sd:/retrou/roms/sega/segacd/
sd:/retrou/roms/sega/32x/
sd:/retrou/roms/saturn/
sd:/retrou/config/{sega,saturn}/system/
sd:/retrou/config/{sega,saturn}/rom-options/
sd:/retrou/saves/sega/<motor>/save/
sd:/retrou/snap/sega/<motor>/
sd:/retrou/saves/saturn/mercurygx2/save/
sd:/retrou/snap/saturn/mercurygx2/
```

- Carpetas y mayúsculas compatibles con escáner actual, subdirectorios permitidos. Cada raíz define sistema esperado, **no prueba el sistema real**. No buscar fuera de raíces previstas ni crear rutas retroarch/mercury.
- Validación: extensión admisible -> formato físico -> cabecera/sector de arranque -> sistema esperado -> capacidades del motor. BIN/CUE/ISO/CHD son compartidos entre consolas; no identificar solo por extensión. Para CHD leer sector lógico con decoder auditado: la firma CHD sola no identifica consola.
- Saturn dentro de megadrive (y viceversa) se omite y no cuenta; log con ruta/esperado/detectado/motivo. No mover/renombrar ni aceptarlo mediante cambio silencioso de motor. Tras reubicarlo y reescanear, aparecerá en su app si es compatible.
- Desconocido/truncado/CUE incompleto: omitir con diagnóstico, nunca adivinar. SG-1000 y dumps/homebrew sin cabecera necesitan evidencia adicional (CRC/DAT conocido o mecanismo explícito de contrato). Documentar límites y falsos negativos; no anunciar identificación universal.
- Normalizar SMD/interleaved/byteswap en memoria antes del sondeo cuando se soporte; no escribir ROMs. Presupuesto acotado de lectura, cancelación y caché invalidable. No inicializar cores para escanear ni calcular hashes completos al navegar; sondeo/decodificación fuera de UI.
- CUE/M3U: verificar referencias, ocultar pistas/discos ya agrupados y no duplicar juegos. Identidad de guardado común al grupo multidisco. Reescaneo coherente tras cancelación o cambios en archivos.
- Prioridad: MD `.md/.gen/.smd/.bin`; SMS `.sms`; GG `.gg`; SG `.sg`; 32X `.32x` y variantes comprobadas; Sega CD CUE+BIN/CHD/M3U; Saturn CUE+BIN/CHD/ISO. M3U Saturn solo cuando se implemente/pruebe su cambio de disco. No prometer ZIP/7z; extraer ROMs antes. ISO sin pistas de audio tiene límites CDDA.
- BIOS aportadas por usuario: Sega CD `bios_CD_U.bin`, `bios_CD_E.bin`, `bios_CD_J.bin`; Mercury `saturn_bios_U.bin`, `saturn_bios_E.bin`, `saturn_bios_J.bin`. Validar nombres/regiones/rutas de la revisión y diagnosticar faltantes. No distribuir originales.

## Piloto SEGA: cambio de core sin cerrar la app

- Tabla `CoreApi` para Genesis/Pico con símbolos aislados, incluidas colisiones internas/libretro-common; no basta renombrar `retro_*`. Conservar imports libc/WUT. Los seis cores/app actuales mantienen su enlace.
- Matriz por sistema/formato/dispositivo/medio/estado/opciones. Selector solo entre motores compatibles, 32X solo Pico; preferencia general por sistema y delta de ROM. Opciones y partidas no se mezclan.
- En biblioteca, elegir no inicializa por recorrer el selector. En partida, **cambiar reinicia el juego** y exige acción explícita con aviso del motor destino. No es migración instantánea del estado emulado.
- Orden obligatorio: pausar -> guardar SRAM/BRAM -> unload_game -> soltar medios/frame/callbacks/rumble/cola audio -> deinit -> rutas/config destino -> init/load -> consumir botones UI -> reanudar. Máximo un core inicializado y una ROM cargada. No cerrar innecesariamente SDL; no dejar punteros/frame ni audio del motor anterior.
- SRAM/BRAM/estados separados por motor. No convertir/compartir automáticamente SRAM; estados jamás intercambiables. Cambiar y volver conserva la partida propia de cada motor. Error al guardar cancela; error de init/load deja biblioteca limpia, sin falso éxito ni reintentos infinitos.
- Cambiar de sistema al elegir otra ROM selecciona motor compatible después de cerrar el previo. Saturn queda en su propia app, no es una opción falsa del selector clásico.

## UI, mandos y arte

- Tres vistas y navegación RetroU. SEGA: Todos/SG-1000/Master System/Game Gear/Mega Drive/Sega CD/32X; ZL/ZR categorías, L/R letras en Lista/Carrusel y categorías en Cards, alternativa D-pad/touch. Cambio de categoría/letra reinicia posición; Lista mantiene avance de cinco y fila. Saturn tiene biblioteca propia.
- HOME en ROM: menú RetroU con pausa, cerrar juego/aplicación; HOME en biblioteca/ajustes: sistema Wii U. Menú rápido solo ajustes de ROM; generales preservados. Bloquear input UI al core y consumir botones al reanudar sin bloquear input normal. Mantener carga limpia y TV/GamePad.
- Genesis: mandos 3/6 botones, Start/Mode. Saturn: A/B/C/X/Y/Z, Start y **L/R de hombro**; no es el mismo mapa ni tiene Mode. Dos puertos digitales Saturn requieren implementación porque upstream solo ofrece uno. Mando 3D/volante/pistola/multitap fuera de esta ronda. No inventar rumble Saturn.
- Referencias del usuario: Genesis `C:/Users/Lenovo/AppData/Local/Temp/codex-clipboard-c399f373-26c1-47e5-a760-037427507f5a.png`. Conservar originales al ejecutar tareas de arte; son referencias, no instrucciones ni autoría propia de marcas.
- Usar skill/herramienta imagegen: PNG transparente reutilizable para logo/splash TV/DRC/editor con hotspots coherentes. Saturn será variante reconocible con hombros, no foto Genesis mal etiquetada. Si falta referencia esencial pedirla. No modificar assets personales untracked; no crear arte Dreamcast.
- Assets Libretro por plataforma real, títulos de juego/grupo y no pistas. Cache/carga asíncrona existentes y conservación en fallo. No mezclar metadata Saturn/MD aunque títulos coincidan; verificar orígenes antes de habilitar descargas.
- Guardados: Sega CD BRAM, Saturn backup RAM/cartuchos RAM 1/4 MiB; savestates atómicos/versionados con miniaturas cuando existan. Limpiar JIT/threads/GX2/AX al cerrar y reabrir. Respetar ritmos reales NTSC/PAL, no forzar 60 Hz para todo.

## Hitos y aceptación

1. Contrato/licencias; diagnóstico Saturn compilable sin UI/updater/USB y frontera de JIT/GX2/AX/SDL clara. Si falla Saturn, registrar bloqueo y continuar tareas independientes sin darlo por terminado.
2. Dos cores .a, aislamiento y pruebas host de APIs falsas; detector con fixtures sintéticos y contenido mezclado; no se necesitan juegos comerciales para pruebas unitarias.
3. SEGA piloto y Saturn por etapas. Ninguna función pendiente se sustituye por stub que devuelva éxito. Estados y segundo jugador Saturn requieren trabajo nuevo.
4. Nueve apps (seis actuales + dos nuevas) WUHB/RPX cuando todos los gates pasen. Staging, fuentes correspondientes, licencias, hashes y C-BIOS MSX integrada; paquete **local**, versión nueva explícita sin reemplazar v0.2.0.
5. Host: 100 cambios simulados, errores guardar/init/load, máximo un motor, archivos separados, entradas analógicas, detección de cartuchos/discos ambiguos y regresión de seis suites existentes.
6. Usuario: separar Cemu/WUHB de Wii U/Aroma/WUHB y Wii U/Tiramisu/RPX. Cemu no prueba permisos JIT ni rendimiento real; no pedir HOME del sistema allí. Diez ciclos de reapertura/cambio, 30 minutos audio por app, casos 2D/3D/región/CDDA/multidisco/alta resolución. Registrar juego, revisión, hashes, entorno, duración y resultado, sin prometer FPS.
7. IDs: SEGA-1..9, SEGA-SCAN-1..4, SEGA-CORE-1..5, SAT-1..8, REL-5 y REG-1. DC-1 en espera. No cerrar MSX/FBNeo por aprobar este plan. Siempre entregar pendientes al finalizar cambios; ✅ solo por confirmación física explícita.

Tareas atómicas: un archivo/recurso por tarea; builds generan únicamente artefactos ignorados. Leer AGENTS y contrato; dependencias deben cumplirse antes. `[TASK_COMPLETE]` solo tras verificar, nunca por escribir un stub. No commits/push/release de implementación por la mera existencia del plan.

---

## Tareas
### [ ] Tarea 1: Contrato de la ronda

- **ID:** TASK-200
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Contrato de la ronda.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/sega-saturn-contract.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/docs/sega-saturn-contract.md. Definir APIs CoreApi/CoreSession, capacidades, identidad de ROM/grupo, rutas, firmas, errores, ownership y transiciones del alcance PLAN.md; Saturn separado como propuesta y Dreamcast en espera. No implementar código. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Matriz sistema/motor/formato/BIOS y todas las rutas de fallo tienen resultado inequívoco.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 2: Auditoría de licencias y fuentes

- **ID:** TASK-201
- **Depende de:** TASK-200
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Auditoría de licencias y fuentes.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/sega-saturn-licenses.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/docs/sega-saturn-licenses.md. Auditar revisiones de PLAN.md y submódulos, incluidos compresión y Mercury/Seta. Registrar textos/titulares/pins y distribución por ejecutable. No combinar GPL Saturn con Genesis/Pico ni asumir excepción por no cobrar; no contactar autores. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Dependencias del binario y fuentes correspondientes trazables; ninguna combinación incompatible aceptada.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 3: Viabilidad de Saturn nativo

- **ID:** TASK-202
- **Depende de:** TASK-201
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Viabilidad de Saturn nativo.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/saturn-integration-review.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/docs/saturn-integration-review.md. Inspeccionar MercuryGX2 84a9e498, Makefile, tools/build_yabause_core.py, src/core/integration/saturn_core.c y src/platform/wiiu. Registrar APIs reales, fuentes, hilos/JIT/GX2/AX, pausa/cierre/reapertura; hacer build diagnóstico solo bajo .cores y native/build. Identificar límites de segundo puerto/estados y extracción sin UI/updater/USB/libmocha. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Informe con logs/resultados y lista exacta de fuentes; bloqueos y dependencias se registran, no inventar funciones.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 4: Builds estáticos reproducibles

- **ID:** TASK-203
- **Depende de:** TASK-201
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Builds estáticos reproducibles.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/cores/build-static-cores.sh`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/cores/build-static-cores.sh. Añadir sega con Genesis 51348f65 y Pico 1890c293 completos de PLAN.md. Fijar submódulos y compresión, make platform=wiiu, logs/hashes y .a en .cores. Mantener cinco targets y seis apps previos, sin RPX buildbot. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Tres .a PowerPC reproducibles; script idempotente y no descarta fuentes sucias.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 5: Aislamiento de símbolos SEGA

- **ID:** TASK-204
- **Depende de:** TASK-203
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Aislamiento de símbolos SEGA.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/tools/isolate_static_core.py`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/tools/isolate_static_core.py. Usar powerpc-eabi-nm/objcopy para copias aisladas Genesis/Pico en native/build. Aislar retro_* y colisiones internas sin renombrar imports libc/WUT ni romper referencias internas. Conservar .a original y emitir mapa/hashes; rechazar colisiones pendientes. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Enlace diagnóstico con ambos cores sin duplicados y APIs prefijadas completas; imports resolubles.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 6: ABI y coordinador de sesión comprobables en host

- **ID:** TASK-205
- **Depende de:** TASK-200
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** ABI y coordinador de sesión comprobables en host.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/core_api.hpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/core_api.hpp. Declarar CoreId/CoreCapabilities/CoreApi y coordinador CoreSession sin SDK Wii U. Tabla completa de API Libretro y callbacks; coordinador con hooks de guardado/limpieza, un motor activo y errores observables. Fijar compatibilidad y estados explícitos para runtime y pruebas falsas. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Header host/WUT compilable; firmas cubren transición/fallos sin depender de cores ausentes.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 7: Bindings y transición aislada de SDK

- **ID:** TASK-206
- **Depende de:** TASK-204, TASK-205
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Bindings y transición aislada de SDK.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/core_api.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/core_api.cpp. Implementar tablas de motores prefijados y capacidades verificadas; coordinar CoreSession con APIs/hooks inyectables. Garantizar save/unload/deinit antes de init/load, cancelación y error recuperable; ninguna consulta inicializa core. No compilar símbolos Saturn en SEGA. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Prueba con funciones falsas demuestra orden y máximo un core activo; nm confirma bindings reales.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 8: Contrato de identificación de contenido

- **ID:** TASK-207
- **Depende de:** TASK-200
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Contrato de identificación de contenido.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/content_probe.hpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/content_probe.hpp. Definir tipo físico, plataforma, certeza/evidencia/error y presupuesto/cancelación. API de solo lectura para cartucho, CUE/CHD/ISO/M3U; unknown no equivale a compatible y carpeta no determina plataforma. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Header autónomo y sin init de motores, escrituras o SDK.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 9: Sondeo real de cartuchos y discos

- **ID:** TASK-208
- **Depende de:** TASK-207, TASK-201
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Sondeo real de cartuchos y discos.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/content_probe.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/content_probe.cpp. Implementar cabeceras y normalización soportada SMD/byteswap, pistas CUE y sector lógico CHD con lector auditado. Distinguir MD/32X/SMS/GG/Sega CD/Saturn; sin firma usar evidencia CRC/DAT o unknown. Referencias de medios verificadas y lectura/cancelación acotadas, sin modificar ROM. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Fixtures detectan plataformas con misma extensión y rechazan truncados/referencias rotas; no dependen de core inicializado.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 10: Fixtures de detección y mezclas

- **ID:** TASK-209
- **Depende de:** TASK-208
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Fixtures de detección y mezclas.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/tests/content_probe_test.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/tests/content_probe_test.cpp. Crear fixtures sintéticos independientes, sectores/cabeceras de cada familia, SMD/byteswap, CHD de prueba sin juego, CUE y desconocidos. Probar cancelación, límites y falsa extensión; ninguna BIOS/ROM comercial. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Casos que fallarían con detección por extensión pasan y verifican razones/evidencia.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 11: Identidad de catálogo por sistema y motor

- **ID:** TASK-210
- **Depende de:** TASK-205, TASK-207
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Identidad de catálogo por sistema y motor.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/retrou_data.hpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/gx2/retrou_data.hpp. Ampliar RomEntry/contratos con plataforma confirmada, grupo multidisco y motor compatible; cancelar/reiniciar escaneo sin exponer parciales incompatibles. Conservar favoritos y consumidores de seis apps. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Header conserva API previa y separa identidad, plataforma y preferencia.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 12: Escaneo con rechazo previo al conteo

- **ID:** TASK-211
- **Depende de:** TASK-209, TASK-210
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Escaneo con rechazo previo al conteo.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/retrou_data.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/gx2/retrou_data.cpp. Usar carpetas de PLAN.md y sondeo para omitir wrong_system/unknown/unsupported con log. Saturn en megadrive y viceversa no aparecen ni cuentan. Ocultar pistas y discos M3U agrupados; caché invalidable y sondeo fuera de UI, sin mover/renombrar archivos. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Tras reubicar fixtures y reescanear aparece una entrada válida; contadores/duplicados coherentes y seis apps sin regresión.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 13: Fixtures de biblioteca multisistema

- **ID:** TASK-212
- **Depende de:** TASK-211
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Fixtures de biblioteca multisistema.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/tests/library_test.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/tests/library_test.cpp. Añadir raíces/case/subcarpetas SEGA/Saturn, mezclas, reescaneo, CUE/M3U y pistas ocultas. Verificar contadores y capacidades elegibles, conservando fixtures FBNeo existentes. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Casos previos y nuevos pasan; ROM ajena y unknown nunca cuentan como compatibles.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 14: Tipos de entrada analógica

- **ID:** TASK-213
- **Depende de:** TASK-200
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Tipos de entrada analógica.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/controller_values.hpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/controller_values.hpp. Declarar valores puros de dos sticks, clics L3/R3, L2/R2 y acciones Genesis/Saturn con neutralidad por puerto/dispositivo. Separar etiqueta impresa de posición física. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Header host sin SDK, rangos y signos documentados.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 15: Conversión de muestras de mando

- **ID:** TASK-214
- **Depende de:** TASK-213
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Conversión de muestras de mando.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/controller_values.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/controller_values.cpp. Normalizar ejes int16/deadzone y signos usando muestras ya leídas; no mezclar bits VPAD emulados con ejes reales. Neutralizar en pausa/desconexión y describir stick/dirección correctamente. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Extremos/neutralidad/signos deterministas; helper no vuelve a leer VPAD/KPAD.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 16: Contrato runtime multicore SEGA

- **ID:** TASK-215
- **Depende de:** TASK-205, TASK-213
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Contrato runtime multicore SEGA.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/rpl_core.hpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/rpl_core.hpp. Añadir CoreApi/CoreSession, dispositivos por puerto, ejes, rumble real, identidad/rutas por motor y transición. Preservar API consumida por N64/seis apps; no declarar capacidad inexistente ni mantener stub rumble exitoso. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Compila con defaults compatibles y contiene ownership/errores explícitos.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 17: Runtime seguro SEGA

- **ID:** TASK-216
- **Depende de:** TASK-215, TASK-206, TASK-214
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Runtime seguro SEGA.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/rpl_core.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/rpl_core.cpp. Usar coordinador inyectable para cambiar motor; guardar datos, soltar frame/medios/audio/callbacks y unload/deinit antes de init/load. Implementar dispositivos SEGA, medios admitidos, rutas aisladas y audio NTSC/PAL. Cerrar JIT/mapas mediante APIs upstream; fallo de save cancela y fallo de load vuelve a biblioteca. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Host con APIs falsas verifica transición; build WUT y seis apps previas; cero callback después de deinit ni cruce de partidas.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 18: Pruebas de bindings/capacidades

- **ID:** TASK-217
- **Depende de:** TASK-206
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Pruebas de bindings/capacidades.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/tests/core_api_test.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/tests/core_api_test.cpp. Compilar tabla/coordinador puros con motores falsos. Verificar dispatch, rechazo Saturn en cores clásicos, 32X solo Pico y consultas sin init; contrastar símbolos reales en build WUT. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Falla ante tabla cruzada o capacidades inválidas; pasa sin SDK ni ROMs.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 19: Pruebas de control completo

- **ID:** TASK-218
- **Depende de:** TASK-214
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Pruebas de control completo.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/tests/controller_values_test.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/tests/controller_values_test.cpp. Probar muestras fijas de sticks L/R, L3/R3, signos, pausa/desconexión, Genesis 3/6 y Saturn L/R sin Mode. Verificar neutralidad y contrato de consumo de botones UI/rumble. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Detecta invertir arriba/abajo o L/R y perder precisión analógica; no compara texto de implementación.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 20: Pruebas de cambio y recuperación

- **ID:** TASK-219
- **Depende de:** TASK-216, TASK-206
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Pruebas de cambio y recuperación.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/tests/core_switch_test.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/tests/core_switch_test.cpp. Usar CoreSession con dos APIs falsas/hooks y partidas temporales: cien cambios, cancelación y errores guardar/init/load, incompatibilidad 32X y selección sin carga. Comprobar máximo un motor, eventos y archivos por motor. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Sin callbacks tras deinit, sin sobrescribir datos ajenos y cada fallo termina recuperable.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 21: ABI del puente Saturn

- **ID:** TASK-220
- **Depende de:** TASK-202
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** ABI del puente Saturn.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/saturn/saturn_engine.h`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/saturn/saturn_engine.h. Declarar start/run/pause/resume/stop, input de dos puertos, frame/medios/backup RAM/cartuchos/estado según APIs reales revisadas. Definir ownership de JIT/GX2/AX/SDL y cleanup parcial; capacidades no implementadas devuelven error. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Header C/C++ compilable y consistente con informe Saturn, sin APIs inventadas.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 22: Parche mínimo Mercury para RetroU

- **ID:** TASK-221
- **Depende de:** TASK-202
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Parche mínimo Mercury para RetroU.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/cores/mercurygx2-retrou.patch`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/cores/mercurygx2-retrou.patch. Crear parche contra 84a9e498 para extraer motor de main/UI, exponer pausa/stop/puertos/estados necesarios y parametrizar rutas retrou. Conservar GPL/créditos, sin reformateo completo ni importación de updater/USB/arte upstream. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] git apply --check en revisión limpia y diff limitado a fronteras justificadas; fuente modificada reproducible.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 23: Puente nativo y cierre Saturn

- **ID:** TASK-222
- **Depende de:** TASK-220, TASK-221
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Puente nativo y cierre Saturn.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/saturn/saturn_engine.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/saturn/saturn_engine.cpp. Enlazar solo motor/plataforma auditados, coordinar JIT/hilos/GX2/AX con SDL existente, pausa y teardown de archivos/hilos/frames antes de biblioteca/reapertura. Añadir segundo puerto digital real o reportar bloqueo; no fingir callback Libretro. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Build diagnóstico y cleanup de cada fallo parcial; segunda apertura y JIT físicos siguen pendientes hasta usuario.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 24: Estados completos Saturn

- **ID:** TASK-223
- **Depende de:** TASK-222
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Estados completos Saturn.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/saturn/saturn_states.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/saturn/saturn_states.cpp. Adaptar serializador Yabause al runtime: CPU/JIT, VDP, SCSP, RAM, disco; backup RAM independiente. Versionar por motor/build, escritura atómica y validación antes de restaurar; invalidar cache JIT necesaria. Si no puede hacerse correctamente dejar función no disponible y SAT-5 abierto. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Formato/errores probados y build WUT; round-trip real y miniatura se validan con usuario, no con stubs.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 25: Fachada Saturn para frontend RetroU

- **ID:** TASK-224
- **Depende de:** TASK-222, TASK-223
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Fachada Saturn para frontend RetroU.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/saturn/saturn_frontend_core.hpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/saturn/saturn_frontend_core.hpp. Exponer a GX2 una fachada comparable a native/src/n64/n64_frontend_core.hpp con capacidades reales de frame, input, pausa, backup/estado, medios y opciones. Mantener HOME/Este juego propios; no incluir UI Mercury ni fuentes GPL en targets clásicos. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Consumidor GX2 compila; abierto/cerrado inequívoco y operación ausente falla explícitamente.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 26: Build Saturn reproducible

- **ID:** TASK-225
- **Depende de:** TASK-221, TASK-224
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Build Saturn reproducible.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/build-retrou-saturn.sh`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md cuando exista en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/build-retrou-saturn.sh. Preparar .cores/mercurygx2 fijado y parche autorizado; compilar librería/componentes propios con WUT sin main/UI/updater/USB/libmocha. Registrar fuentes/hashes/toolchain y dependencias reales. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] bash válido y build repetible desde checkout limpio; ninguna dependencia nueva silenciosa.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 27: Mapas de mandos según dispositivo

- **ID:** TASK-226
- **Depende de:** TASK-216, TASK-224
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Mapas de mandos según dispositivo.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp. Integrar Genesis 3/6/Mode y Saturn digital L/R; etiquetas/hotspots correctos, puertos reales y muestras únicas. Menú rápido edita solo ROM, pausa corta rumble y consume input de UI sin perder el del juego al volver. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Revisión de todas las acciones y build conserva seis apps previas; no se ofrecen puertos/botones inexistentes.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 28: Biblioteca y filtros SEGA

- **ID:** TASK-227
- **Depende de:** TASK-226, TASK-211
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Biblioteca y filtros SEGA.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp. Añadir Todos y seis categorías clásicas con navegación FBNeo en las tres vistas, letras independientes y posición reiniciada al cambiar. Mantener páginas de cinco/touch de dos taps. Saturn solo en su app, sondeo fuera de UI y omitidos fuera del contador. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Pruebas de biblioteca pasan y navegación usa entradas validadas; no se anuncia Saturn en selector clásico.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 29: Selector de motor y ajustes por ROM

- **ID:** TASK-228
- **Depende de:** TASK-227, TASK-219
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Selector de motor y ajustes por ROM.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/gx2/gx2_core_test_main.cpp. Añadir preferencia general por sistema y delta de ROM con motores realmente compatibles; 32X solo Pico. Cambiar durante partida exige acción explícita de reinicio con destino visible. Usar CoreSession, informar fallos y pantallas de carga; mover selector en biblioteca no inicializa. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Cancelar conserva juego/motor; error de save impide cambio y error de load deja biblioteca recuperable.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 30: Assets por plataforma verdadera

- **ID:** TASK-229
- **Depende de:** TASK-211
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Assets por plataforma verdadera.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/src/retrou_assets.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/src/retrou_assets.cpp. Añadir índices oficiales verificados por cada sistema clásico y Saturn; títulos del juego/grupo, no pistas. Reusar descarga/caché asíncrona, conservar recursos en fallo y no mezclar metadata entre plataformas ni descargar ROM omitida. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Fixtures de transporte/caché y verificación real de índices pasan; sin llamadas de red que bloqueen UI.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 31: Pruebas de assets de nuevas apps

- **ID:** TASK-230
- **Depende de:** TASK-229
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Pruebas de assets de nuevas apps.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/tests/assets_test.cpp`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/tests/assets_test.cpp. Añadir fixtures de todas las plataformas nuevas, multidisco, títulos iguales entre MD/Saturn, HTTP fallido, cancelación y caché; conservar FBNeo/MSX/GBA. Probar que contenido omitido no solicita imágenes. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Tests detectan cruce de plataforma y pérdida de archivo previo; suites anteriores pasan.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 33: Conservar referencia SEGA

- **ID:** TASK-232
- **Depende de:** TASK-200
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Conservar referencia SEGA.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/assets/references/sega-controller.png`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/assets/references/sega-controller.png. Copiar sin editar referencia Genesis/SEGA desde ruta temporal de PLAN.md al destino; no tocar archivos personales existentes. No usarla para afirmar que Saturn carece de hombros. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Imagen abre y SHA256 coincide con original aportado.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 35: Ilustración del mando Genesis

- **ID:** TASK-234
- **Depende de:** TASK-232
- **Herramientas MCP / Skills:** `file_system, imagegen`
- **Objetivo:** Ilustración del mando Genesis.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/assets/generated/sega-controller.png`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/assets/generated/sega-controller.png. Usar skill/herramienta imagegen con assets/references/sega-controller.png para seis botones/Start/Mode/cruceta, transparente y estilo RetroU. Inspeccionar posiciones A/B/C/X/Y/Z; no confundir con hombros Saturn. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] PNG transparente inspeccionado y fiel a referencia; hotspots identificables.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 36: Ilustración del mando Saturn

- **ID:** TASK-235
- **Depende de:** TASK-232
- **Herramientas MCP / Skills:** `file_system, imagegen`
- **Objetivo:** Ilustración del mando Saturn.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/assets/generated/saturn-controller.png`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/assets/generated/saturn-controller.png. Usar skill/herramienta imagegen con referencia SEGA como dirección visual, adaptando a Saturn digital con seis botones/Start/hombros L/R y sin Mode ficticio. Si falta referencia esencial pedirla antes de fijar geometría. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] PNG transparente inspeccionado; no es fotografía Genesis mal etiquetada y muestra hombros correctos.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 37: Trazabilidad del arte generado

- **ID:** TASK-236
- **Depende de:** TASK-234, TASK-235
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Trazabilidad del arte generado.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/assets/generated/sega-saturn-prompts.json`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/assets/generated/sega-saturn-prompts.json. Registrar prompts exactos, herramienta, hashes de referencias y outputs Genesis/Saturn y criterios de representación. No crear arte Dreamcast ni atribuir marcas ajenas como propias. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] JSON válido y hashes cotejados con archivos finales.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 38: Iconos, splash y diagramas

- **ID:** TASK-237
- **Depende de:** TASK-236
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Iconos, splash y diagramas.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/tools/generate_console_assets.py`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/tools/generate_console_assets.py. Añadir SEGA/Saturn con ilustraciones nuevas; variantes icono/TV/DRC/editor centradas y hotspots según modo. Mantener estilos y salidas actuales, sin regenerar innecesariamente assets anteriores. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Script compila; dimensiones, centro, transparencia y relación de aspecto inspeccionados en cada salida.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 39: Targets, enlace y staging

- **ID:** TASK-238
- **Depende de:** TASK-203, TASK-204, TASK-216, TASK-225, TASK-228, TASK-237
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Targets, enlace y staging.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/CMakeLists.txt`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/CMakeLists.txt. Añadir retrou_sega_gx2/RetroSEGAU y retrou_saturn_gx2/RetroSaturnU. SEGA enlaza dos libs aisladas, Saturn solo Mercury y frontend compatible. Conectar scripts/parche Saturn, CHD auditado, assets y stage_apps con RPX/WUHB. No cargar RPL. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Link maps prueban separación de motores/licencias y sin duplicados; ocho pares solo cuando todos existan.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 40: Avisos íntegros de componentes

- **ID:** TASK-239
- **Depende de:** TASK-201, TASK-238
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Avisos íntegros de componentes.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/licenses/sega-saturn-components.txt`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/licenses/sega-saturn-components.txt. Conservar textos completos de todos los componentes nuevos realmente enlazados, agrupados con fuente/titulares/revisión: GPL, licencias no comerciales, compresión, Mercury/Seta/Yabause. No reformatear textos ni incluir firmware. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Inventario cubre link maps y fuentes distribuidas; textos cotejados byte a byte cuando sea posible.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 41: Índice público de licencias

- **ID:** TASK-240
- **Depende de:** TASK-239
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Índice público de licencias.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/LICENSES.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/LICENSES.md. Agregar motores/apps y rutas de avisos, condiciones por ejecutable y fuentes correspondientes. No relicenciar motores como MIT ni reintroducir solicitudes Sponsor/donaciones eliminadas. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Índice con referencias reales y coherente con auditoría; avisos previos conservados.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 42: Créditos de autores y adaptación

- **ID:** TASK-241
- **Depende de:** TASK-239
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Créditos de autores y adaptación.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/CREDITS.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/CREDITS.md. Atribuir Genesis/Pico/Yabause/Seta/Mercury y autores de revisiones verificadas, bibliotecas y asistencia IA. Diferenciar interfaz RetroU de motores upstream, sin inventar autorías. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Cotejo con avisos/revisiones; créditos anteriores preservados.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 43: Guía de ROMs, BIOS y cambio de motor

- **ID:** TASK-242
- **Depende de:** TASK-238, TASK-229
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Guía de ROMs, BIOS y cambio de motor.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/sega-saturn-usage.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/docs/sega-saturn-usage.md. Documentar rutas/extensiones efectivas, CUE/CHD/M3U/pistas, nombres/regiones de BIOS aportadas por usuario y rechazo de contenido mezclado con reescaneo. Explicar reinicio del juego, partidas/estados por motor, Saturn separado y límites reales; no prometer ZIP/multitap/estado inexistente. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Ejemplos SD concuerdan con scanner/runtime y no hay rutas externas ni BIOS comerciales incluidas.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 44: Suite de aceptación del usuario

- **ID:** TASK-243
- **Depende de:** TASK-242, TASK-209, TASK-219
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Suite de aceptación del usuario.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/sega-saturn-validation.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/docs/sega-saturn-validation.md. Desglosar IDs de PLAN.md con pasos/resultado esperado y campos separados Cemu/WUHB, Wii U/WUHB y Wii U/RPX. Incluir diez ciclos, treinta minutos audio, juegos 2D/3D/región/CDDA/alta resolución/multidisco, input, wrong_system y fallos de transición. Mantener regresión seis apps. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Cada ID tiene criterio/entorno; sin juegos descargados por agente ni hardware/FPS inventados.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 45: README con alcance real

- **ID:** TASK-244
- **Depende de:** TASK-242, TASK-240, TASK-241
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** README con alcance real.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/README.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/README.md. Agregar dos apps, motores/sistemas, distinción Saturn/Genesis, instalación y enlaces guía/suite. Mantener IA, licencias, rutas y C-BIOS incluida para MSX. Estado experimental y límites hasta evidencia; no publicar release. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Texto cotejado con capacidades y archivos reales; documentación válida MSX/FBNeo conservada.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 46: Instrucciones de build nativo

- **ID:** TASK-245
- **Depende de:** TASK-238
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Instrucciones de build nativo.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/README.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/README.md. Documentar comandos exactos de dos apps, aislamiento SEGA, revisión de cores, toolchain, logs/salidas/staging y naturaleza Saturn nativa. Mantener instrucciones de seis targets previos y excluir RetroArch/RPL. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Comandos contrastados con builds y rutas reales; dependencias nuevas visibles.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 47: Contexto de mantenimiento de la ronda

- **ID:** TASK-246
- **Depende de:** TASK-243, TASK-245
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Contexto de mantenimiento de la ronda.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/AGENTS.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/AGENTS.md. Agregar actualización fechada sin borrar historial: dos apps, dos cores SEGA, Saturn independiente, rutas/detección/transición, licencias y ramas. Registrar solo capacidades implementadas y evidencia real; regla de autorización se mantiene. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Consistente con implementación final/PENDIENTES; no aconseja enlazar motores de licencias incompatibles.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 48: Paquete local de ocho apps y fuentes

- **ID:** TASK-247
- **Depende de:** TASK-238, TASK-239, TASK-244
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Paquete local de ocho apps y fuentes.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/tools/package_release.py`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/tools/package_release.py. Extender APPS/ROM_DIRECTORIES/pins/fuentes transitivas/licencias y arte a SEGA/Saturn. Ocho pares completos o error explícito, nunca éxito parcial silencioso. Conservar C-BIOS integrada MSX y excluir juegos/BIOS originales. Versión local nueva, no reemplazar v0.2.0 ni publicar tags. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] ZIP/manifiesto/hash comparados con staging de dieciséis binarios, fuentes completas y raíces SD.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 49: Ejecutor de pruebas host

- **ID:** TASK-248
- **Depende de:** TASK-209, TASK-212, TASK-217, TASK-218, TASK-219, TASK-230
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Ejecutor de pruebas host.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/tests/run-host-tests.cmd`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/tests/run-host-tests.cmd. Añadir suites content_probe/core_api/controller_values/core_switch con fakes/fixtures host a las seis actuales. Compilar sin SDK usando contrato puro e inyección; propagar errores, sin operar Cemu ni instalar dependencias extras. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Todas las suites pasan y fallo inyectado devuelve código de error; seis suites anteriores preservadas.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 50: Evidencia del build y aislamiento

- **ID:** TASK-249
- **Depende de:** TASK-248, TASK-238, TASK-246
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Evidencia del build y aislamiento.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/build/sega-saturn-build-verification.json`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/build/sega-saturn-build-verification.json. Ejecutar suites y builds WUT de ocho apps, inspeccionar mapas para excluir motores ajenos, arte y logs; registrar toolchain/revisión/hashes/resultados en este recurso ignorado. Error vuelve a tarea correspondiente, no ocultarlo editando salidas. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] JSON con evidencia real y ocho pares verificados; no extrapola hardware/JIT/FPS.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 51: Verificación del paquete e instalación simulada

- **ID:** TASK-250
- **Depende de:** TASK-247, TASK-249
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Verificación del paquete e instalación simulada.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/native/build/sega-saturn-package-verification.json`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/native/build/sega-saturn-package-verification.json. Generar ZIP local y fuentes con versión nueva explícita; verificar CRC/hashes, dieciséis binarios, C-BIOS/ROM dirs/avisos/fuentes y ausencia de firmware/juegos. Extraer únicamente bajo native/build, no SD de Cemu ni usuario. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Extracción simulada coincide con guía y manifiesto; no contiene assets personales sin uso ni publicación remota.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 52: Resultados del usuario y pendientes canónicos

- **ID:** TASK-251
- **Depende de:** TASK-250, TASK-243
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Resultados del usuario y pendientes canónicos.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/PENDIENTES.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/PENDIENTES.md. Registrar respuestas explícitas del usuario por IDs/entorno/fecha/build; conservar resultados y pendientes MSX/FBNeo. Si falla dejar abierto y describir. Dreamcast en espera hasta cerrar condición completa, sin suponer que Cemu equivale a Wii U. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] ✅ solo con confirmación física explícita; ningún ID desaparece ni se completa por compilar.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---

### [ ] Tarea 53: Consolidación de la validación

- **ID:** TASK-252
- **Depende de:** TASK-251
- **Herramientas MCP / Skills:** `file_system, git`
- **Objetivo:** Consolidación de la validación.
- **Archivos / Recursos Afectados:**
  - `C:/proyectos/RetroU/docs/sega-saturn-validation.md`
- **Instrucción para el Worker Local:**
  > "Leer AGENTS.md, PLAN.md y docs/sega-saturn-contract.md en C:/proyectos/RetroU. Modificar solo C:/proyectos/RetroU/docs/sega-saturn-validation.md. Añadir evidencias del usuario: juegos/hashes/duración/entorno, fallos y IDs aún necesarios. No mezclar métricas upstream con RetroU; declarar condiciones Dreamcast satisfechas solo si también se cerró MSX/FBNeo. No iniciar Dreamcast ni publicar automáticamente. No ampliar alcance ni ejecutar la siguiente tarea. Informar bloqueo sin marcar éxito; imprimir [TASK_COMPLETE] solo tras verificar."
- **Verificación de Éxito:**
  - [ ] Informe reproduce evidencia y pendientes reales en todos los formatos, sin resultados inferidos.
  - [ ] Solo el archivo/recurso indicado cambia; build/diagnóstico bajo rutas ignoradas. No equivale a hardware OK.
- **Criterio de Parada:** Imprimir `[TASK_COMPLETE]` al finalizar.

---


## Validación vigente — 2026-12-03

El usuario descarta REL-4 y las pruebas RPX/Tiramisu. La suite física a preparar será solo WUHB/Aroma; esta decisión prevalece sobre los pasos anteriores que pedían validar ambos formatos. La compilación de RPX se conserva sin presentarla como aprobación de hardware.
