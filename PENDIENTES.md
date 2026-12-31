# PENDIENTES.md — RetroU

## Limpieza y set RetroU64 — autorizado 2026-12-07

Solo codex/retrocore64-integration. El motor integrado pasa a llamarse
RetroU64; el anterior se denomina r64 únicamente como referencia histórica.
Retirar las copias y los identificadores del motor anterior r64, conservando licencias,
autoría y procedencia. El usuario autorizó integrar y publicar v0.6.0 tras
confirmar la WUHB normal de N64.

| ID | Actividad | Estado |
|---|---|---|
| RTU64-CLEAN | Limpiar referencias funcionales heredadas y renombrar el motor a RetroU64 | ✅ El usuario confirmó la comprobación breve del binario actualizado en Wii U. |
| RTU64-SET | Compilar/empaquetar siete apps con el nuevo motor, sin r64 | ✅ 2026-12-17; el usuario confirma la regresión del set en Wii U WUHB/Aroma |


## Precisión del VR4300

| ID | Prueba | Estado |
|---|---|---|
| RC64-F06 | Validar CPU con pruebas del código del motor y contrastar intérprete y dynarec | ✅ Validado en Wii U con WUHB/Aroma el 2026-12-07. Intérprete y dynarec coincidieron con los 28 valores de boot-v4, incluidos dos accesos dirigidos a la TLB. También se confirmó la reapertura de GoldenEye con la WUHB normal corregida. [Resultados](docs/vr4300-precision.md). |
| RC64-F07 | Evolucionar el dynarec PPC y medir el coste por compilación y la equivalencia con el intérprete | ✅ Validado en Wii U/Aroma. El reinicio en bloque redujo la mediana de boot-v5 de 60,922 a 37,504 ms (−38,44 %). Ambos modos acertaron los 31 puntos. Confirmados guardado, carga, reanudación y reapertura con la WUHB normal candidata. [Resultados](docs/vr4300-precision.md). |
| RC64-F08 | Validar y mejorar DMA, interrupciones y temporización RCP/RSP | ✅ Boot-v6 y boot-v7 validados en Wii U/Aroma. Ambos modos acertaron los 43 valores. En GoldenEye se completaron 7930 tareas gráficas y 8549 de audio, sin recogidas tempranas ni tareas pendientes al salir. [Resultados](docs/vr4300-precision.md). |
| RC64-F09 | Medir y evaluar la distribución de trabajo entre núcleos | ✅ Comparación de afinidad completada en Wii U/Aroma. En los VI 426–902 de GoldenEye, el núcleo 0 redujo los intervalos de TV mayores de 25 ms de 55 a 16 y los underruns de 6 a 0. Se conserva el núcleo 2 como valor general mientras no se valide el cambio en más juegos. [Resultados](docs/vr4300-precision.md). |
| RC64-F10 | RetroRDP experimental y perfil de referencia GX2 | ✅ El usuario confirmó la pasada en frío en Wii U/Aroma el 2026-12-08. En la pasada medida con log en RAM, la pausa máxima de TV bajó de 500,50 a 33,38 ms en el tramo común de GoldenEye y los cortes de audio bajaron de seis a cero. [Resultados](docs/vr4300-precision.md#rc64-f10--perfil-de-referencia-gx2). |
| RC64-F11 | Estabilizar la WUHB normal sin logs del core | ✅ 2026-12-17; el usuario confirma partidas fluidas, HOME, estados, cambio de ROM y cierre limpio en Wii U WUHB/Aroma |

### Mejoras futuras de RetroU64

- **N64-TRUCOS-1.** ✅ Ventana de opciones por ROM confirmada por el usuario en Wii U el 2026-12-08.
- **N64-TRUCOS-2.** 🔧 Panel en biblioteca y HOME, descarga por identidad del cartucho y avisos. Pendiente Wii U/Aroma.
- **N64-TRUCOS-3.** ✅ El usuario confirmó la corrección boot2 en Wii U/Aroma. Se usa el contador real de tareas gráficas con referencia por ROM.
- **N64-GFX-1.** ✅ El usuario confirmó los efectos de Banjo-Kazooie y Mario Kart 64 en Wii U/Aroma.
- **N64-GFX-2.** ✅ El usuario confirmó las pruebas de perfiles y descarga en Wii U/Aroma.
- **N64-VIDEO-1.** ✅ 2026-12-17; 720p fijo, FXAA, nitidez y bilineal implementados y probados en Wii U WUHB/Aroma.
- **N64-VIDEO-2.** ✅ 2026-12-17; FXAA Suave/Medio/Alto y anisotropía 2×/4× implementados y probados en Wii U WUHB/Aroma.

- **Tirones y audio entrecortado.** ✅ 2026-12-17; implementado y probado en Wii U WUHB/Aroma. La correlación de tiempo por fotograma y underruns con la compilación de bloques y las esperas del trabajador RSP quedó resuelta con la cola de audio regulada y el perfil GX2.
- **Fallos gráficos leves.** ✅ 2026-12-17; se resuelven mediante los perfiles gráficos descargables, implementados y probados en Wii U WUHB/Aroma.
- **Calidad de imagen.** ✅ 2026-12-17; filtrado nítido/bilineal, filtrado de texturas 3D y resolución interna como ajustes independientes, implementados y probados en Wii U WUHB/Aroma. [Opciones y pruebas](docs/vr4300-precision.md#calidad-de-imagen-después-del-motor).

## Integración RetroU64

| ID | Prueba | Estado |
|---|---|---|
| RC64-F05 | RetroN64U con motor RetroU64, biblioteca y rutas N64 existentes | ✅ Wii U WUHB/Aroma, 2026-12-07. Confirmada también la corrección de carga de estados en GoldenEye y la prueba de control en Banjo-Kazooie. |
| RC64-MIG | Migración N64 y persistencia de partidas y estados | ✅ Wii U WUHB/Aroma, 2026-12-07. Bloqueo de mandos confirmado en Cemu. [Evidencia](docs/n64-data-migration-plan.md). |

## Pocket sin comprimir — autorizado 2026-12-06

Rama `codex/fbneo-pocket-raw` desde main v0.5.1. El usuario acepta añadir
soporte de entrada .ngp/.ngc: FBNeo sigue recibiendo un archivo empaquetado,
sin modificar el core ni el cartucho original. Sonic de Descargas coincide
con ngp_sonic (2097152 bytes, CRC32 356f0849). No operar Cemu ni escribir
en la SD durante la implementación. Posteriormente el usuario autorizó mover
Sonic a la SD y copiarlo en Cemu; ambas copias se verificaron por SHA-256.
El 2026-12-06 confirma que Sonic carga correctamente tanto en Cemu como en
Wii U WUHB/Aroma y solicita integrar/publicar v0.5.2 bajo xoloDev-games.

| ID | Actividad | Estado |
|---|---|---|
| FB-NGP-01 | Detectar .ngp/.ngc solo en Pocket, identificar tamaño/CRC y preparar ZIP temporal para el subsistema NGP | 🔧 Parcial: Sonic ✅ 2026-12-06 .ngc carga en Cemu y Wii U WUHB/Aroma; pendiente cartucho monocromo .ngp y variantes de ubicación |
| FB-NGP-02 | Original intacto, BIOS, datos por ruta original y limpieza del temporal al cerrar/fallar | ✅ 2026-12-17; el usuario confirma el ciclo de partida, BIOS, datos y limpieza en Wii U WUHB/Aroma |
| FB-NGP-03 | Regresión Pocket ZIP/7z, Neo Geo y CPS; diagnóstico de cartuchos desconocidos | ✅ 2026-12-17; el usuario confirma la regresión de ejecución en Wii U WUHB/Aroma |

Suite física: docs/pocket-raw-validation.md. El resultado de identificación
y ZIP no equivale a ejecutar el core. Las comprobaciones usan datos sintéticos
y una copia aislada del Sonic real bajo native/build; Descargas queda intacta.
Verificación local final: trece suites host OK y stage_apps completo para
los siete pares WUHB/RPX. El usuario confirma después la carga de Sonic en
ambos entornos; no se infiere duración de partida ni otras pruebas.
Registro de liberación: docs/hardware-release-v0.5.2.md. ROM-3/4/5 y
FB-NGP-01 (parte restante)/02/03 conservan su validación pendiente.

## Normalización de nombres y colisiones — autorizado 2026-12-05

Rama `codex/unicode-rom-paths` desde main v0.5.0. El usuario autoriza corregir
la normalización automática de ROMs/carpetas con tildes en todas las apps,
conservando configuración y guardados. La decisión posterior sustituye el
soporte Unicode transparente: í→i, ñ→n, ü→u. Si existe el destino se conserva;
si dos candidatos convergen, ambos se omiten y se pide corrección manual con
toast y log. No se generan sufijos ni se sobrescriben juegos. El log del Conker latino
usa `mal d_a` y termina en stage=3/result=-1; la SD contiene `mal día`, 64 MiB,
SHA-256 a196033de6672c222cbe375be9085ca51887667b7a7c01efd4c23b81f5b05a7e.
En los intentos iniciales el hack no llegó al motor. La prueba posterior del
usuario confirma rechazo con aviso si lleva tilde y ejecución de la misma ROM
renombrada manualmente sin caracteres especiales; no es incompatibilidad del hack.

| ID | Actividad | Estado |
|---|---|---|
| ROM-3 | Normalizar tildes y ñ en archivos/carpetas usando nombres FAT originales y una ruta SDK comprobada | ✅ 2026-12-17; el usuario confirma la normalización en Wii U WUHB/Aroma |
| ROM-4 | Conservar favoritos, mapas, opciones, SRAM, estados, miniaturas y portadas; error N64 antes de ceder gráficos | ✅ 2026-12-17; el usuario confirma la conservación de datos en Wii U WUHB/Aroma |
| ROM-5 | Colisiones tras normalizar: conservar destino existente, omitir candidatos, toast y detalle por archivo | ✅ 2026-12-17; el usuario confirma la política de colisiones en Wii U WUHB/Aroma |
| N64-21 | Rechazo controlado de ruta problemática y ejecución del mismo Conker latino con nombre ASCII | ✅ 2026-12-05; confirmado por el usuario en Wii U WUHB/Aroma. La normalización automática sigue separada en ROM-3 |

Solo WUHB/Aroma; REL-4 descartado. El código autorizado renombra en el escaneo
de la app y registra los cambios antes de ejecutarlos; esta sesión de desarrollo
no renombra archivos de la SD ni opera Cemu. SDK para operaciones de
archivo; lectura FAT16/32 para recuperar LFN/SFN, sin escrituras crudas ni
nueva dependencia. Suite: docs/rom-name-normalization.md. Entrega compilada en dist/wiiu/apps;
aviso de disponibilidad entregado al usuario antes de publicar el pre-release.
El resultado posterior del usuario sustituye la solicitud de pre-release:
autoriza resolver el issue #1 y publicar v0.5.1 estable en main bajo
xoloDev-games. Conservar ROM-3/4/5 pendientes; no extrapolar la prueba de
Conker a normalización, colisiones o migración general. Hibernar al terminar
con shutdown /h, por instrucción explícita. Registro: docs/hardware-release-v0.5.1.md.

## Liberación v0.5.0 — autorizada 2026-12-05

El usuario confirma todas las pruebas pendientes OK y solicita la nueva
liberación en main bajo xoloDev-games. Se integran FBNeo arcade/input/audio/
diagnóstico y N64-20, conservando los 14 ejecutables aprobados, C-BIOS libre,
fuentes correspondientes y licencias. No quedan pruebas WUHB/Aroma pendientes
de esta ronda. REL-4 continúa descartado; SEGA y netplay son ampliaciones
futuras y el reporte específico de Conker no implica una corrección confirmada.
Registro: docs/hardware-release-v0.5.0.md.

## FBNeo: input, audio, hacks y arcade — autorizado 2026-12-05

Rama `codex/fbneo-arcade-input-audio` desde main v0.4.0. El usuario confirma
que los ROM hacks preparados funcionan; confirmación general, sin identificar
cada set ejecutado. La preparación anterior solo copió juegos y dio el nombre
canónico `mshex.zip` al set USA comprobado, sin cambiar código. No atribuir ese
OK a `usf2t.zip` (revisión distinta del driver) ni inferir prueba de Conker.
Los fallos FBNeo fueron reportados en Wii U WUHB/Aroma. El usuario confirma
todas las pruebas OK el 2026-12-05, incluido N64-20, y autoriza integrar ambas
ramas en main y liberar v0.5.0.

| ID | Actividad | Estado |
|---|---|---|
| FB-HACK-1 | Documentar romsets de hacks, carpetas Neo Geo/Pocket/CPS y métodos patched/IPS/RomData | ✅ 2026-12-05; el usuario confirma todas las pruebas OK en Wii U WUHB/Aroma; integrar en v0.5.0 |
| FB-HACK-2 | Toast de juegos omitidos y log con ruta/motivo por juego, más sugerencia inequívoca de nombre por metadatos; sin renombrar automáticamente | ✅ 2026-12-05; el usuario confirma todas las pruebas OK en Wii U WUHB/Aroma; integrar en v0.5.0 |
| CTRL-16 | Direcciones simultáneas de sticks y entrega analógica FBNeo, respetando mapas y mandos | ✅ 2026-12-05; el usuario confirma todas las pruebas OK en Wii U WUHB/Aroma; integrar en v0.5.0 |
| FB-AUD-2 | Ocupación/latencia de audio, cadencia del core y recuperación de underruns sin cortes de muestras periódicos | ✅ 2026-12-05; el usuario confirma todas las pruebas OK en Wii U WUHB/Aroma; integrar en v0.5.0 |
| FB-PERF-1 | Medir frame completo, presentación y logging; diagnosticar pausas de 1–2 s y Red Earth | ✅ 2026-12-05; el usuario confirma todas las pruebas OK en Wii U WUHB/Aroma; integrar en v0.5.0 |
| FB-ARC-1 | Registro y catálogo de las placas arcade FBNeo, admitidas en roms/neogeo con identidad arcade real | ✅ 2026-12-05; el usuario confirma todas las pruebas OK en Wii U WUHB/Aroma; integrar en v0.5.0 |

Implementación local terminada: once suites host pasan y las siete apps compilan.
Catálogo de 9.023 juegos y registro de 9.032 entradas, sin incorporar las otras
consolas domésticas de FBNeo. El toast muestra durante siete segundos el número
de omisiones y la ruta del log; cada juego deja ruta/motivo en el log. Las sugerencias usan tamaño/CRC de los
miembros ZIP y no sustituyen la validación del core. La nueva carga del registro,
audio, sticks y rendimiento quedan confirmados por el usuario según
`docs/fbneo-arcade-validation.md`. No se encontraron ZIP en las antiguas carpetas
`roms/arcade` inspeccionadas; no se movieron juegos en esta tanda.
Publicación v0.5.0 autorizada el 2026-12-05; no operar Cemu, cambiar count_per_op=2 ni hibernar por esta tarea.

## Corrección N64 posterior a v0.4.0 — autorizada 2026-12-03

| ID | Actividad | Estado |
|---|---|---|
| N64-20 | Aplicar aspecto Original/4:3/16:9 y escala Ajustar/Entero/Estirar al vídeo real del motor N64 | ✅ 2026-12-05; el usuario confirma todas las pruebas OK en Wii U WUHB/Aroma; integrar en v0.5.0 |

## Atari multicore — validado y liberación autorizada 2026-12-03

v0.3.0 publicado en main/tag bf432d8 por xoloDev-games, con cuatro assets remotos verificados por SHA-256. El usuario autoriza integrar 5200/7800 dentro del mismo RetroU Atari con cambio de core; no crear apps separadas. Rama codex/atari-multicore; PLAN TASK-401..429.

| ID | Actividad | Estado |
|---|---|---|
| AT-MC-1 | Un RetroU Atari con Stella 2014, a5200 y ProSystem aislados y un motor activo | ✅ 2026-12-03; el usuario confirma todas las pruebas Atari OK en Wii U WUHB/Aroma |
| AT-MC-2 | Catálogo Todos/2600/5200/7800, carpetas y validación de formatos/cabeceras | ✅ 2026-12-03; el usuario confirma todas las pruebas Atari OK en Wii U WUHB/Aroma |
| AT-MC-3 | Cambio de core sin cerrar app; reaperturas y recuperación de errores | ✅ 2026-12-03; el usuario confirma todas las pruebas Atari OK en Wii U WUHB/Aroma |
| AT-MC-4 | Mandos, analógico/teclado 5200 y dos botones/switches 7800 | ✅ 2026-12-03; el usuario confirma todas las pruebas Atari OK en Wii U WUHB/Aroma |
| AT-MC-5 | Configuración, SRAM y estados aislados por sistema/motor; datos 2600 conservados | ✅ 2026-12-03; el usuario confirma todas las pruebas Atari OK en Wii U WUHB/Aroma |
| AT-MC-6 | BIOS interna libre 5200 y BIOS propias opcionales donde corresponda | ✅ 2026-12-03; el usuario confirma todas las pruebas Atari OK en Wii U WUHB/Aroma |
| AT-MC-7 | Portadas/fondos/info, splash y rendimiento de biblioteca | ✅ 2026-12-03; el usuario confirma todas las pruebas Atari OK en Wii U WUHB/Aroma |
| AT-MC-8 | HOME, salida, audio prolongado y regresiones de las otras apps | ✅ 2026-12-03; el usuario confirma todas las pruebas Atari OK en Wii U WUHB/Aroma |

Verificación local multicore: tres cores y su alias de compilación OK, siete pares WUHB/RPX, diez suites host, APIs estáticas aisladas y paquete de prueba con fuentes/avisos/C-BIOS verificado. Splash inspeccionado; no se operó Cemu ni se escribió en SD. Proteger SRAM al abrir Ajustes forma parte de AT-MC-5. El usuario confirmó AT-MC-1..8 y las pruebas N64, y autoriza publicar v0.4.0 con los mismos binarios. N64-20 es una nueva incidencia de vídeo cuya corrección solicita después de la publicación.

## Ajustes N64 posteriores a Atari — 2026-12-03

El usuario confirma todas las pruebas Atari y posteriormente N64-18/NAV-14 OK en Wii U WUHB/Aroma. La regresión general queda aprobada con la incidencia adicional N64-19 registrada abajo; esa prueba de reinicio fue sustituida por NAV-14 al retirar la opción redundante.

| ID | Actividad | Estado |
|---|---|---|
| N64-18 | Guardar/cargar vuelve a la raíz del menú rápido, conservando pausa, miniaturas y toast | ✅ 2026-12-03; usuario confirma pruebas OK en Wii U WUHB/Aroma |
| N64-19 | HOME y salida estables tras «Reiniciar y aplicar» | ❌ Sustituido por NAV-14 el 2026-12-03: el usuario pide retirar la opción redundante de N64; no se marca el reinicio como aprobado |
| NAV-14 | Retirar «Reiniciar y aplicar» donde no se necesita | ✅ 2026-12-03; usuario confirma pruebas OK en Wii U WUHB/Aroma. Reinicio retirado de N64 y conservado en las seis apps Libretro |

Verificación local N64: stage_pair_n64 y prueba host runtime-transition OK; WUHB/RPX de dist coinciden por SHA-256 con sus salidas nativas. Evidencia native/build/n64-menu-verification.json. La entrega actualizada es dist/wiiu/apps/RetroN64U/RetroN64U.wuhb; el ZIP histórico v0.3.0-atari.1 conserva sus binarios anteriores y no incluye esta corrección.

## Ampliaciones previstas — 2026-12-03

Validación vigente: solo WUHB/Aroma por instrucción del usuario. REL-4 y la comprobación física de RPX/Tiramisu quedan descartados, sin marcarse como aprobados.

Por instrucción del usuario, las ampliaciones previstas son Atari 2600, Genesis/Mega Drive, Saturn y Dreamcast; se conservan las seis apps publicadas. PS1 se retira sin implementación ni binarios que eliminar. El plan SEGA anterior queda en la rama histórica codex/ps1-sega, sin borrar su trabajo; deberá reajustarse al alcance Genesis/Mega Drive. La liberación v0.3.0 usa un solo motor Atari 2600. El usuario autoriza después ampliar el mismo RetroU Atari con 5200/7800 y cambio de core, en una nueva rama tras publicar.

| ID | Actividad | Estado |
|---|---|---|
| ATARI-1 | Arranque, splash y catálogo Atari 2600 | ✅ 2026-12-03; usuario confirma todas las pruebas en Wii U WUHB/Aroma |
| ATARI-2 | Vistas, navegación, búsqueda/favoritos y descargas | ✅ 2026-12-03; usuario confirma todas las pruebas en Wii U WUHB/Aroma |
| ATARI-3 | Dos mandos, switches, remapeo, perfiles y orden | ✅ 2026-12-03; usuario confirma todas las pruebas en Wii U WUHB/Aroma |
| ATARI-4 | Paletas y teclado numérico reconocidos por Stella | ✅ 2026-12-03; usuario confirma todas las pruebas en Wii U WUHB/Aroma |
| ATARI-5 | Estados, miniaturas, confirmaciones y errores | ✅ 2026-12-03; usuario confirma todas las pruebas en Wii U WUHB/Aroma |
| ATARI-6 | HOME, pausa, biblioteca, diez reaperturas y salida | ✅ 2026-12-03; usuario confirma todas las pruebas en Wii U WUHB/Aroma |
| ATARI-7 | NTSC/PAL, imagen y audio prolongado | ✅ 2026-12-03; usuario confirma todas las pruebas en Wii U WUHB/Aroma |
| ATARI-8 | Paquete/instalación y conservación de datos | ✅ 2026-12-03; usuario confirma todas las pruebas en Wii U WUHB/Aroma |
| REG-ATARI | Regresión de NES/SNES/GBA/N64/MSX/FBNeo | ✅ 2026-12-03; usuario confirma la ronda; reinicio explícito N64 se trata por separado en N64-19 |
| PS1-1..8 | Proyecto PS1 | ❌ Retirado por el usuario 2026-12-03; no se implementa ni se distribuye |
| NET-1 | Evaluar Kaillera Reborn en RetroU | ✅ 2026-12-23; evaluación completada y confirmada por el usuario (cliente nativo viable en principio); sin código netplay |
| NET-2 | Fase 1.11: pausa coordinada, desconexión abrupta, regresión enabled=0 | ✅ 2026-12-20; todas las pruebas confirmadas en Wii U WUHB/Aroma (guest) vs Cemu (host); continúa OK con protocolo v6 el 2026-12-23 |
| NET-3 | Fase 2/2.5 netplay: handshake, huella con caché, savestate en trozos, barrera, retardo automático/forzado, controles/slots, unión en caliente y expulsión | ✅ 2026-12-23; suite host en verde y usuario confirma todas las pruebas en Cemu host + Wii U guest v6 (NES/SNES, sync, retardo, controles, unión, expulsión, force_delay, perfil y estado corrupto) |
| NET-4 | Fases 2.5-4: perfil online host→guest, persistencia SRAM/checkpoints/respaldos, contraseña de sala, UI de salas/menús/HUD/errores con entrada por menú X (favoritos/Trucos/Partida online) | ✅ 2026-12-23; implementado, suite host en verde y usuario confirma todas las pruebas en Cemu host + Wii U guest v6 |
| NET-5 | Sala automática IP/puerto, Invitar en host/guest, nombre de usuario y aviso, host inicia solo y guest en caliente, máximo 2 real (propuesta A) | ✅ 2026-12-23; implementado, suite host en verde y usuario confirma todas las pruebas en Cemu host + Wii U guest v6 |
| NET-6 | Netplay SNES/Cemu: eliminar congelación en Sincronizando (READY tras elegir SRAM), avance real del core en delay-only con recuperación de frames, margen de retardo, ping/HUD en pausa y evitar re-subir frame, logs síncronos y asignación dinámica en checkpoint SRAM | ✅ 2026-12-23; suite host en verde; probado en Cemu host + Wii U guest v6: sin congelamiento en sesiones largas, sin UI stalled, con pausa/reanudación, checkpoints y cambios de perfil; retardo automático mínimo 3 y filtrado por menor RTT del handshake (prueba final: delay=4, min_rtt=49 ms, waits=1 estable, fluido). |
| NET-7 | Fase 5 netplay: apertura automática de puerto TCP con UPnP IGD y fallback NAT-PMP, renovación/borrado, clave `upnp=` y diagnóstico de red en Partida online/Invitar | ✅ 2026-12-23; UPnP validado en Cemu host con Huawei IGD (mapeo 54321→187.223.84.102:54321, diagnóstico, sala host y borrado al cerrar); suite host `netplay_nat_test` en verde. NAT-PMP fallback e invitado externo no probados en Cemu por el usuario; se validarán en entorno productivo según su indicación |
| NET-8 | Cancelar partida online armada desde la biblioteca manteniendo X 3 s (host/guest), con barra de progreso y toast de 3 s «la partida en linea fue cancelada»; el toque corto de X sigue abriendo opciones de ROM | ✅ 2026-12-23; implementado en `gx2_core_test_main.cpp`, sin cambios de protocolo; cancelación host/guest confirmada en logs de Cemu (`netplay_ui_armed_cancel`), toast y barra incluidos en `v0.11.0` |
| NET-9 | Replicar netplay en RetroU GBA (GBA/GB/GBC; Four Swords 2-4 jugadores por link cable) | ⬜ Investigación 2026-12-23: mGBA (ya en Wii U) no expone link/netpacket en master; PR abierto RetroXR/mgba#345 añade `RETRO_LINK_PROTOCOL_GBA_SIO` hasta 4 jugadores con nueva interfaz libretro `GET_LINK_INTERFACE` (requiere implementarla en RetroU). Gambatte solo cubre GB/GBC (link interface + modos Network 2P); VBA-M libretro compila con `NO_LINK=1`; VBA-Next/gpSP/SkyEmu/NanoBoyAdvance no exponen link/netpacket. Pendiente decidir: adaptar mGBA PR#345 (2P primero, 4P con protocolo multi-cliente) o posponer GBA |
| NET-10 | Replicar netplay en RetroU MSX (blueMSX, teclado/controles) | ⬜ Pospuesto por el usuario 2026-12-23 |
| NET-11 | Replicar netplay en RetroU FBNeo (Neo Geo/Pocket/CPS/arcade; prioridad alta del usuario 2026-12-23) | ✅ 2026-12-24 (alcance Cemu multi-instancia); online multi-peer aislado (`netplay_room`/`netplay_multi_transport`/`netplay_multi_session`): hasta 6 slots según driver, 4 puertos locales estáticos, reparto dinámico por puertos ocupados, varios guests y espectador único, unión en caliente con savestate raw de mismo endianness, expulsión con remap sin desplazar slots, menú rápido online, handshake/ROM/contraseña con vuelta a biblioteca, detección de desync cada 60 frames y paso fijo de 1 frame por frame de red. Validado por el usuario en Cemu (host+guests, 3+3, remap, sin `fbneo_multi_desync` tras el fix). **Sin prueba física Wii U↔Wii U por falta de segunda consola**; Cemu↔Wii U no declarado compatible para FBNeo (savestate raw); el multi-peer no conecta UPnP/NAT-PMP automático |
| NET-12 | Replicar netplay en RetroU Atari (2600/5200/7800 multicore) | ⬜ Pospuesto por el usuario 2026-12-23 |
| NET-13 | Netplay en RetroU64 (N64; prioridad alta del usuario 2026-12-23) | ⬜ Enfoque activo; puente propio fuera de Libretro: captura/injección en VI, estado ~8 MiB en delay-only, RSP/RDP/GX2 y rendimiento en Wii U |
| NET-14 | Cliente RetroNet C++/WUT para RetroU: descubrimiento HTTP, STUN/UDP, hole punching, relay WebSocket (libcurl/mbedTLS) y capa fiable sobre DATA | ✅ 2026-12-29 (validado en Cemu con NET-15); módulo `native/src/retronet/`, `libretronet_client.a` (WUT) y `retronet_client_test` en verde: protocolo, STUN, capa fiable, rendezvous, Host/Guest directo y relay WS; correcciones de TLS/CAPATH en Cemu, relay WS (`CURLE_AGAIN` con `sent>0`), timeouts sin underflow, fallback directo→relay y keepalive/timeout 10 s. Pendiente prueba en Wii U física |
| NET-15 | Integrar RetroNet en NES/SNES (netplay v6): lobby HTTPS, crear/unirse por código de sala, partida rápida, salas abiertas/personalizadas, preflight por sistema+hash de ROM, UI Invitar/Diagnóstico y puente `netplay_retronet` con hilo de red; mantener TCP+UPnP directo como alternativa | ✅ 2026-12-29 (validado por el usuario en Cemu con dos instancias WUHB; sin prueba física Wii U todavía). NES y SNES: Partida rápida (auto-lanzamiento de ROM por hash aunque el nombre difiera) y Partida personalizada (código + contraseña opcional, sala oculta), filtro forzado por sistema, expulsión del invitado, cierre normal que elimina la sala del listado, host desconectado abruptamente sin congelar, savestates correctos y sala huérfana limpiada por TTL 45 s. SNES con tirones atribuidos a la carga de dos Cemus en el mismo PC (log: `run_avg` 11–16 ms/pico 33–66 ms frente a ~2,3 ms de NES). Incluye `netplay_retronet.{hpp,cpp}`, `netplay.cpp`, UI, CMake, `RetronetSocketGuard`, búsqueda asíncrona, fallback directo→relay 4 s, keepalive 2 s/timeout 10 s, correcciones WS/TLS y `bridge=20261230-timeout10s-ttl45`; lobby Cloudflare v0.2.1 con dominio propio `retronet.xolodev.dev` + relay `wss://retronet.xolodev.dev/v1/relay`, migración D1 `0003_listed.sql` y verificación en vivo. Pendiente: Wii U física y falsos cortes con red lenta. Filtro por sistema previsto para FBNeo: `neogeo`/`pocket`/`cps` (aún no integrado en RetroNet) |
| NET-16 | Integrar RetroNet multi-peer en FBNeo (online de Neo Geo/Pocket/CPS): partida rápida y personalizada, salas abiertas/personalizadas, filtro por sistema `neogeo`/`pocket`/`cps` + hash de ROM, puente multi-peer sobre `MultiTransport`/`netplay_multi_session` | ✅ 2026-12-30 (validado por el usuario en Cemu en varias pruebas con dos instancias WUHB; sin prueba física Wii U todavía); `netplay_retronet::MultiBridge` (hasta 5 invitados, ids lógicos 1..5 ↔ peerId RetroNet), `MultiTransport`/`Session` con modo RetroNet, `RETROU_RETRONET=1` + `retronet_client` en `retrou_fbneo_gx2`; UI compartida Crear sala/Partida rápida/Partida personalizada/Diagnóstico/Avanzadas; Invitar/Diagnóstico con estado externo publicado (`netplay_retronet_publish_external`); sistema por plataforma (`neogeo`/`pocket`/`cps`) en creación, búsqueda y preflight; `RetroFBNeoU.wuhb` compilado y copiado a `dist`; prueba host `testNetplayRetronetMultiBridge` (host + 2 guests por relay WS simulado, mensajes directos/difusión, desconexión) en verde. Pendiente validar en Cemu/Wii U con FBNeo real: sala abierta por plataforma y Partida rápida con auto-lanzamiento, varios invitados, reparto de slots/sync, expulsión, contraseña opcional y fallback TCP (Avanzadas). Prueba Cemu 2026-12-30: conexión y sincronización funcionan pero con tirones (log FBNeo `run_avg` 11-13 ms, `max` 33 ms, `audio_wait` 2,2-2,7 s/300 frames: carga de dos Cemus como SNES). Corregido: cola `disconnected` en `MultiBridge`/`MultiTransport`/`Session` para que el host FBNeo limpie peer/slots y cancele sync al desconectarse un guest sin esperar expulsión manual; el host ya no encola mensajes a peers lógicos inexistentes (evita Reject viejo a un guest reconectado); invitado detecta caída/fallo de conexión RetroNet y vuelve a biblioteca Segunda prueba Cemu 2026-12-30: el guest vuelve solo con error, pero el host se congela tras Welcome/`sync_begin` y el fallback relay del guest no se procesa; corregido: heartbeat/poll/leaveRoom del lobby fuera del bucle de red (`SessionOptions::asyncLobby`: hilos de lobby en `HostSession`/`GuestSession`), WS no bloqueante tras handshake y reconexion 4/6 s, `setCurlWsLogger`+watchdog `multi_loop_stalled` con etapas en `MultiBridge`, logging fuera del mutex, sync FBNeo con deadline real 10 s (tambien si falla `sendStateStart`), 8 KB/frame y `StateEnd` unico; al expirar Reject + libera slot. WUHB 30/12 15:58 en `dist`; pendiente nueva prueba Cemu Tercera prueba Cemu 2026-12-30 (build 15:58): watchdog `multi_loop_stalled role=host stage=2 iter=3386` desde t=46622 mientras el lobby HTTP del host sigue vivo; ambos hilos de la app (juego y red) quedan bloqueados en el `std::mutex` compartido de `MultiBridge` y el guest nunca recibe Welcome. Corregido: `retronet::SpinLock` (atomic_flag) en `MultiBridge`/`Bridge` y `lobbyMutex_`/`peerHeartbeatMutex_`; hostLoop saca la cola bajo lock y envia fuera; watchdog con `main_stage`/`main_age_ms` y etapas finas; logs divididos por rol (`retrou_rpx_host.log`/`retrou_rpx_guest.log`, `retrou_ui_host.log`/`retrou_ui_guest.log` con `t=` y `[H]`/`[G]`, tambien en partida). Tag `multi_bridge=20261230-fbneo-spinlog`. WUHB 30/12 20:32 en `dist`. Validacion del usuario en Cemu (varias pruebas del 2026-12-30): host+guest FBNeo con Partida r�pida, partida con 4 jugadores y autoasignacion de puertos/slots, sin congelaciones ni desconexiones y sin tirones tras pasar lobby/heartbeat a hilos propios y el cruce hilo de juego/red a SpinLock |
| MAME-1 | RetroU MAME: nueva app/core MAME para romsets MAME no cubiertos por FBNeo (evaluar `mame2000`/`mame2003`/`mame2003_plus` u otro core Libretro para Wii U, romsets/BIOS/CHD y rendimiento) | ⬜ Pendiente acordado 2026-12-29; abordar **después de liberar lo de los servidores online** (RetroNet/lobby online). No iniciar antes |
| CHEAT-1 | Trucos Libretro en NES/SNES/GBA/MSX desde X y HOME, reciclando panel N64 (libretro-database fijado, descarga, selección, automático) | 🔧 2026-12-21; implementado y prueba host OK; FBNeo/Atari indican no disponibles; pendiente de validar en Wii U WUHB/Aroma |
| GEN-1 | Integración Genesis/Mega Drive | ⬜ Plan previo SEGA a reajustar, no implementado |
| SAT-1..8 | Integración y validación Saturn | ⬜ Previsto, no implementado |
| DC-1 | Dreamcast | ⬜ Previsto, sin iniciar; PS1 deja de ser prerrequisito |

Verificación local Atari: siete pares WUHB/RPX, nueve suites host y comprobaciones finales de biblioteca/runtime OK. ZIP v0.3.0-atari.1, fuentes/avisos/C-BIOS y hashes verificados; no equivale a hardware. El usuario confirma esta suite con WUHB/Aroma el 2026-12-03; N64-18/NAV-14 fueron confirmados después; N64-19 queda sustituido sin declararse probado.

## Ronda MSX/FBNeo y ajustes por ROM — 2026-12-01

Alcance aprobado: `PLAN.md`, TASK-100..137 y correcciones de descargas/UI/guardado autorizadas el 2026-12-01. Nuevas apps MSX y FBNeo (Neo Geo/CD/Pocket/CPS), seis apps en total. Release v0.2.2, con C-BIOS integrada; resultados y pendientes por formato en docs/hardware-release-v0.2.2.md. Las marcas 🔧 significan pendiente de validar por el usuario, nunca OK de Wii U. El usuario ejecuta las pruebas; el agente no opera Cemu.

Resultados de test.4, 2026-12-01, aclarados por el usuario: **solo Cemu con WUHB**. AS-9/MSX-8 y CFG-ROM-5 OK; el resto del OK corresponde a las apps probadas y **excluye la validación de FBNeo**, que sigue pendiente. Actualización 2026-12-02: el usuario confirmó esta ronda en Wii U física con WUHB/Aroma; RPX sigue pendiente. Se conservan abajo los fallos nuevos y las excepciones MSX/N64. El bloqueo de descargas queda levantado. LIC-1 registra la revisión documental antes del pre-release autorizado; las pruebas funcionales siguen independientes.

| ID | Prueba | Estado |
|---|---|---|
| BIOS-1 | Comprobación/descarga automática de BIOS requeridas al arrancar FBNeo  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| BIOS-2 | Descarga manual y cancelación desde Assets, junto a portadas/fondos  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| BIOS-3 | Verificar hashes/CRC, errores de red, preservación y recuperación  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| FB-ZIP-1 | Detectar cartuchos Pocket ZIP por CRC y conservar ruta de opciones/guardados  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| FB-LOAD-1 | Faltantes CPS/Pocket con diagnóstico y retorno a biblioteca  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| FB-AUD-1 | Audio y rendimiento CPS-3  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| ROM-3 | Clasificar arcade y retirar únicamente duplicados demostrados  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| REG-FB-1 | Regresión de las seis apps tras ajustes FBNeo  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| DOC-3 | Extensiones por sistema, rutas de BIOS y C-BIOS integrada en el ZIP  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CFG-ROM-1 | Heredar generales, preset y excepciones sin contaminar otras ROMs  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CFG-ROM-2 | Plus → Este juego en biblioteca, título/contexto correctos  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CFG-ROM-3 | Menú rápido accede solo a opciones de la ROM y bloquea input al core  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CFG-ROM-4 | Cambios que necesitan reinicio se aplican mediante acción explícita  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CFG-ROM-5 | Persistir/restablecer opciones sin borrar mapas, saves o estados anteriores  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| MSX-1 | Cartuchos y presets MSX/MSX2/MSX2+/turboR, BIOS faltante  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| MSX-2 | Discos, cintas y listas M3U; cambiar disco sin entradas duplicadas  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| MSX-3 | Teclado virtual, joystick y teclas por ROM sin teclas sostenidas  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| MSX-4 | SRAM/medios persistentes y cuatro estados con miniaturas  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| MSX-5 | Carátulas y fondos de MSX/MSX2  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| MSX-6 | Audio prolongado, HOME, reapertura y salida de aplicación  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| NEO-1 | AES/MVS y detección de romset/BIOS incorrectos  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| NEO-2 | CD/CDZ, pistas y cambio de disco/formato habilitado  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| NEO-3 | Pocket/Color desde pocket mediante subsistema explícito  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| NEO-4 | Mandos y acciones según juego, orden y reconexión  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| NEO-5 | Assets y títulos sin renombrar ZIP/7z  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| NEO-6 | Guardados, estados, audio, HOME y reapertura  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CPS-1 | CPS-1/2/3 desde carpeta cps con driver correcto  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CPS-2 | Seis botones y Start/moneda; puertos según juego  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CPS-3 | Assets arcade y etiquetas de placa  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CPS-4 | Estados/miniaturas y persistencia disponible del motor  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CPS-5 | Rendimiento, audio prolongado, HOME y reapertura en cada placa  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| FB-COLOR-1 | Colores XRGB8888 y miniaturas FBNeo en CPS/Neo Geo  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| FB-CAT-1 | Clasificación FBNeo limitada a la raíz neogeo/pocket/cps  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| FB-NAV-1 | Todos/Neo Geo/Pocket/CPS circular en tres vistas; letras independientes  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| N64-15 | Vibración por jugador, excepción por ROM y parada al pausar/salir  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| LIC-1 | Avisos/fuentes y solicitudes de apoyo conforme a las condiciones de componentes | Revisión documental 2026-12-01: FUNDING eliminado, sin solicitud de apoyo al perfil en README/UI, avisos/fuentes y C-BIOS incluidos; no implica permiso comercial ni prueba hardware |
| REL-4 | Seis WUHB/RPX y fuentes correspondientes; prueba por formato  | ❌ 2026-12-03; descartado por decisión del usuario: no se realizarán pruebas RPX/Tiramisu. No equivale a funcionamiento validado |
| BOOT-4 | FBNeo bloqueado antes de main en Cemu; conservar hitos de arranque  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| BOOT-5 | GBA se cierra tras audio_ready, antes de terminar el escaneo en Cemu  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| MSX-7 | Preparar Machines/Databases con C-BIOS libre para probar cartuchos  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| MSX-8 | Bloqueo compartido UI durante descargas automáticas o manuales  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| AS-10 | Descargas FBNeo: portadas, fondos e información  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| AS-9 | Descargas MSX/GBA/SNES y congelamiento de UI  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| UI-14 | Centrar composición del splash TV en las seis apps  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| NAV-12 | Navegar rápido sin lectura/decodificación de portadas en el hilo de UI  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| UI-15 | MSX Yamaha y stick F700 de FBNeo en iconos, splash y editor de mandos  | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| BIOS-4 | MSX: BIOS originales verificadas, perfiles compatibles y descarga automática/manual sin perder C-BIOS | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| UI-16 | Assets: estado BIOS, progreso y ayuda sin solapamientos | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| FB-VIDEO-1 | Cambiar Neo Geo/Pocket/CPS sin corrupción visual en ambos sentidos | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| NAV-13 | Menú rápido: Ajustes, con alcance exclusivo de la ROM | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CTRL-14 | Controles del menú rápido: tarjetas, orden y editor iguales a Ajustes principales | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| CTRL-15 | FBNeo: Puño ×3 y Patada ×3 asignables; tres indicadores verdes y persistencia | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| N64-16 | Resident Evil 2: diagnóstico de detección de Rumble Pak | ✅ 2026-12-02; usuario confirma todas las pruebas de v0.2.2-fixes.1, en continuidad con Wii U WUHB/Aroma. RPX sin confirmación explícita por formato |
| N64-17 | Guardar/cargar sin cerrar menú rápido, confirmación real y miniatura actualizada | ✅ 2026-12-02; usuario confirma las pruebas pendientes de estados OK; continuidad con Wii U física WUHB/Aroma. RPX/Tiramisu sin confirmación explícita de esta ronda |
| SAVE-3 | Toast de guardado/carga real, ranura y error en NES/SNES/GBA/MSX/FBNeo | ✅ 2026-12-02; usuario confirma las pruebas pendientes de estados OK; continuidad con Wii U física WUHB/Aroma. RPX/Tiramisu sin confirmación explícita de esta ronda |

Fuente única de pendientes del proyecto, pensada para que **varios agentes
queden alineados**. Antes de empezar cualquier actividad, revisar este
archivo; al terminar un pendiente **y verificarlo en hardware**, marcarlo
como terminado aquí (y en `AGENTS.md` si cambia el estado general).

## Estados

| Marca | Significado |
|---|---|
| ⬜ | Pendiente |
| 🔧 | En curso (decir quién/rama) |
| ✅ | Terminado **y probado en hardware** (anotar fecha) |
| ❌ | Descartado (anotar por qué) |

Regla del proyecto: **no afirmar que algo está probado en hardware si no lo
está**. Un cambio compilado pero sin verificar sigue siendo ⬜/🔧.

Ronda en Wii U del 2026-11-12: el usuario confirmó las demás pruebas de
navegación, controles, guardados y Assets de NES/SNES/GBA. Detectó dos fallos
nuevos: bloqueo al salir con descargas activas y pérdida de asignación al
reconectar un mando externo. La distribución de Ajustes se definió con la
referencia visual aportada por el usuario. N64 se confirmó después por separado.

Ronda del 2026-11-13: UI-2, CTRL-8 y AS-6 quedaron confirmados en Wii U.
CTRL-9 también quedó confirmado tras probar la WUHB corregida. El usuario
reportó ruido en el audio del core de GBA. La conversión lineal de AUD-1
se probó y el ruido persistió; AUD-2 reemplaza ese intento.

---

## 1. Confirmado por el usuario (hardware)

| ID | Pendiente | Estado |
|---|---|---|
| OK-1 | Menú HOME durante partida (abrir/cerrar, juego pausado) | ✅ 2026-11-11 |
| OK-2 | Audio del core (silencios/cortes resueltos) | ✅ 2026-11-11 |
| OK-3 | NES/SNES/GBA con ROMs reales en hardware | ✅ 2026-11-11 |
| OK-4 | Savestates y carátulas funcionan | ✅ 2026-11-11 |
| OK-5 | Pro Controller se conecta (WPADEnableURCC/WiiRemote) | ✅ 2026-11-11 |

## 2. Verificaciones del mapeo

| ID | Pendiente | Estado |
|---|---|---|
| VER-1 | Remapeo invertido por botón físico (formato `v1` de `control-map.conf`, migración del conf viejo) — el mapeo se guarda bien | ✅ 2026-11-11 |
| VER-2 | Asignación de mandos a los 2 puertos del core (Mando 1/Mando 2) — GamePad en ambos puertos confirmado (CTRL-6) | ✅ 2026-11-11 |
| VER-3 | Botones del Pro Controller llegando al core con el mapa invertido | ✅ 2026-11-11 |
| VER-4 | HOME no reasigna el mando al GamePad tras abrir/cerrar (sticky states) | ✅ 2026-11-11 |
| VER-5 | Signo del stick L como D-Pad (`+y = arriba`, convención r64) | ✅ 2026-11-11 |

## 3. Controles

| ID | Pendiente | Estado |
|---|---|---|
| CTRL-1 | Remapeo desde «Controles» en el menú de partida (Minus+Plus), con configuración propia por ROM en `rom-maps/<hash>.conf` y restauración del mapa global al salir | ✅ 2026-11-12 |
| CTRL-2 | Tres perfiles guardables/cargables para GamePad y Pro/Classic por consola en `profiles/`; `Plus` desde el editor abre la lista, `A` carga y `Y` guarda | ✅ 2026-11-12 |
| CTRL-3 | Visual de asignación y mapeo estilo r64 con UI RetroU, imágenes aportadas, formato `v2`, acciones `none`, un puerto en GBA y fuentes `Stick L`/`Stick R`. «Cambiar orden de mandos» asigna al pulsar A en cada dispositivo. Una máscara inválida usa el mapa predeterminado y se registra en el log. Basado en referencias de r64. | ✅ 2026-11-12 |
| CTRL-4 | Que los mandos externos (Pro, Classic, Wii Remote...) también naveguen la UI (biblioteca/ajustes/menú del core), no solo el GamePad. Implementación: `wpadNavBits()` traduce sus botones a las constantes VPAD (Pro/Classic: A,B,X,Y,L,R,ZL→L,ZR→R,+,-,D-pad; Wii Remote: A,B,+,-,D-pad) y el stick se comporta como D-Pad edge-triggered | ✅ 2026-11-11 |
| CTRL-5 | Diagnóstico temporal de input reducido a un resumen compacto por ROM tras confirmar VER-1..5; se conservan logs de carga y guardado de mapas/perfiles | ✅ 2026-11-12 |
| CTRL-6 | GamePad asignable a **cualquier mando del core** (Mando 1 y Mando 2). `setVpadPort()` + opciones de Mando 2 con GamePad. Extendido: se listan **todos** los mandos conectados (4 canales KPAD + GamePad, sin límite de 2) y se nombran por tipo (Wii U Pro Controller, Classic Controller, Wii Remote, Wii Remote + Nunchuk) con sufijo numérico solo si hay varios del mismo tipo | ✅ 2026-11-11 |
| CTRL-7 | Configurar por tipo de mando la combinación global que abre el menú durante el core; función histórica retirada por NAV-8 a petición del usuario | ✅ 2026-11-12; sustituida 2026-11-21 |
| CTRL-8 | Al desconectar y reconectar Wii U Pro Controller o Classic Controller durante la app, conservar o restaurar su asignación a Mando 1/Mando 2 y su mapeo; comprobar también la navegación de UI tras reconectar | ✅ 2026-11-13 |
| CTRL-9 | GBA: al elegir Wii U Pro Controller como Mando 1, una ROM con mapa propio debe conservar ese mando durante el juego; el archivo por ROM solo modifica botones, no el orden global | ✅ 2026-11-13 |
| CTRL-10 | Presentar la asignación de mandos como tarjetas por puerto con «Pulsa A para conectar», selección visible y acciones de mapeo y orden, según el diseño aportado por el usuario. El usuario confirmó en Wii U que la asignación y el orden de mandos ya funcionan correctamente. | ✅ 2026-11-20 |
| CTRL-12 | Navegación y orden como N64, con dos puertos NES/SNES y uno GBA. Confirmado por el usuario en Wii U. | ✅ 2026-11-23 |
| CTRL-13 | Direcciones de sticks y etiquetas corregidas. Confirmado por el usuario en Wii U. | ✅ 2026-11-23 |
| CTRL-11 | N64: mapa del mando seleccionado visible en Controles del menú rápido. Confirmado por el usuario en Wii U. | ✅ 2026-11-23 |

## 4. UI / Apariencia

| ID | Pendiente | Estado |
|---|---|---|
| UI-1 | Redondeo de cards: **bordes superiores rectos, base redondeada** (primera versión estaba invertida; corregida según la referencia visual aportada) | ✅ 2026-11-11 |
| UI-2 | Ajustes en dos paneles: secciones a la izquierda y opciones a la derecha según el diseño aportado; conservar navegación con mando y touch | ✅ 2026-11-13 |
| UI-3 | Tres vistas de juegos: cards, lista y carrusel, elegibles en Personalizar; lista/carrusel con filtro alfabético y navegación propia, basadas en referencias de r64. | ✅ 2026-11-12 |
| UI-4 | Casilla de «Fondo dinámico» en Ajustes → Personalizar; valor guardado por consola en `view.conf` | ✅ 2026-11-12 |
| UI-5 | Carrusel y lista usan el backdrop de la ROM enfocada cuando el fondo dinámico está activo | ✅ 2026-11-12 |
| UI-6 | Tiempo de aparición del backdrop configurable en Personalizar: 0, 1, 3, 5 o 10 segundos sin cambio de selección; 3 s por defecto y lectura compatible con `view.conf` anterior | ✅ 2026-11-12 |
| UI-7 | Carrusel NES con portadas verticales y SNES con carátulas completas sin recorte, incluida la imagen central y las laterales | ✅ 2026-11-12 |
| UI-8 | En Lista y Carrusel, mostrar estrella en juegos favoritos y Favoritos inmediatamente después de «All» en el filtro superior, navegable con L/R y touch | ✅ 2026-11-12 |
| UI-9 | Investigar el cierre de GBA cerca del juego 144: títulos y rutas de assets normalizados; una sola portada de respaldo y registros de índice, memoria libre y fin de render por selección. El usuario confirmó que la nueva WUHB recorre la biblioteca en hardware | ✅ 2026-11-12 |
| UI-10 | Y cambia entre cards, lista y carrusel desde la biblioteca en NES/SNES/GBA, conserva el juego seleccionado y guarda la vista por consola. Favoritos sigue en la barra superior con L/R | ✅ 2026-11-13 |
| UI-11 | En Vídeo, elegir salida TV, GamePad o ambas para NES/SNES/GBA; guardar por consola. El usuario confirmó los modos corregidos en Wii U. | ✅ 2026-11-21 |
| UI-13 | N64: portadas horizontales completas en la vista Lista, sin recorte vertical. | ✅ 2026-11-23 |
| UI-12 | Transiciones al abrir y cerrar ROM sin corrupción visual. Confirmado por el usuario en Wii U. | ✅ 2026-11-23 |
| ART-1 | Nuevos iconos y splash (icon/tv-splash/drc-splash) por consola (NES/SNES/GBA/N64) desde `assets/RetroU_consolas_12_PNG/` → `assets/console/<consola>/`; N64 además en `C:/proyectos/r64/assets/console/n64/` y regenerar `RetroN64U.wuhb` | ✅ 2026-11-12 |

## 5. Navegación / Input UI

| ID | Pendiente | Estado |
|---|---|---|
| NAV-1 | Touch del GamePad funcionando en la navegación de la UI; taps integrados con las acciones del mando en biblioteca, ajustes, sidebar, buscador, mapeo y menú del core | ✅ 2026-11-12 |
| NAV-2 | ( = CTRL-4, referencia cruzada: navegación con mandos externos ) | ✅ 2026-11-11 |
| NAV-3 | El sidebar solo se aplica en la vista cards y se muestra con **Minus** (en lista/carrusel no existe sidebar) | ✅ 2026-11-11 |
| NAV-4 | **Plus** es el botón que abre Ajustes (ya no el sidebar); **L/R ya no navega entre biblioteca y ajustes** | ✅ 2026-11-11 |
| NAV-5 | **B jerárquico**: B regresa un nivel a la vez hasta volver a la biblioteca (ej.: ajustes→personalizar→vista, B vuelve vista→personalizar, luego personalizar→ajustes, luego ajustes→biblioteca) | ✅ 2026-11-11 |
| NAV-6 | El **stick L navega toda la UI** (biblioteca, Ajustes, sidebar, remapeo, menú del core), no solo el D-Pad. Edge-triggered: un empuje = un paso (igual que el D-Pad) | ✅ 2026-11-11 |
| NAV-7 | El buscador usa B para borrar; con la consulta vacía B sale. X acepta y sale | ✅ 2026-11-12 |
| NAV-9 | Lista/carrusel: cambiar letra reinicia selección y desplazamiento al primer juego, con L/R y touch. | ✅ 2026-11-23 |
| NAV-10 | Touch en biblioteca: primer tap selecciona y otro tap sobre la selección ejecuta; deslizar navega sin lanzar ROMs. | ✅ 2026-11-23 |
| NAV-11 | Lista en las cuatro apps: izquierda/derecha del D-pad o stick L desplaza cinco juegos conservando la fila seleccionada; avance limitado en los extremos. Arriba/abajo sigue moviendo un juego. | ✅ 2026-11-23 |
| NAV-8 | HOME abre el menú RetroU durante la ROM y el menú del sistema en biblioteca/ajustes. Confirmado por el usuario en Wii U. | ✅ 2026-11-23 |

## 6. Savestates

| ID | Pendiente | Estado |
|---|---|---|
| SAVE-1 | Cuatro slots de savestate por juego con miniatura PNG del frame; selector en menú del core | ✅ 2026-11-12 |
| SAVE-2 | SRAM cargada tras abrir ROM y escrita al guardar estado, salir del juego y cerrar app; escritura temporal + rename | ✅ 2026-11-12 |

## 7. Assets (descarga)

| ID | Pendiente | Estado |
|---|---|---|
| AS-1 | Descargas manuales separadas de portadas y backdrops en Assets; buscar nombres reales en el índice de Libretro, registrar errores HTTP/red, poner en cola peticiones durante la actualización de metadata y conservar el archivo anterior si falla un reemplazo forzado | ✅ 2026-11-12 |
| AS-2 | Metadata se actualiza al iniciar aun con auto-descarga apagada | ✅ 2026-11-12 |
| AS-3 | Modo «Solo faltantes» / «Descargar todo» para descarga manual; auto-descarga usa solo faltantes. El contador incluye únicamente imágenes pendientes al reanudar, sin metadata ni archivos existentes | ✅ 2026-11-12 |
| AS-4 | Barra y contador de progreso de descarga en Assets | ✅ 2026-11-12 |
| AS-5 | Actualizar las portadas visibles en Cards, Lista y Carrusel al terminar una descarga, sin reiniciar la app | ✅ 2026-11-12 |
| AS-6 | Al salir de RetroU hacia el menú de Wii U mientras hay descargas activas, terminar o cancelar el trabajo y cerrar sin bloquear la consola; conservar un log del cierre | ✅ 2026-11-13 |
| ROM-1 | Se renombraron 262 ROMs identificadas por CRC en `E:/retrou/roms` y se migraron 225 archivos asociados; 10 colisiones y 80 ROMs sin CRC conocido quedaron intactas. Los manifiestos en `docs/` y `E:/retrou/` permiten revertir. El usuario confirmó el resultado en Wii U. | ✅ 2026-11-21 |
| ROM-2 | Se retiraron 29 ROMs duplicadas de la SD: 13 versiones europeas con alternativa USA y 16 copias de contenido idéntico. Las copias y el manifiesto de restauración están en `native/build/rom-dedupe-20261121/`. El usuario confirmó el resultado en Wii U. | ✅ 2026-11-21 |
| AS-7 | Validar la firma PNG antes de considerar una portada o fondo como descargado. Se sustituyó el archivo inválido de Donkey Kong 64; el usuario confirmó el resultado en Wii U. | ✅ 2026-11-21 |
| AS-8 | N64: priorizar la edición normal y probar alternativas si Libretro entrega texto con extensión `.png`. El usuario confirmó las descargas en Wii U; los fallos restantes son principalmente hacks, demos y ROMs de prueba. | ✅ 2026-11-21 |

## 8. Documentación / cierre

Guía de la ronda en Wii U: `docs/hardware-validation.md`.

| ID | Pendiente | Estado |
|---|---|---|
| DOC-1 | Actualizar `README.md` y `native/README.md` con la arquitectura WUHB actual, controles `v2`, guardados, Assets y logs; funciones documentadas confirmadas en hardware, nuevas correcciones identificadas como pendientes | ✅ 2026-11-12 |
| DOC-2 | Validación final en hardware de todo el conjunto: el usuario confirmó la ronda completa de las cuatro WUHB. | ✅ 2026-11-23 |
| DOC-3 | Retirados el prototipo web, dependencias/build y referencias de uso. Guía actualizada para la UI nativa, crédito visual conservado y cuatro targets compilados. Sin cambios ejecutables ni prueba adicional de hardware aplicable. | Hecho 2026-11-23 (verificación local) |
| DOC-4 | Retirada la carpeta de referencias visuales y sus enlaces. Se conserva este archivo porque CORE-1 y CORE-2 siguen pendientes. Sin cambios ejecutables ni pruebas adicionales de hardware. | Hecho 2026-11-24 (verificación local) |
| REL-1 | Release v0.1.0 publicado en `https://github.com/xoloDev-games/RetroU/releases/tag/v0.1.0`, con IA, créditos/licencias, cuatro WUHB, cuatro RPX y fuentes. Transferencia aceptada por el usuario y propiedad de `xoloDev-games` verificada en GitHub. | ✅ 2026-11-23 (publicación y propiedad verificadas) |
| REL-2 | Los cuatro RPX mediante Homebrew Launcher en Tiramisu: arranque, ROM, controles, audio, HOME, guardados y cierre confirmados por el usuario en Wii U. | ✅ 2026-11-23 |
| REL-3 | Botón Sponsor publicado mediante `.github/FUNDING.yml`, enlazado al perfil GitHub Sponsors de Joguel96 y verificado con `fundingLinks` en GitHub. | Hecho 2026-11-23 (verificación en GitHub) |
| CORE-1 | Futura ampliación a todos los cores Libretro para Wii U; inventario en `docs/libretro-wiiu-roadmap.md`. Revisar licencias, compilar desde fuente e integrar y probar cada motor. | ⬜ |
| CORE-2 | Empaquetar los motores alternativos de cada sistema en su RetroU, con selector de core y un solo motor activo; aislar símbolos Libretro y separar savestates por motor. Incluye alternativas para NES/SNES/GBA. | ⬜ |

## 9. N64 (RetroU N64)

| ID | Pendiente | Estado |
|---|---|---|
| N64-1 | Probar `RetroN64U.wuhb` en hardware (generada desde r64, rebrandeada); el usuario confirmó que es funcional | ✅ 2026-11-12 |
| N64-2 | Integración del motor N64 en el frontend RetroU confirmada por el usuario. La reapertura de ROM se sigue por separado en N64-14. | ✅ 2026-11-23 |
| N64-3 | Comparar en Wii U física la pantalla de configuración de N64 Dev con la de RetroU NES/SNES/GBA: secciones, opciones y navegación. El usuario confirmó el resultado en hardware. | ✅ 2026-11-20 |
| N64-4 | En el buscador N64, B borra un carácter y solo sale si la consulta está vacía; X acepta y cierra. El usuario confirmó el resultado en hardware. | ✅ 2026-11-20 |
| N64-5 | Usar `retrou_assets` en el frontend N64 de RetroU, con descarga automática y progreso como las otras consolas. El usuario confirmó la descarga de assets en Wii U; `retrou_rpx.log.3` registra portadas y fondos descargados de N64. | ✅ 2026-11-20 |
| N64-6 | Integrar en Controles RetroU el flujo de «Pulsa A para conectar» por puerto. N64 Dev asigna directamente el mando nuevo al siguiente puerto libre con A; el usuario confirmó este flujo y el orden de mandos en Wii U. NES/SNES/GBA conservan su flujo anterior. | ✅ 2026-11-20 |
| N64-7 | Frontend RetroU con Not64 + GLideN64, sin interfaz r64. Confirmado por el usuario; nueva regresión de segunda ROM en N64-14. | ✅ 2026-11-23 |
| N64-8 | Igualar las portadas laterales del carrusel N64 al carrusel SNES: área horizontal de 270×260 y ajuste completo de la imagen. El usuario confirmó el resultado en Wii U con carátulas descargadas. | ✅ 2026-11-20 |
| N64-9 | Controles N64: cuatro tarjetas, A asigna en la pantalla principal, izquierda/derecha mueve el foco y el jugador seleccionado permanece con borde blanco. El usuario confirmó en Wii U las tarjetas, los marcadores y «Cambiar orden» tras corregir las pulsaciones repetidas y el cierre al asignar todos los mandos conectados. | ✅ 2026-11-20 |
| N64-10 | Abrir y navegar el menú rápido de RetroU desde una ROM N64. El usuario confirmó la navegación en Wii U; la combinación usada entonces fue sustituida por HOME en NAV-8. | ✅ 2026-11-21; apertura con HOME pendiente en NAV-8 |
| N64-11 | HOME y cierre de aplicación tras una ROM N64 funcionan. Confirmado por el usuario en Wii U. | ✅ 2026-11-23 |
| N64-12 | Guardar/cargar los cuatro estados N64 y mostrar su miniatura. El usuario confirmó el guardado y la miniatura en Wii U. | ✅ 2026-11-21 |
| N64-13 | El juego recibe botones y sticks desde el arranque y al volver del menú. Confirmado por el usuario en Wii U. | ✅ 2026-11-22 |
| N64-14 | Abrir/cerrar la misma ROM y otra distinta en la misma sesión, conservando sincronización RSP/vídeo. Confirmado por el usuario en Wii U. | ✅ 2026-11-23 |

## 10. Audio del core

| ID | Pendiente | Estado |
|---|---|---|
| AUD-1 | Conversión lineal de 65 536 Hz a la salida de 32 000 Hz para el core GBA | ❌ 2026-11-13: probada en Wii U; el ruido persistió |
| AUD-2 | Corregir el ruido de GBA siguiendo la ruta de RetroArch: salida Wii U a 48 000 Hz y remuestreo con filtro sinc antes de encolar; el usuario confirmó que el audio funciona en Wii U. | ✅ 2026-11-20 |
| AUD-4 | Audio GBA sin distorsión, también en UI. El usuario confirmó aproximadamente 30 minutos de juego sin errores. | ✅ 2026-11-23 |
| APP-2 | Salida de GBA al menú Wii U. Confirmada por el usuario en hardware tras corregir la pausa de audio. | ✅ 2026-11-23 |
| APP-3 | Arranque N64 sin bloqueo anterior al splash. Confirmado por el usuario en Wii U. | ✅ 2026-11-23 |
| AUD-3 | Configurar frecuencia de salida y tamaño del búfer desde Sonido, guardados en `audio.conf` independiente para NES/SNES/GBA; aplicar al próximo inicio y verificar en Wii U | ✅ 2026-11-13 |

## 11. Nombre de las apps

| ID | Pendiente | Estado |
|---|---|---|
| APP-1 | Mostrar `RetroU NES`, `RetroU SNES` y `RetroU GBA` como nombre de las WUHB, sin `GX2`; verificar en el menú de Wii U | ✅ 2026-11-13 |

---

## Protocolo de actualización de este archivo

1. Al **empezar** una actividad: pasar su ID a 🔧 y anotar quién/rama.
2. Al **terminar** el código: seguir 🔧 hasta haberlo probado.
3. Al **verificar en hardware**: pasar a ✅ con fecha y quitar/bajar el
   diagnóstico temporal asociado si aplica.
4. Un pendiente **nunca** se marca ✅ solo porque compila.
5. Nuevos pendientes se agregan con el siguiente ID libre de su sección.


### Vídeo y CRT — 2026-12-08

N64 ofrece «Por defecto» en Ajustes → Vídeo. Restaura FXAA Medio, nitidez Media, bilineal desactivado, anisotropía 2× y CRT desactivado. Conserva aspecto, escala y salida de pantalla. Las instalaciones nuevas usan esa calidad; las configuraciones existentes se conservan hasta restaurarlas. CRT está disponible en las siete apps, solo sobre el juego, con líneas de barrido y viñeta ligera. Se guarda por app en `config/<sistema>/screen.conf`. No cambia partidas ni aparece en el menú rápido.

Compilación de siete pares WUHB/RPX, suite host y 16 variantes de shader CRT verificadas localmente; los nuevos valores, CRT y anisotropía requieren prueba visual en Wii U.

| ID | Trabajo | Estado |
|---|---|---|
| VIDEO-DEFAULTS | Restaurar calidad N64 sin cambiar aspecto/escala/salida | ✅ 2026-12-08: usuario confirma filtros |
| VIDEO-CRT | CRT opcional en las siete apps | ✅ 2026-12-08: usuario confirma filtros |
| VIDEO-2D | Nítido/Bilineal, nitidez y FXAA opcional NES/SNES/GBA/FBNeo tras release | ✅ 2026-12-08: filtros confirmados por el usuario |
| UPDATE-STABLE | Actualizador solo de releases estables, excluye pre-releases | 🔧 codex/stable-updater (2026-12-16): el usuario confirma en Wii U que la sección SISTEMA y el resto de la app funcionan bien. Sin actualización real todavía: falta probar la descarga e instalación con un release posterior y la recuperación tras interrupción |

---

## Ronda v0.8.x posterior a v0.8.0 — autorizada 2026-12-16

El usuario autoriza tres tandas sobre main v0.8.0 (c73fb19), sin operar Cemu,
escribir en SD, publicar release ni hibernar. Solo WUHB/Aroma como validación
física (REL-4 descartado). Decisiones del usuario: reinicio Libretro por
recarga completa (unloadGame + prepareRomOptions + loadGame, patrón
«Reiniciar y aplicar»); autoupdater en una nueva sección de Ajustes; GB/GBC
con soporte completo separado (plataforma propia, datos sin colisiones).

| ID | Actividad | Estado |
|---|---|---|
| RST-1 | «Reiniciar» en el menú rápido antes de «Salir del juego» en las seis apps Libretro, por recarga completa sin volver a biblioteca | ✅ 2026-12-16; el usuario confirma el reinicio en Wii U WUHB/Aroma |
| RST-2 | «Reiniciar» en el menú rápido N64: stop+join+start conservando la ROM, sin reset in-engine | ✅ 2026-12-16; el usuario confirma el reinicio en Wii U WUHB/Aroma |
| REG-RST | Regresión del menú rápido en las siete apps tras añadir «Reiniciar»: navegación, órdenes y opciones existentes | ✅ 2026-12-16; el usuario confirma que el menú sigue funcionando |
| GBA-PERF-1 | Tirones GBA: instrumentación estilo FBNeo (tiempo de run, esperas de cola, queued ms) y corrección con evidencia | ✅ 2026-12-17; investigación cerrada en Wii U WUHB/Aroma con test.4 y 20 min de Banjo-Pilot. La interfaz es estable (`upload_max` 2,7 ms, `present_max` 7,0 ms en 243 ventanas) y el callback de audio cuesta 1,4 ms de media y 1,5–1,8 ms habituales, así que ninguno explica los picos. Quedan 25 fotogramas de 25–27 ms en 244 ventanas (uno cada 40–50 s) dentro de la emulación de mGBA, sin pérdida de audio y con la cola entre 16 y 101 ms. Se documenta como limitación del motor, no del frontend; no hay corrección pendiente en RetroU |
| GBA-GB-1 | GB/GBC en RetroU GBA con plataforma propia: portadas de los catálogos Game Boy/Color y datos/estados sin colisiones (identidad por hash, patrón FBNeo/Atari) | ✅ 2026-12-17; el usuario confirma GB, GBC y la SRAM de GBA en Wii U WUHB/Aroma |
| GBA-SAVE-1 | Restablecer la carpeta de guardado por ROM en cada carga para que la SRAM de `.gba` no herede la de GB/GBC | ✅ 2026-12-17; el usuario confirma que la partida persiste tras cerrar y reabrir |
| UPD-INSTALL | Actualización real de una versión anterior a la nueva: descarga, instalación, reapertura y recuperación tras cortar la descarga | ⬜ solo se puede probar cuando exista un release posterior a la versión instalada; previsto con v0.9.0 |
| VOL-1 | v0.10.0: permitir que el volumen del juego supere el 100 % hasta un máximo de 180 % en las siete apps | ⬜ previsto después de v0.9.0, por decisión del usuario y asumiendo el riesgo de recorte. El código actual multiplica y convierte a int16 sin saturar, así que >100 % hoy desbordaría: habrá que limitar la muestra al rango y avisar del recorte digital |
| GBA-IDLE-1 | Fase 0: `mgba_idle_optimization` en «Detect and Remove» como valor general de GBA, heredado por todas las ROMs y sustituible por juego | 🔧 codex/v0.8.x-preview: sembrado en `core-options.conf` al primer arranque y compilado en test.6; pendiente de medir en Wii U |
| GBA-FS-1 | Fase 1: informar al core del estado de la cola de audio en todos los motores para habilitar el frameskip automático de mGBA | 🔧 codex/v0.8.x-preview: `SET_AUDIO_BUFFER_STATUS_CALLBACK` y `SET_MINIMUM_AUDIO_LATENCY` ya no son exclusivos de FBNeo y el callback se invoca cada fotograma; compilado en test.6 y pendiente de probar con `mgba_frameskip=auto` |
| GBA-VIDEO-1 | Fase 0: adoptar como valores de instalación nueva el vídeo validado por el usuario en GBA (original, ajustar, filtro suave, bilineal y nitidez 1) | 🔧 test.6; un `video.conf`/`screen.conf` existente siempre tiene prioridad, así que no altera la configuración actual del usuario |

Notas de investigación: el escáner ya admite `.gb/.gbc` en roms/gba y el build
de mGBA tiene M_CORE_GB=ON con autodetección por contenido, así que la ejecución
ya es posible; lo pendiente es el soporte correcto de assets y datos. El motor
del updater está sin probar; verificación remota del 2026-12-16: release latest
v0.8.0 compatible con `parseRelease`.

## Liberación v0.9.0 — 2026-12-17

Publicada en `main` (tag `v0.9.0`) bajo xoloDev-games, con ZIP de siete pares
WUHB/RPX, C-BIOS libre, fuentes de nueve motores, `SHA256SUMS.txt` y
`build-manifest.json`. Hashes remotos verificados: ZIP
`217a16a5…c4ff1` y fuentes `883c57fe…3264`. La validación de esta ronda está en
`docs/hardware-release-v0.9.0.md`.

Se eliminaron las ramas locales y remotas con prefijo `codex/`; la histórica de
SEGA se conserva renombrada como `ps1-sega`. Quedan `main`, `ps1-sega` y
`experiment/rpl-loader`.

| ID | Actividad | Estado |
|---|---|---|
| REL-090 | Publicar v0.9.0 con reinicio, actualizador y GB/GBC | ✅ 2026-12-17; release estable, cuatro assets y hashes verificados |
| UPD-INSTALL | Actualización real desde una versión anterior publicada | 🔧 el usuario actualizará desde la consola con Ajustes → SISTEMA; se confirma al terminar |
| GBA-IDLE-1 | «Detect and Remove» por defecto en GBA | 🔧 incluido en v0.9.0; efecto pendiente de medir |
| GBA-FS-1 | Estado de cola de audio para el frameskip automático | 🔧 incluido en v0.9.0; se prueba activando `mgba_frameskip` por juego |
| GBA-VIDEO-1 | Vídeo validado por el usuario como predeterminado de GBA | 🔧 incluido en v0.9.0; solo afecta a instalaciones nuevas |
| VOL-1 | Volumen hasta 180 % (v0.10.0) | ⬜ siguiente versión, con saturación explícita |

## Ronda v0.10.0 — autorizada 2026-12-17

Sobre `main` v0.9.0. El usuario autoriza trabajar en paralelo mientras prueba el
actualizador. Solo WUHB/Aroma como validación física (REL-4 descartado). Sin
publicar release hasta confirmación del usuario.

| ID | Actividad | Estado |
|---|---|---|
| VOL-1 | Volumen del juego hasta 180 % con saturación a int16 y aviso de recorte | 🔧 rama v0.10.0-dev: la UI admite 0–180 % en pasos de 10, la ruta directa y la del sinc saturan a int16 (el camino near-unity de FBNeo ya limitaba) y el aviso aparece por encima del 100 %; compilado, pendiente Wii U |
| VER-UI | Mostrar la versión del sistema como valor flotante en la esquina inferior derecha de Ajustes | 🔧 rama v0.10.0-dev: `v0.10.0` dibujada en el panel de Ajustes desde `retrou::update::buildVersion`; pendiente Wii U y subir la constante al publicar |
| ROM-NORM-1 | Extender el normalizador de títulos a las apps Libretro, como se hizo en N64 | 🔧 rama v0.10.0-dev: búsqueda sin mayúsculas, tildes ni signos en todas las apps (searchFold), alias de metadata para todos los sistemas y preferencia regional ampliada (España/Francia/Alemania/Italia/etc. y catálogos «(USA, Europe)»); pendiente Wii U |
| CTRL-ORDER-1 | En «Cambiar orden de mandos», confirmar con X aunque no estén todos asignados y cancelar con B (ya existe) | 🔧 rama v0.10.0-dev: B restaura el orden original (cancela) y X confirma el orden actual aunque falten puertos; pie de pantalla actualizado; pendiente Wii U |
| CTRL-IMG-1 | Imágenes propias de los mandos en las tarjetas de Controles en lugar de la genérica | 🔧 rama v0.10.0-dev: cinco ilustraciones propias (GamePad, Wii U Pro, Classic, Wii Remote y Wii Remote + Nunchuk) incrustadas en las siete apps; fotos de referencia del usuario en `assets/references/`; pendiente Wii U |

Nota de mantenimiento: las librerías de `.cores` se reconstruyeron desde las
fuentes fijadas de v0.9.0; los binarios de esta ronda no cambian de motores.


## Actualizador v0.10.0 — 2026-12-17

El usuario prueba el actualizador de v0.9.0 en Wii U y falla. `logs/system/update.log`:
`instalacion_fallida Timeout was reached HTTP=200`, `actualizacion_restaurada`,
`instalacion_fallida ZIP corrupto o sin espacio en la SD`.
Diagnóstico local con el ZIP real v0.9.0: (1) `CURLOPT_TIMEOUT` de 900 s;
(2) falso «ZIP corrupto» cuando `inflate` llena la salida de 32 KiB y agota la
entrada en la misma llamada (Z_BUF_ERROR sin entrada). Reproducido y corregido.

| ID | Actividad | Estado |
|---|---|---|
| UPDATE-PKG-1 | Corregir extracción ZIP (Z_BUF_ERROR) y quitar el tiempo total de descarga | 🔧 v0.10.0-dev: extracción del ZIP real v0.9.0 verificada en host; pendiente Wii U |
| UPDATE-ASSETS-1 | Publicar WUHB/RPX individuales junto al ZIP; SISTEMA ofrece actualizar todo (ZIP o archivo por archivo) y elegir apps, también no instaladas | 🔧 v0.10.0-dev: parseRelease, installFile, Service::applyApps, menú SISTEMA y selector; el empaquetador genera los 14 assets; pruebas host OK; pendiente Wii U y release |
| UPDATE-UPGRADE | v0.9.0 no puede autoactualizarse por red (su binario lleva ambos defectos): requiere copia manual una vez de v0.10.0 | ⬜ informado al usuario |


## Liberación v0.10.0 — 2026-12-17

Publicada en `main` (tag `v0.10.0`, commit `f5209ed`) bajo xoloDev-games, estable
con 18 assets: `RetroU-v0.10.0.zip` (sha256 `36e3e183…ea7b`),
`RetroU-v0.10.0-sources.zip` (`4ee9681c…873e`), los 14 archivos individuales
`<App>.wuhb`/`<App>.rpx`, `SHA256SUMS.txt` y `build-manifest.json`. Hashes
remotos verificados. Registro: `docs/hardware-release-v0.10.0.md`.

| ID | Actividad | Estado |
|---|---|---|
| REL-100 | Publicar v0.10.0 con volumen, búsqueda, mandos y actualizador archivo por archivo | ✅ 2026-12-17; release estable y 18 assets verificados |
| UPDATE-UPGRADE | Pasar de v0.9.0 a v0.10.0 | ⬜ copia manual una vez (el actualizador de v0.9.0 tiene ambos defectos); después probar el actualizador corregido contra este release v0.10.0 |


## Corrección v0.10.1 — autoactualización — 2026-12-17

Prueba de v0.10.0 en Wii U/Aroma desde RetroU GBA: SISTEMA detectó la última
versión y descargó/instaló archivo por archivo las otras seis apps (NES, SNES,
MSX, N64, FBNeo y Atari; WUHB y RPX). RetroU GBA, la app en uso, falló:
`No se pudo reemplazar aplicacion; se restaurara el respaldo`. Aroma mantiene
abierto el WUHB en ejecución y `std::rename` falla; no fue la descarga ni los
assets. Banjo-Pilot se jugó sin problemas: `run_avg` 7,05 ms, p95 `run_max`
25,2 ms en 201 ventanas.

| ID | Actividad | Estado |
|---|---|---|
| UPDATE-SELF-1 | El actualizador omite la aplicación en uso (ZIP o archivo por archivo), actualiza el resto y lo avisa; el selector la marca «en uso, se omite» | 🔧 v0.10.1: implementado, compilado y probado en host; pendiente Wii U |


## Liberación v0.10.1 — 2026-12-17

Publicada en `main` (tag `v0.10.1`, commit `c1f547f`) como estable y `latest`,
con 18 assets verificados (ZIP `1c8131bf…8e92`, fuentes `9aa66e61…7185`, 14
WUHB/RPX individuales, `SHA256SUMS.txt`, `build-manifest.json`). Incluye
UPDATE-SELF-1: la app en uso se omite al actualizar y se avisa; se actualiza
desde otra app.

Prueba de v0.10.0 registrada: la comprobación de última versión y la
actualización archivo por archivo de las otras seis apps funcionaron; la app en
uso (GBA) falló al reemplazar su propio WUHB. Desde v0.10.0 hay que desmarcar la
app actual en «Elegir aplicaciones…» para pasar a v0.10.1; después, desde otra
app ya en v0.10.1, actualizar RetroU GBA.

| ID | Actividad | Estado |
|---|---|---|
| REL-101 | Publicar v0.10.1 con la corrección de autoactualización | ✅ 2026-12-17; 18 assets y hashes remotos verificados |
| UPDATE-SELF-1 | Probar en Wii U que la app en uso se omite y que se actualiza desde otra app | 🔧 pendiente usuario |

## Liberación v0.13.0 — RetroNet: juego online con descubrimiento de salas — 2026-12-30

Publicada en `main` (tag `v0.13.0`, commit de release `420f477`) bajo xoloDev-games con 18 assets (ZIP, fuentes, 14 binarios WUHB/RPX, manifiesto y SHA256SUMS) y hashes remotos verificados. Release estable que incluye NET-14/NET-15 (RetroNet en NES/SNES) y NET-16
(RetroNet multi-peer en FBNeo): lobby `https://retronet.xolodev.dev`,
descubrimiento de salas (Crear sala abierta/personalizada, Partida rapida
por sistema + hash de ROM con auto-lanzamiento, Partida personalizada con
codigo y contrasena opcional, Diagnostico, Invitar, Avanzadas RetroNet/TCP),
hole punching UDP y relay WebSocket de respaldo. En FBNeo: sistema de sala
`neogeo`/`pocket`/`cps`, multi-peer hasta 6 slots/driver, autoasignacion de
puertos/slots, union en caliente con sync de estado, expulsion con remap y
deteccion de desync. Validado por el usuario en Cemu (dos instancias WUHB):
NES/SNES y FBNeo con Partida rapida, 2 y 4 jugadores, autoasignacion de
puertos y sin tirones. Pendiente prueba fisica Wii U (NET-14/15/16 siguen
con alcance Cemu). Registro: `docs/hardware-release-v0.13.0.md`; notas:
`docs/release-notes-v0.13.0.md`; validacion: `docs/netplay-validation.md`.

## Liberación v0.12.0 — online NES/SNES/FBNeo — 2026-12-24

Publicada en `main` (tag `v0.12.0`) bajo xoloDev-games. Añade el online
multi-peer de FBNeo descrito en `NET-11` y conserva el netplay v6 de NES/SNES
de v0.11.0. Validación FBNeo: Cemu multi-instancia confirmada por el usuario;
sin prueba física Wii U↔Wii U porque no dispone de segunda consola. El
savestate raw de FBNeo es de mismo endianness (Cemu↔Cemu o Wii U↔Wii U);
Cemu↔Wii U no se declara compatible para FBNeo. UpnP/NAT-PMP automático sigue
conectado solo al flujo NES/SNES; FBNeo multi-peer requiere puerto accesible.
Registro: `docs/hardware-release-v0.12.0.md`, notas
`docs/release-notes-v0.12.0.md` y `docs/netplay-validation.md`.

| ID | Actividad | Estado |
|---|---|---|
| REL-120 | Publicar v0.12.0 con online NES/SNES/FBNeo | ✅ 2026-12-24; paquete estable, 18 assets y hashes remotos verificados |
| REL-130 | Publicar v0.13.0 con RetroNet y juego online con descubrimiento de salas (NES/SNES/FBNeo) | ✅ 2026-12-30; paquete estable, 18 assets y hashes remotos verificados (validacion Cemu del usuario; Wii U fisica pendiente) |
| NET-11-U | Probar FBNeo online en Wii U física↔Wii U | ⬜ No realizada por el usuario (sin segunda consola); se deja documentada como limitación |
