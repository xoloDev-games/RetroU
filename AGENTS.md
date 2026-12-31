# AGENTS.md — RetroU

## Release v0.13.0 — RetroNet (2026-12-30)

El usuario valida FBNeo online en Cemu (Partida rapida, 4 jugadores,
autoasignacion de puertos/slots, sin tirones) y pide liberar todo lo
relacionado con RetroNet y juego online con descubrimiento de salas,
indicando que aun no ha probado en Wii U fisica. Release estable v0.13.0
(`buildVersion` 0.13.0): incluye NET-14/NET-15 (RetroNet en NES/SNES) y
NET-16 (RetroNet multi-peer en FBNeo, lobby `https://retronet.xolodev.dev`,
Crear sala abierta/personalizada, Partida rapida por sistema + hash, Partida
personalizada, Diagnostico, Invitar, relay WebSocket de respaldo; TCP/UPnP
clasico como alternativa). Registro `docs/hardware-release-v0.13.0.md`, notas
`docs/release-notes-v0.13.0.md`. Validacion en Cemu con dos WUHB; la prueba
en Wii U fisica queda pendiente y asi se documenta. RPX incluido sin prueba
fisica (REL-4 descartado). Siete pares WUHB/RPX compilados con
`bash native/build-retrou.sh`, empaquetados con
`python tools/package_release.py --version v0.13.0 --stable`, commit de
release + tag `v0.13.0` y publicacion en GitHub bajo xoloDev-games.
Publicado y verificado el 2026-12-30: commit de release `420f477`, tag
`v0.13.0`, 18 assets, release estable/latest, `SHA256SUMS.txt` y
`build-manifest.json` remotos coinciden con los locales; REL-130 ✅.


## Reglas permanentes de contexto (obligatorias)

1. **Inicio / Post-compactación:** Antes de explorar archivos, lee únicamente
   `memory-bank/activeContext.md`, `memory-bank/architecture.md` y consulta
   `.context/deps.json`. No leas archivos completos para "recordar" el proyecto.
2. **Análisis de impacto antes de editar:** Antes de modificar una función o
   archivo, consulta `.context/deps.json` y `memory-bank/impactNotes.md` para
   identificar todos los archivos que lo importan o dependen de él.
3. **Cierre de tarea:** Al terminar cambios importantes (o antes de compactar),
   actualiza `memory-bank/activeContext.md` (y `memory-bank/impactNotes.md` si
   surgió algún acoplamiento nuevo) y regenera `.context/deps.json` si cambiaron
   imports o firmas de funciones. Si falta el índice, ejecuta
   `scripts/gen-deps.sh` (o `python scripts/gen-deps.py`).

## Integracion RetroNet en NES/SNES (NET-15) - 2026-12-29

`netplay_retronet.{hpp,cpp}` (Bridge con hilo de red propio sobre
`HostSession`/`GuestSession` + `probeRoom`) integrado en `netplay.cpp` y enlazado
en `retrou_nes_gx2`/`retrou_snes_gx2` (`RETROU_RETRONET=1`, `retronet_client`).
`netplay.conf`: `retronet=0/1`, `lobby=`, `room_code=`, `retronet_force_relay=`.
Crear sala en modo RetroNet muestra el codigo en Invitar; Unirse a sala pide
codigo y el preflight consulta el lobby; Invitar/Diagnostico muestran codigo,
ruta directa/relay, estado y error. El modo TCP+UPnP clasico sigue disponible
desde Avanzadas. `retrou_nes_gx2` y `retrou_snes_gx2` (UHB) compilan; suites
host (incluido Bridge por relay WS simulado) en verde.

Ampliacion 2026-12-29 (mismo NET-15): menu con Crear sala / Partida rapida /
Partida personalizada / Diagnostico / Salir; Crear sala elige Abierta (sin
contrasena, visible en Partida rapida) o Personalizada (oculta, contrasena
opcional). La sala envia `fingerprint` = SHA-256 del contenido de la ROM y
`system`; Partida rapida lista solo salas abiertas del mismo `system` y hash de
la ROM seleccionada (filtro en Worker y cliente) y al elegir sala arma el guest
y lanza la ROM automaticamente. El preflight rechaza sala de otro sistema/hash,
llena o con contrasena no introducida. Lobby Cloudflare v0.2.1 desplegado
(`listed`, migracion D1 `0003_listed.sql`) y verificado en vivo. Lobby por
defecto en la app: `https://retronet.xolodev.dev` (custom domain en
`xolodev.dev`; relay `wss://retronet.xolodev.dev/v1/relay`) con migracion
automatica de `lobby=` antiguo. La consulta de Partida rapida corre en hilo
propio (`netplay_retronet_search_start/pending/finish/cancel`). Para FBNeo
(cuando se integre a RetroNet) el `system` de sala sera `neogeo`/`pocket`/`cps`.
Pendiente validar en Cemu/Wii U contra `https://retronet.xolodev.dev`;
no se declara validacion fisica. Sin commit/push/release.

Cierre NET-14/NET-15 (2026-12-29): validado por el usuario en Cemu con dos
instancias WUHB. NES y SNES conectan por Partida rapida y personalizada,
expulsion correcta, cierre normal limpia la sala del listado, host
desconectado abruptamente no congela la app, savestates OK y la sala huerfana
se limpia por TTL 45 s. SNES tiene tirones por la carga de dos Cemus en el
mismo PC (perf: run_avg 11-16 ms, max 33-66 ms; NES ~2.3 ms). Queda pendiente
Wii U fisica y falsos cortes con red lenta. NET-14/NET-15 marcados ✅ en
PENDIENTES.md (alcance Cemu).

## RetroNet multi-peer en FBNeo (NET-16) - 2026-12-30

`netplay_retronet::MultiBridge` (hasta 5 invitados) sobre `HostSession`
multi-peer/GuestSession; `netplay_multi::MultiTransport` y
`netplay_multi_session::Session` admiten modo RetroNet
(`startHostRetronet`/`startGuestRetronet`) manteniendo TCP como fallback.
`retrou_fbneo_gx2` compila con `RETROU_RETRONET=1` y enlaza `retronet_client`.
La UI compartida habilita Crear sala (Abierta/Personalizada), Partida rapida,
Partida personalizada, Diagnostico y Avanzadas; para FBNeo el `system` de sala
es la plataforma `neogeo`/`pocket`/`cps` (segun `rom.platform`) y el filtro de
Partida rapida usa ese sistema + hash de contenido de la ROM; el preflight
valida sistema/hash/lleno/contrasena y la ROM se lanza automaticamente. El
estado RetroNet del multi-peer se publica a Invitar/Diagnostico con
`netplay_retronet_publish_external`. `testNetplayRetronetMultiBridge` (host + 2
guests por relay WS simulado) y suites host en verde; `RetroFBNeoU.wuhb`
copiado a `dist`. Pendiente validar en Cemu/Wii U con FBNeo real (sala
abierta, partida rapida, varios invitados, sync/expulsion, fallback TCP).

Endurecimiento 2026-12-30 tras segunda prueba Cemu FBNeo (host congelado tras
Welcome y fallback relay del guest sin procesar): `SessionOptions::asyncLobby`
mueve poll/heartbeat/leaveRoom del lobby a hilos propios en `HostSession` y
`GuestSession` (sin HTTP bloqueante en el bucle de red en produccion;
`MultiBridge`/`Bridge` lo activan si no hay dependencias inyectadas), WS no
bloqueante tras el handshake y reconexion 4/6 s, `MultiBridge` instala
`setCurlWsLogger`, registra rutas y lanza un watchdog `multi_loop_stalled`
con etapa del bucle; logging fuera del mutex; sync FBNeo con deadline real de
10 s, 8 KB/frame y `StateEnd` unico; al expirar envia Reject y libera slot.
WUHB FBNeo/NES/SNES 30/12 15:58 en `dist`; pendiente nueva prueba Cemu.

Tercera prueba Cemu 2026-12-30 (build 15:58): `multi_loop_stalled role=host
stage=2 iter=3386` desde t=46622 con el lobby HTTP del host vivo; hilo de
juego y de red del host quedan bloqueados en el `std::mutex` compartido de
`MultiBridge` (el guest nunca recibe Welcome). `retronet::SpinLock`
(`native/src/retronet/rn_spinlock.hpp`, atomic_flag) sustituye a `std::mutex`
en `MultiBridge`/`Bridge` y `lobbyMutex_`/`peerHeartbeatMutex_`; hostLoop saca
el lote de envio bajo lock y envia fuera; watchdog con `main_stage`
(110-142)/`main_age_ms` y etapas finas (21/22/3/41/42); tag
`multi_bridge=20261230-fbneo-spinlog`. Logs divididos por rol:
`retrou_rpx_host.log`/`retrou_rpx_guest.log` y `retrou_ui_host.log`/
`retrou_ui_guest.log` (`t=` + `[H]`/`[G]`, tambien en partida) via
`setBootLogRole` + `netplay_retronet_set_role_hook`; `retrou_rpx.log`/
`retrou_ui.log` quedan solo para el arranque previo al rol. WUHB
FBNeo/NES/SNES 30/12 20:32 en `dist`; pendiente nueva prueba Cemu.

Cierre NET-16 (2026-12-30): validado por el usuario en Cemu con dos instancias
WUHB en varias pruebas de FBNeo online (Partida rapida, host + guest): sin
congelaciones ni desconexiones y sin tirones; tambien con 4 jugadores y la
autoasignacion de puertos/slots, funciona perfecto. NET-16 ✅ en `PENDIENTES.md`
(alcance Cemu; Wii U fisica pendiente). Commit local en `main`, sin push ni
release.

## Cliente RetroNet C++/WUT (NET-14) - 2026-12-29

Modulo aislado `native/src/retronet/` (sin enlazar aun en las apps): codec RN,
STUN sobre el mismo socket UDP, cliente HTTP/JSON del lobby, capa fiable
ordenada sobre DATA, y sesiones Host/Guest con hole punching y relay
WebSocket de respaldo via libcurl+mbedTLS (`RETRONET_ENABLE_CURL`, CA del
actualizador). `libretronet_client.a` se compila con el target CMake
`retronet_client`; prueba host `native/tests/retronet_client_test.cpp`
anadida a `run-host-tests.cmd`. El lobby online de referencia es
`https://retronet.xolodev.dev` (Cloudflare Workers + D1 +
Durable Object) y no usa servicios de RetroArch. Pendiente: integrar en
motores/UI online y validar en Wii U/Cemu; no se declara compatibilidad
RetroArch ni validacion fisica.

## Cierre online FBNeo y release v0.12.0 - 2026-12-24

Online multi-peer de FBNeo integrado con módulos aislados
(`netplay_room`, `netplay_multi_transport`, `netplay_multi_session`), sin
fusionar con el netplay v6 de NES/SNES. Cubre hasta 6 slots según el driver,
4 puertos locales estáticos de FBNeo, reparto dinámico de slots por puertos
ocupados, varios guests, espectador único, unión en caliente con sincronización
por savestate raw (mismo endianness), expulsión con `SlotRemap` en caliente sin
desplazar slots, menú rápido online, handshake/ROM/contraseña con retorno a
biblioteca y detección de desync cada 60 frames.

Fix desync (`19e7867`): en multi-peer `RplCore::runFrame()` ejecuta exactamente
1 paso por frame de red (antes `FrameClock` podía dar 0..3 pasos distintos en
host/guest); al activar/desactivar netplay se resetea `frame_clock_`. Validado
por el usuario en Cemu multi-instancia (host+guests, 3+3, remap tras orden de
mandos, sin `fbneo_multi_desync`). No hay prueba física Wii U↔Wii U por falta de
segunda consola; el savestate raw de FBNeo es mismo-endian (Cemu↔Cemu o
Wii U↔Wii U), Cemu↔Wii U no se declara compatible. FBNeo usa controles locales
(se retiró `online-controls.conf` exclusivo); UPnP/NAT-PMP automático sigue
solo en NES/SNES.

Release estable `v0.12.0` (commit de liberación y tag en main) con las siete
apps, fuentes y 18 assets bajo xoloDev-games. Registro:
`docs/hardware-release-v0.12.0.md`; notas: `docs/release-notes-v0.12.0.md`.
Decisión técnica: mantener separados los motores de netplay v6 (NES/SNES) y
multi-peer (FBNeo) y compartir solo UI/flujo de salas; no migrar NES/SNES al
stack multi-peer sin una autorización y validación específicas.

## Fase 5 netplay (UPnP/NAT-PMP) - 2026-12-23

Implementado `native/src/netplay_nat.{hpp,cpp}` (servicio en hilo propio con
descubrimiento SSDP/UPnP IGD, SOAP y fallback NAT-PMP, renovación y borrado del
mapeo) y su integración en NES/SNES: clave `upnp=` en `netplay.conf`, toggle en
Avanzadas, pantalla «Diagnóstico de red» en Partida online, IP pública/puerto
externo en «Invitar» y logs `netplay_nat`. El servicio del host arranca tras
`netplay_init()` y se detiene antes de `netplay_cleanup()`; en `__WUT__` no
llama `socket_lib_init/finish` ni usa `getsockopt(SO_ERROR)`. Prueba host
`netplay_nat_test` (parsers + mocks loopback) en verde; pendiente validación
Cemu/Wii U (`NET-7`), sin release nueva ni relay/TURN.

NET-8 (2026-12-23): en la biblioteca, mantener X 3 s con partida online armada
(host o guest) la cancela y vuelve a modo local; barra de progreso en el banner
y toast de 3 s «la partida en linea fue cancelada». El toque corto de X sigue
abriendo opciones de ROM al soltar. Pendiente de validar en Cemu/Wii U.

Fix Cemu Fase 5 (2026-12-23): `netplay_local_ip()` hacia `socket_lib_finish()`
en Cemu y el servicio NAT fallaba en 0-1 ms (no podia crear sockets UDP).
`netplay_socket_lib.hpp` centraliza una referencia compartida `acquire/release`
usada por `netplay_init/cleanup`, `netplay_local_ip` y `netplay_nat`; el
finish real solo ocurre al liberar la ultima referencia.

Cierre online NES/SNES (2026-12-23): SSDP con `upnp:rootdevice` y unicast a
gateways encontro el router Huawei IGD; Cemu valido UPnP host
(`187.223.84.102:54321`, diagnostico, sala y cierre), NET-8 host/guest y la
sesion SNES v6. El usuario indico marcar NET-7/NET-8 como OK y publicar el
primer release estable de juego online NES/SNES: `v0.11.0` (NAT-PMP fallback e
invitado externo quedan para produccion). Proxima replica de netplay por
prioridad del usuario: FBNeo (NET-11) y N64 (NET-13), ademas de GBA/MSX/Atari
(NET-9/NET-10/NET-12).

## Fix congelacion Cemu - 2026-12-23

El host SNES en Cemu se congelaba al vencer el checkpoint de 30 s tras
reanudar del menu: `sub=checkpoint_copy_sram` mostro el bloqueo en la
asignacion dinamica de `copySram(std::vector)`. El checkpoint usa ahora
`copySramTo()` con bufer estatico de 128 KiB y `AsyncSramWriter` reserva
sus buferes en `start()`. Verificado por el usuario en Cemu host + Wii U
guest v6 (>6 min sin UI stalled, con pausa/reanudacion y checkpoints);
NET-6 marcado OK en PENDIENTES.md. Retardo automatico minimo subido a
3 frames y usa el menor RTT del handshake (2026-12-23) para reducir
waits/catchups; prueba final SNES validada en Cemu/Wii U (delay=4, waits=1,
sin UI stalled). Release dev v0.11.0-dev.2 preparada el 2026-12-23.

## Netplay v6 - 2026-12-22

Protocolo v6 (Cemu y SD deben usar el mismo build). El guest no envia READY
hasta elegir el modo de guardado SRAM, de modo que el host sigue jugando en
solo sin Sincronizando durante la validacion/decision; el SYNCING breve
ocurre despues. En SNES delay_only avanza con reloj real ~59,94 Hz y recupera
hasta 3 frames atrasados por vuelta (presentando solo el ultimo) en lugar de
perder frames cuando falta input remoto. Autoretiro con +1 frame de margen solo
en host_handshake_phase; ping/auto-delay ignorados en pausa/sync. Se evita
re-subir textura si el core no genero frame (RplCore::frameSerial) y se
espacian logs de juego a 30 s. Suite host con escenario de READY bloqueado y
catch-up delay-only en verde; siete apps stageadas. Pendiente validar en
Cemu/Wii U (NET-6). Registro: docs/netplay-validation.md.

## Netplay — 2026-12-21

Fase 2/2.5 integrada en la app NES/SNES: `netplay_format`/`netplay_session`
(protocolo v2) con handshake y barrera READY/START, huella SHA-256 real con
caché por ROM (`netplay_identity`), estado inicial en trozos con límites y
verificación de tamaño, retardo automático por PING/PONG (host decide y anuncia;
mínimo 2 frames, forzable por el host), anuncio/negociación de controles,
unión en caliente con reinicio de línea de tiempo y expulsión (`KICK`).
`netplay.conf` admite `force_delay`, `join_at` y `kick_at` para las pruebas;
aviso visible Conectando/Sincronizando/Juego en pausa. Pruebas host en verde
(formato 15/15, sesión 7 escenarios, identidad OK); `retrou_nes_gx2` y
`retrou_snes_gx2` compilan y están stageados en `dist/` (WUHB/RPX). NES
confirmado en Wii U WUHB/Aroma vs Cemu (2026-12-21): rechazo SMB3/SMB2 por
huella, sesión SMB3 con sync de 13837 bytes/14 trozos, retardo automático 3,
controles 2/2, unión en caliente en frame 300 y expulsión; sin desync/stall.
Queda pendiente SNES, force_delay, perfil distinto y paquete corrupto.

Ronda posterior (2026-12-21): protocolo v4 con nombre de usuario (`username=`),
aviso `<<Usuario>> se ha conectado a la partida`, host que inicia la ROM en
solo y guest que entra en caliente, sala automática (IP detectada y puerto;
contraseña, máximo 2 real y Avanzadas con puerto/Partida aparte), y sección
«Invitar» en los menús de host y guest. Trucos Libretro en NES/SNES/GBA/MSX:
`libretro_cheat_panel.hpp` reutiliza el flujo del panel N64 (libretro-database
fijado, descarga/validación, selección, activación y automático por ROM);
FBNeo y Atari muestran «Trucos no disponibles» porque sus cores no implementan
`retro_cheat_set`. Todo pendiente de validar en Wii U.

Fases 2.5–4 implementadas el mismo día (protocolo v3): perfil host→guest
(`PROFILE`, hash en fingerprint, guardado/applicación online), contraseña por
sala (`AUTH` SHA-256), `REJECT` con motivo legible, persistencia online de SRAM
(`saves/<sys>/online/<hash>/`, seed desde local, checkpoints 30 s en frames
confirmados, escritor asíncrono, flush/cierre, commit local con rotación de 3
respaldos), y UI en la app: `X` abre el menú «Opciones de la ROM» de N64
(favoritos + Partida online en NES/SNES, sin trucos por ahora); dentro, crear/unir
sala con puerto, contraseña y teclado en pantalla; recientes; diálogo SRAM del
guest; lanzar con A desde biblioteca es siempre local, el online solo se arma
desde Partida online y se consume al iniciar el juego; el guest da error a los
5 s si la sala no existe (`connection_timeout`, «Sala no encontrada o host no
disponible»); menú del cliente sin pausa con entrada neutral, menú rápido del host con expulsar/cerrar,
lista blanca de opciones (control permitido), HUD ping/retardo/jugadores y
banner de errores. Pruebas host: formato 16/16, sesión 10 escenarios, identidad
y persistencia OK; NES/SNES/GBA/Atari compilan y NES/SNES staged. Fase 5
(UPnP/NAT-PMP) no implementada; pendiente validación física (`NET-4`).

## Netplay — 2026-12-20

Fase 1.11 completada y fusionada a main. Todas las pruebas hardware confirmadas:
- Super Mario Bros. 3 en Wii U WUHB/Aroma (guest) vs Cemu (host); log confirma
  handshake, delay=2, un rollback, sin desync/stall, menú de emergencia y cierre
  limpio.
- Pausa y reanudación coordinadas entre ambos pares (remote_pause/remote_resume
  en ambos logs).
- Desconexión abrupta: el otro lado registra `remote_close`/`connection_lost`,
  sale de la sesión sin bloquearse y puede volver a la biblioteca.
- Regresión con `enabled=0` (sin `netplay.conf`): NES arranca, recibe entrada
  normal, guarda/carga estados, abre el menú rápido y vuelve a la biblioteca
  como antes. `NET-2` marcado ✅.

## RetroU64 — 2026-12-08

El usuario confirmó en Wii U/Aroma la descarga de perfiles y los efectos
de Banjo-Kazooie y Mario Kart 64. Autoriza continuar en
`codex/n64-graphics-video-cheats` con vídeo a 720p fijo, FXAA y nitidez ajustable,
filtro Nítido/Suave y suavizado de bordes, únicamente en el menú general.
La candidata se guarda en `native/build/n64-quality/`. El shader de
bordes y la suite host pasan. Resoluciones, consumo de memoria, fluidez,
HOME y cambio entre tamaños necesitan Wii U. Mantener esta ronda en la
rama de desarrollo. El log de la versión normal es el de la interfaz.

## Trabajo autorizado: RetroU64 y set completo — 2026-12-07

Solo codex/retrocore64-integration, sin merge/push a main ni release.
El checkout activo y los builds de integración viven en C:/proyectos/RetroU.
Compilar motor y frontend desde este repositorio. El checkout anterior bajo
RetroCore64 queda como referencia histórica.
El motor integrado se llama RetroU64; r64 designa al anterior únicamente
como referencia histórica. Fuentes en native/cores/retrou64; no depender de
copias del motor anterior r64. Mantener licencias, autoría y procedencia
intactas. No modificar el repositorio independiente fuera de este worktree.
Build del set: bash native/build-retrou.sh; target stage_apps con siete pares.
No cambiar datos ni formatos de partidas. RTU64-CLEAN/SET requieren humo
Wii U después de esta limpieza; no extender el OK físico previo al nuevo
binario. Suite docs/retrou64-cleanup-validation.md. No operar Cemu/SD ni
hibernar ni publicar por esta tarea.


## Rama de integración RetroU64

En `codex/retrocore64-integration`, RetroN64U compila el motor versionado de
`native/cores/retrou64`. El build N64 usa `native/build-retrou-n64.sh`.
Las notas posteriores sobre la extracción desde r64 describen la referencia
histórica. La rama se valida antes de integrar cambios en `main`.

## Liberación v0.5.2 autorizada — 2026-12-06

El usuario confirma que Sonic `.ngc` carga correctamente tanto en Cemu como
en Wii U WUHB/Aroma y solicita nueva liberación v0.5.2. Integrar la rama
codex/fbneo-pocket-raw en main, publicar tag/release bajo xoloDev-games con
los 14 binarios ya compilados, fuentes de nueve motores, C-BIOS y licencias.
Preservar sus hashes; no cambia código de aplicación ni cores en esta fase.
FB-NGP-01 aprobado parcialmente para Sonic, sin inferir prueba monocroma,
partidas largas ni FB-NGP-02/03. ROM-3/4/5 siguen separados. No solicitar RPX
(REL-4 descartado). Registro docs/hardware-release-v0.5.2.md; suite
docs/pocket-raw-validation.md. No hibernar ni operar Cemu por esta liberación.

## Trabajo vigente: Pocket sin comprimir — 2026-12-06

El usuario acepta implementar soporte `.ngp`/`.ngc` después de aclarar que
FBNeo requiere empaquetado. Rama `codex/fbneo-pocket-raw` desde main v0.5.1.
El escáner solo admite esos cartuchos en Pocket y comprueba tamaño/CRC contra
el catálogo fijado, aunque tengan nombre de driver válido. El adaptador crea
ZIP temporal almacenado bajo pocket-cache y usa el subsistema ngp existente;
no cambia FBNeo ni su requisito. Ruta original para datos; mismo ciclo de
limpieza de alias/BIOS al cerrar/fallar. Nuevos IDs FB-NGP-01/02/03 pendientes
de Wii U; suite docs/pocket-raw-validation.md. Pruebas sintéticas y comparación
del Sonic de Descargas (2 MiB, CRC 356f0849), sin modificarlo. No operar Cemu,
escribir en SD, publicar ni hibernar por esta tarea. RetroU64_PLAN.md fue
leído como propuesta, sin autorización para comenzar ese motor.

Este archivo es la fuente de contexto para cualquier agente que trabaje en
RetroU. Léelo antes de proponer o tocar código.

## 1. Regla principal de cambios

**No modificar código, configuración, assets, documentación funcional ni
scripts sin autorización explícita del usuario.**

Antes de cualquier cambio hay que:

1. Explicar en 2–5 líneas:
   - qué archivo(s) se van a tocar;
   - qué comportamiento cambia;
   - qué riesgo tiene.
2. Esperar la autorización del usuario.
3. Solo entonces editar.
4. Compilar/verificar lo que se haya tocado.
5. Reportar qué se cambió y qué no se pudo probar.

Una petición del tipo “hazlo” autoriza el alcance descrito, no cambios
colaterales. No hacer refactors, limpiezas, renombrados ni “mejoras” no
pedidas. Si aparece un problema adicional, describirlo y pedir permiso antes
de arreglarlo.

La investigación de solo lectura (leer archivos, logs, documentación, ejecutar
builds de diagnóstico sin editar) no requiere autorización, salvo que el
usuario indique lo contrario.

## 2. Objetivo del proyecto

RetroU es un frontend propio para Nintendo Wii U (Aroma) para ejecutar juegos
retro, gestionar catálogo, carátulas, controles, guardados y ajustes.

RetroArch se usa **como referencia técnica**, no como base de código. No
reintroducir RetroArch en el árbol ni convertirlo en un fork.

Requisitos históricos del usuario:

- Interfaz con identidad RetroU, no la UI de RetroArch.
- Navegación solo con mando; teclado/ratón solo como fallback de desarrollo.
- Todo el ecosistema de datos bajo `retrou`, no `retroarch`.
- Un solo core cargado a la vez.
- Se prefieren soluciones simples y estables antes que arquitecturas
  experimentales.
- La app debe sentirse como RetroU, aunque por debajo cambie de RPX como
  RetroArch.

## 3. Arquitectura actual (`main`)

Modelo elegido: **una WUHB independiente por consola**, como las apps virtuales
de Switch. No hay launcher ni carpeta de cores en la SD.

NES, SNES y GBA contienen:

```text
RetroU frontend + un core Libretro enlazado estáticamente
```

N64 se compila desde este proyecto con el motor Not64 + GLideN64 extraído
de r64 y audio AX, sin Libretro. La versión anterior con UI de r64 se
conserva como referencia, pero ya no se compila.

Apps:

| Target | Core | Sistema |
|---|---|---|
| `retrou_nes_gx2` | fceumm | NES |
| `retrou_snes_gx2` | snes9x | SNES |
| `retrou_gba_gx2` | mgba | GBA |
| `retrou_n64_gx2` | Not64 + GLideN64 + AX | N64 |

Salidas:

```text
native/build/retrou_nes_gx2.wuhb
native/build/retrou_snes_gx2.wuhb
native/build/retrou_gba_gx2.wuhb
native/build/retrou_n64_gx2.wuhb
```

Distribución:

```text
dist/wiiu/apps/RetroNESU/RetroNESU.wuhb
dist/wiiu/apps/RetroSNESU/RetroSNESU.wuhb
dist/wiiu/apps/RetroGBAU/RetroGBAU.wuhb
dist/wiiu/apps/RetroN64U/RetroN64U.wuhb
```

La salida anterior con UI de r64 ya no se compila ni se distribuye.

Desde la publicación inicial se incluyen también RPX por consola para
Homebrew Launcher/Tiramisu dentro del ZIP del release. No son cores para
otro frontend; Tiramisu fue confirmado por el usuario en Wii U (REL-2,
2026-11-23).
No se distribuye `RetroU.wuhb` launcher.

## 4. Datos y configuración

```text
sd:/retrou/roms/nes/
sd:/retrou/roms/snes/
sd:/retrou/roms/gba/

sd:/retrou/config/theme.conf              tema compartido

sd:/retrou/config/nes/
  nes.conf
  control-map.conf
  video.conf
  audio.conf
  view.conf
  profiles/
  rom-maps/
sd:/retrou/config/snes/
  snes.conf
  control-map.conf
  video.conf
  audio.conf
  view.conf
sd:/retrou/config/gba/
  gba.conf
  control-map.conf
  video.conf
  audio.conf
  view.conf

sd:/retrou/config/n64/
  control-map.conf
  n64-ports.conf

sd:/retrou/saves/<consola>/save/          SRAM de juegos
sd:/retrou/snap/<consola>/                slots de guardado de la app
```

Las carpetas de ROMs se aceptan en minúscula (`nes`, `snes`, `gba`) y también
en mayúscula por compatibilidad. La ruta canónica es minúscula.

`theme.conf` es común. `<consola>.conf`,
`control-map.conf`, `video.conf`, `audio.conf` y `view.conf` son independientes por app.

`audio.conf` usa `v1 <frecuencia> <búfer>`: frecuencia 0 = automática
(GBA 48 kHz, NES/SNES 32 kHz), 1 = 32 kHz, 2 = 48 kHz; búfer 0/1/2 =
512/1024/2048 muestras. Los cambios en Sonido se aplican al reiniciar la app
porque el dispositivo SDL no se cierra durante la sesión (AUD-3).

`video.conf` admite un cuarto valor para la salida: 0 = TV + GamePad,
1 = solo TV, 2 = solo GamePad. Los archivos anteriores de tres valores usan 0.

`control-map.conf` usa el formato `v2` estilo r64 (acción del core → una o
varias máscaras de botones físicos): secciones `[gamepad]` y `[pro]`, líneas
`p1`/`p2` y una línea por acción. Las acciones sin asignación se escriben como
`none`, para que `X Unmap` sobreviva al reinicio. Los conf en formato `v1` o
viejo (una línea de 13 ints) se migran al cargar y se reescriben al primer
cambio.

Una máscara inválida en un mapa `v2` produce el valor predeterminado y
`control_map_parse_failed` en `retrou_rpx.log`, sin cerrar la app.

`profiles/` contiene tres mapas por GamePad o Pro/Classic y consola.
`rom-maps/` guarda los cambios de cada ROM por hash FNV-1a de su ruta; el mapa
general se restaura al cerrar el juego.

Ya no se usa `sd:/retrou/cores`, HBL, Mocha ni `launch/last.txt`.

## 5. Cores

Los cores no se bajan del buildbot como `.rpx`; esos `.rpx` son
RetroArch+core completos.

Nuestros cores se compilan desde fuente como `.a`:

```text
.cores/fceumm/fceumm_libretro_wiiu.a
.cores/snes9x/libretro/snes9x_libretro_wiiu.a
.cores/mgba/build/mgba_libretro.a
```

Script reproducible:

```text
native/cores/build-static-cores.sh
```

`.cores/` está ignorado por git. El script:

- clona fceumm, snes9x y mgba;
- compila fceumm y snes9x con `make platform=wiiu`;
- configura mgba con CMake y compila `mgba_libretro`;
- aplica el workaround `USE_FILE32API` en el minizip de mgba.

CMake añade fuentes de `libretro-common` necesarias para los cores estáticos:

- `compat_strl`
- `file_path`, `file_path_io`
- `file_stream`, `file_stream_transforms`
- `trans_stream`, `trans_stream_pipe`, `trans_stream_deflate`
- `memory_stream`
- `encoding_deflate`
- `stdstring`
- `vfs_implementation`

No añadir dependencias nuevas sin autorización.

## 6. RPL — rama experimental

El intento de cargar `.rpl` en proceso está en:

```text
experiment/rpl-loader
```

Estado:

- el loader descomprime secciones y aplica relocaciones;
- llegó a `OSCodegenCopy`, que falla;
- el userland de Wii U no permite ejecutar memoria normal;
- `OSDynLoad_Acquire` de Aroma no carga `.rpl` sueltos de la SD;
- el RPL no es la ruta principal y no debe meterse en `main`.

No extender el RPL sin petición explícita. Si se retoma, hacerlo en su rama.

## 7. UI y rendimiento

- UI de cristal propia, en español, guiada por `Joguel96/retroui`.
- Navegación con D-Pad/stick, A, B, Plus.
- No hay barra lateral de consolas; `Plus` abre Ajustes en dos paneles.
- La biblioteca ofrece cards, lista y carrusel; lista/carrusel tienen filtro
  alfabético con L/R, Favoritos junto a «All» y estrellas en sus ROMs. NES usa
  portadas verticales en carrusel y SNES presenta la imagen completa.
  `Y` cambia entre las tres vistas desde la biblioteca.
  En Lista, izquierda/derecha del D-pad o stick L desplaza cinco juegos
  conservando la fila seleccionada, con límites al inicio y final; arriba/abajo
  mueve un juego (NAV-11, confirmado por el usuario el 2026-11-23).
  La vista, el fondo dinámico y su espera configurable
  (0/1/3/5/10 s; 3 s por defecto) se guardan en `view.conf`.
- `Minus` abre el sidebar de filtros solo en cards; en lista/carrusel abre
  el buscador. Las cards permiten entre 3 y 6 columnas.
- HOME abre el menú RetroU durante una ROM y el menú HOME de Wii U en biblioteca
  o Ajustes. «Cerrar aplicación» desde el menú rápido sale al sistema.
- «Controles» en ese menú abre el editor de la ROM. En Ajustes → Controles,
  «Cambiar orden de mandos» asigna los puertos al pulsar A en cada dispositivo.
- El menú de juego pausa el core.
- La UI se dibuja en el bucle principal cuando la app está en primer plano.
- La interfaz del proyecto es la nativa de `native/`; el prototipo web y sus
  dependencias se retiraron por petición del usuario el 2026-11-23.
- Las fuentes Lato van embebidas en los WUHB con `objcopy`.

## 8. Logs

```text
sd:/retrou/logs/<app>/retrou_rpx.log      app estática (actual y .1/.2)
sd:/retrou/logs/<app>/retrou_rpl.log      RPL
```

`retrou_rpx.log` registra también el índice de nombres de Libretro y fallos de
descarga HTTP/red por recurso (`GX2 asset`); el reemplazo forzado conserva el
archivo existente si falla. GBA registra selección, memoria libre y render de
Cards para diagnosticar el cierre cercano al juego 144. Las descargas manuales
solicitadas mientras se actualiza metadata se ponen en cola.

Ya no se usa `launcher.log` ni `launch/last.txt`.

## 9. Directorios y datos

```text
sd:/wiiu/apps/RetroNESU/RetroNESU.wuhb
sd:/wiiu/apps/RetroSNESU/RetroSNESU.wuhb
sd:/wiiu/apps/RetroGBAU/RetroGBAU.wuhb
sd:/wiiu/apps/RetroN64U/RetroN64U.wuhb

sd:/retrou/roms/nes/
sd:/retrou/roms/snes/
sd:/retrou/roms/gba/
sd:/retrou/roms/n64/
sd:/retrou/logs/n64/retrou_n64.log

sd:/retrou/config/theme.conf
sd:/retrou/config/<consola>/<consola>.conf
sd:/retrou/config/<consola>/control-map.conf
sd:/retrou/config/<consola>/video.conf
sd:/retrou/config/<consola>/view.conf
sd:/retrou/config/<consola>/profiles/
sd:/retrou/config/<consola>/rom-maps/

sd:/retrou/saves/<consola>/save/
sd:/retrou/snap/<consola>/
```

No usar rutas `retroarch/` ni `retrou/cores/`.

## 10. Build

Toolchain:

```text
C:/devkitPro
WUT
SDL2 / SDL2_ttf
CMake wrapper: /opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake
```

Build:

```sh
cd native
/opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

En Windows se usa MSYS2 bash para CMake/make. N64 usa
`native/build-retrou-n64.sh` y se copia a
`dist/wiiu/apps/RetroN64U/`; no entra en el build CMake por defecto.

No commitear:

- `native/build/`
- `.cores/`
- `dist/`
- logs
- artefactos `.rpx`, `.wuhb`, `.elf`, `.a`

## 11. Estado funcional y limitaciones

**La lista canónica de pendientes es `PENDIENTES.md`** (raíz del proyecto):
antes de empezar una actividad hay que revisarlo, y cada pendiente terminado
**y verificado en hardware** se marca como ✅ allí (con fecha). Este resumen
solo mantiene el estado general.

- NES/SNES/GBA: WUHB estática generada y compilada.
- N64: `retrou_n64_gx2` enlaza el motor Not64 + GLideN64 extraído de
  `C:/proyectos/r64` dentro del frontend RetroU. El build separado
  `native/build-retrou-n64.sh` deja la WUHB oficial en
  `dist/wiiu/apps/RetroN64U/RetroN64U.wuhb`; la versión anterior con UI de
  r64 queda solo como referencia. El usuario confirmó en Wii U una ROM
  jugable, cuatro tarjetas de mando, configuración, buscador, descarga de
  assets y carrusel con portadas. El 2026-11-21 confirmó que el menú rápido
  abre durante una ROM y guarda/carga estados con miniatura (N64-12). El usuario
  confirmó el input y HOME durante partida el 2026-11-22. HOME después de
  cerrar N64 y Cerrar aplicación siguen pendientes de verificar con la
  corrección del registro repetido de callbacks WHB (N64-2/7/11, NAV-8).
- **Probado en hardware por el usuario**: HOME durante partida, audio del
  core y NES/SNES/GBA con ROMs reales. El 2026-11-12 confirmó además las
  pruebas restantes de navegación, controles, guardados y Assets. El
  2026-11-13 confirmó UI-2, UI-10, CTRL-8, AS-6, CTRL-9, AUD-3 y APP-1.
  Reportó ruido en el audio de GBA. La conversión lineal AUD-1 no lo resolvió;
  AUD-2 solicita 48 000 Hz y usa remuestreo sinc, confirmado en Wii U el
  2026-11-20.
- **Input del core implementado**: A/B/X/Y/L/R, Start/Select y D-pad/stick.
- **Input UI**: GamePad (VPAD) + Pro Controller (WPAD) con detección en
  caliente. HOME durante una ROM abre el menú rápido de RetroU (pendiente de
  verificar en las cuatro apps tras el cambio de 2026-11-21).
- **Controles implementados y probados**: asignación de mandos a dos puertos
  del core en NES/SNES y uno en GBA, y remapeo estilo r64 con múltiples
  botones por acción, `Y Add`, `X Unmap`, `- Reset`, captura con cuenta atrás y
  migración de `v1`/conf viejo; también orden de mandos, perfiles, mapas por ROM
  y apertura del menú rápido con HOME. La reconexión de Pro/Classic funciona
  (CTRL-8, confirmado en Wii U). GBA aplica al core el Pro elegido como Mando 1
  aunque la ROM tenga un mapa propio (CTRL-9, confirmado en Wii U).
- SRAM automática y cuatro slots con miniatura: probados en hardware
  (SAVE-1/2).
- Touch, búsqueda, vistas de biblioteca y descargas separadas de
  portadas/backdrops con progreso: probados en hardware (NAV-1/7, UI-3..9,
  AS-1..5). El atajo `Y Vista` (UI-10) está confirmado en Wii U.
  GBA ya recorre más allá del juego 144. Salir al menú de Wii U
  durante descargas activas funciona (AS-6, confirmado en Wii U).
- En la SD `E:/retrou/roms` se renombraron 262 ROMs por CRC Libretro el
  2026-11-20, con migración de guardados, portadas, favoritos y mapas
  asociados. Los manifiestos y el log de reversión están descritos en
  `docs/rom-renaming.md`. El usuario verificó ROM-1 en Wii U; las ROMs sin
  CRC conocido y los destinos duplicados no se tocaron.
- El 2026-11-21 se retiraron 29 ROMs duplicadas (13 Europa con alternativa
  USA y 16 copias de contenido idéntico). El respaldo verificable está en
  `native/build/rom-dedupe-20261121/`; ver `docs/rom-deduplication.md` (ROM-2).
  Donkey Kong 64 ya tenía nombre canónico, pero su portada era texto con
  extensión PNG; se reemplazó en la SD. `retrou_assets` ahora valida la
  cabecera PNG antes de saltar archivos existentes (AS-7), confirmado en Wii U.
  Una nueva incidencia de N64 requiere preferir el archivo real de Libretro
  sobre variantes `.png` que contienen texto (AS-8; pendiente de probar).
- Ajustes en dos paneles: secciones a la izquierda y opciones a la derecha,
  confirmados en Wii U (UI-2).
- Audio GBA: mGBA informa 65 536 Hz. AUD-1 (lineal hacia 32 000 Hz) falló en
  Wii U. AUD-2 solicita 48 000 Hz y filtra con sinc antes de la salida SDL;
  el usuario confirmó que el audio funciona en Wii U el 2026-11-20.
- Sonido permite configurar frecuencia y búfer de salida por app NES/SNES/GBA
  en `audio.conf`; AUD-3 está confirmado en Wii U. La WUHB de N64 usa
  audio AX en r64 y no lee este archivo.
- Los nombres visibles de las WUHB de NES, SNES y GBA ya son `RetroU NES`,
  `RetroU SNES` y `RetroU GBA` (APP-1, confirmado en Wii U).
- No afirmar que algo está probado en hardware si no lo está.

## 12. Convenciones

- Español para textos de usuario, logs de UI y documentación de producto.
- Identificadores de código en inglés.
- Cambios pequeños y localizados.
- No reformatear archivos completos.
- No cambiar la arquitectura sin autorización.
- Mantener `AGENTS.md`, `README.md` y `native/README.md` actualizados cuando
  cambie el comportamiento.
- Si una compilación falla, investigar y reportar; no ocultar errores.
- Si se requiere hardware, decirlo explícitamente y no inventar resultados.

## 13. Protocolo para cambios futuros

Antes de tocar código, presentar al usuario:

0. el/los pendiente(s) de `PENDIENTES.md` que cubre la actividad (si no
   está registrado, agregarlo primero);
1. archivos que se crearán/modificarán;
2. explicación corta del cambio;
3. cómo se probará;
4. riesgos.

Esperar autorización. Después implementar en un cambio acotado y verificable.

Al terminar una actividad: si quedó probada en hardware, marcar su ID como
✅ en `PENDIENTES.md` (con fecha) y ajustar el resumen de la sección 11 si
cambia el estado general. Si no, dejarla 🔧/⬜ y documentar qué falta
verificar.

Validación del 2026-11-22: N64-13 confirmado en Wii U; HOME durante ROM
funciona. Siguen pendientes HOME/cierre de aplicación después de N64 y la
transición de arranque. Se evita duplicar callbacks WHB tras reiniciar GX2
y se mantiene el scanout apagado hasta el primer frame del motor.
Controles usa la misma navegación y orden en las cuatro apps, con cuatro
puertos N64, dos NES/SNES y uno GBA. La captura y lectura GamePad excluyen
los bits de emulación VPAD antes de añadir las direcciones de los sticks.
La cola de audio regula el ritmo del core para evitar acumular y descartar
muestras en partidas largas; su estabilidad sostenida queda pendiente (AUD-4).

Ronda del 2026-11-23: HOME (N64-11/NAV-8), controles (CTRL-11/12/13) e
integración N64 (N64-2/7) confirmados por el usuario en Wii U. Nuevos fallos:
segunda ROM N64 (N64-14), corrupción al salir de N64 (UI-12), ruido de GBA
incluso sin ROM (AUD-4) y un bloqueo aislado al volver de GBA al sistema (APP-2).
El adaptador AX del motor conserva la instancia que SDL ya tiene abierta y
reinicia el ring por ROM; el plugin gráfico se cierra antes de destruir GX2.
La transición mantiene las pantallas ocultas hasta tener el frame de biblioteca.
Los búferes SDL se redondean a ciclos AX de 3 ms (p. ej. 512 → 576 muestras);
UI y juego alimentan el audio por separado y el dispositivo se pausa al ceder
primer plano. Estas correcciones quedan pendientes de validar en hardware.

Actualización posterior del 2026-11-23: UI-12, AUD-4 (unos 30 minutos de
juego GBA) y APP-2 confirmados en Wii U. N64-14 sigue fallando antes de una
segunda entrada en el log del motor. La WUHB diagnóstica registra `n64_startup`
en `retrou_rpx.log`: entrada del hilo, validación del archivo/core y apertura
del log, publicados mediante atómicos y sin I/O en el hilo de arranque.
Estos hitos localizan el bloqueo; todavía no constituyen una corrección.

N64-14, diagnóstico del 2026-11-23: la segunda ROM alcanza la ejecución, pero
queda negra unos dos minutos según el usuario. Se detectó que el adaptador
reiniciaba los IDs de tareas de vídeo sin reiniciar los del puente RSP.
Se conservan ambos contadores monotónicos y se drenan las tareas con
`gfx_reset()` antes de cerrar el vídeo, siguiendo el teardown de r64.
El arranque comprueba y registra la igualdad de contadores antes de ejecutar.
Pendiente validar en Wii U. APP-3 registra un fallo aislado anterior al splash:
la copia SD coincide por SHA-256 y ese intento no dejó un nuevo `main_enter`.

Ronda final N64 del 2026-11-23: el usuario confirmó N64-14 y APP-3 en Wii U.
La reapertura de ROM y el arranque funcionan. Ajustes de biblioteca confirmados:
cambiar de letra reinicia la selección al primer juego (NAV-9); N64 Lista
muestra la portada horizontal completa (UI-13). En las cuatro apps, touch
actúa al soltar: un tap selecciona otra ROM y un tap sobre la seleccionada
la ejecuta. Deslizar verticalmente navega Cards/Lista y horizontalmente el
carrusel, sin ejecutar ROMs; los huecos entre tarjetas/filas no se activan
(NAV-10). El usuario confirmó NAV-9, UI-13 y NAV-10 el 2026-11-23.
NAV-11 añade avance por páginas de cinco juegos en Lista en las cuatro apps;
el usuario lo confirmó el 2026-11-23. La ronda final DOC-2 también quedó
confirmada por el usuario en Wii U en esa fecha.

Publicación autorizada el 2026-11-23 bajo xoloDev: declarar asistencia de IA,
licenciar las aportaciones propias como MIT y conservar licencias ajenas,
incluida la condición no comercial de Snes9x. Incluir WUHB, RPX, licencias y
fuentes correspondientes en el release (REL-1); validar Tiramisu en hardware
(REL-2). La hoja de ruta CORE-1 abarca todos los cores Libretro para Wii U,
inventariados en `docs/libretro-wiiu-roadmap.md`, no solo MSX/PS1/Neo Geo.
El usuario pidió agrupar motores alternativos dentro del RetroU correspondiente,
con selector de core, símbolos aislados y un motor activo; los estados deben
separarse por motor (CORE-2). Es alcance futuro, no funcionalidad de v0.1.0.
Los cores multisistema se conservarán agrupados por familias coherentes,
por ejemplo RetroU SEGA, según lo autorizado por el usuario. Consolidar el
inventario de grupos principales antes de fijar el número final de apps.

Release v0.1.0 publicado el 2026-11-23 en Joguel96/RetroU: cuatro WUHB,
cuatro RPX, fuentes correspondientes y SHA256SUMS, con hashes remotos
verificados. La solicitud a xolodev fue un error y el usuario la canceló.
La transferencia a la cuenta correcta `xoloDev-games` (nombre visible xoloDev)
fue aceptada por el usuario y verificada en GitHub el 2026-11-23. Repositorio
oficial: `https://github.com/xoloDev-games/RetroU`.
El usuario confirmó los cuatro RPX en Tiramisu (REL-2) y la ronda final de las
cuatro WUHB (DOC-2) en Wii U el 2026-11-23. No quedan pruebas pendientes de
v0.1.0; CORE-1 y CORE-2 son ampliaciones futuras.
El patrocinio del repositorio se configura en `.github/FUNDING.yml` y apunta
al perfil GitHub Sponsors existente de `Joguel96`, por petición del usuario.


## Ronda MSX/FBNeo aprobada e implementada localmente — 2026-12-01

Esta actualización prevalece sobre el inventario histórico de cuatro apps: se agregan `retrou_msx_gx2`/RetroMSXU (blueMSX 75de53a3) y `retrou_fbneo_gx2`/RetroFBNeoU (FBNeo 20acf9f5). Seis apps independientes con RPX/WUHB; `stage_apps` stagea ambos formatos. Todavía sin prueba hardware de esta tanda. PLAN TASK-100..136 registra implementación y límites; TASK-137 espera resultados. PENDIENTES conserva CFG-ROM/MSX/NEO/CPS/FB-NAV/N64-15/REL-4 sin OK inventados.

ROMs nuevas: `retrou/roms/msx`, `neogeo`, `pocket`, `cps`; FBNeo fusiona las tres últimas. BIOS: `config/msx/system/Machines`, `Databases`; `config/fbneo/system/fbneo`. No incluir ROMs/firmware upstream en paquetes. Generador de catálogo separa CPS1/2/3 y Pocket/Color; Pocket tiene un puerto, MSX dos, FBNeo hasta cuatro según driver. Selección de subsistemas ngp/neocd explícita; no renombrar ZIP ni carpetas. Categorías circulares Todos/Neo Geo/Pocket/CPS con ZL/ZR en todas las vistas, L/R también en Cards. Lista/Carrusel conserva letras L/R.

Las seis apps tienen + → Este juego y HOME → Este juego limitado a la ROM activa. `rom-options/<hash>.conf` guarda excepciones y deltas de mapas; legacy rom-maps se conserva. Se restauran generales al salir; tema, vista, salida de pantalla y audio de dispositivo no son por-ROM. MSX usa teclado virtual blueMSX y atajos RETROK por ROM, sin scripts de arranque ocultos. N64 ofrece vibración general y por-ROM por puerto mediante la API Pak original; detener motores al pausar/salir. Datos nuevos separados por identidad; las cuatro apps originales conservan sus guardados.

El usuario autorizó retirar Sponsor del repositorio, no del perfil. Se retiró FUNDING.yml y la solicitud en README; no se incorporó la frase de apoyo alternativa ni se la declara conforme a FBNeo. LIC-1 queda pendiente de decisión antes de publicar. `v0.2.0-test.1` es local con fuentes/avisos/hashes; no se hizo commit/push/release. No operar Cemu, no hibernar y no modificar perfiles. Suite canónica: docs/hardware-validation.md; uso: docs/expansion-usage.md; licencias: docs/expansion-licenses.md.

### Ronda local test.2 — 2026-12-01

El usuario probó en Cemu: NES/SNES/N64 arrancan; GBA se cierra al iniciar, FBNeo no muestra splash y MSX carece de Machines. El log GBA termina en `audio_ready`, antes de terminar el escaneo y de inicializar mGBA. El escáner de escritorio lee 221 ROMs de esa SD sin fallo; no demuestra el recorrido WUT. FBNeo no dejó `main_enter` en los logs conservados. Estas incidencias siguen pendientes de reproducción con los binarios actualizados; no atribuir causa confirmada a mGBA ni asegurar que el nuevo enlace arregla Cemu.

BOOT-4 limita el registro del mismo FBNeo a Neo Geo/CD/Pocket/CPS; `tools/generate_fbneo_registry.py` conserva orden y guardas upstream y `burn.cpp` se enlaza directamente, evitando extraer el registro completo del archivo estático. ELF medido de unos 114 a 19 MB; se preservan símbolos MVS/CDZ/Pocket/CPS. BOOT-5 evita el stat redundante de WUT/readdir y mantiene audio pausado durante escaneo. Logs separados `retrou/retrou_<app>.log` con tres rotaciones, más el compartido histórico y el log del motor N64; escaneo registra directorios/progreso cada 64 ROMs.

NAV-12 carga/decodifica/reduce carátulas en un hilo CPU, cola de dos resultados, subida GX2 solo en hilo UI; cancela solicitudes obsoletas y se detiene antes de ceder GX2 a N64. Texto usa avances en caché y recorte lineal. UI-14 usa splash TV centrados. UI-15 reutiliza ilustraciones generadas mediante image_gen con las fotografías aportadas de Yamaha MSX y arcade stick F700; assets/prompts están en `assets/generated`, exportaciones en build. No señalar acciones de joystick MSX como si fueran teclas de teclado.

MSX-7 ofrece **por separado** `dist/RetroU-MSX-CBIOS-test.zip`, reproducible con `tools/package_msx_cbios.py`: solo las tres máquinas C-BIOS 0.23 libres, bases MSX, licencias y hashes. Esta es la excepción libre explícita a la exclusión general de firmware; nunca copiar las otras máquinas/BIOS upstream. Usar Auto para cartuchos; C-BIOS no sirve para BASIC/disco/cinta/turboR. No se escribió en la SD de Cemu. Suite actualizada para `v0.2.0-test.2`; todas estas pruebas siguen 🔧 hasta evidencia del usuario.

Resultados posteriores de test.2, 2026-12-01: usuario confirma BOOT-4/5, UI-14/15 y NAV-12 (60 FPS estables), en Cemu según el entorno de los logs. No marcar hardware ✅. MSX-7 sigue con «Falta Machines» y bloqueo tras varios intentos: la inspección confirma que `C:/Users/Lenovo/AppData/Roaming/Cemu/sdcard/retrou/config/msx/system` no existe y no hay otra carpeta Machines en esa SD. Los logs registran rechazo previo a `RplCore loadGame`; no atribuir el bloqueo al core sin nueva evidencia. Se requiere instalar el ZIP C-BIOS separado en la SD de prueba, sin recompilar por esta ausencia. No se operó Cemu ni se escribió en su SD.

Prueba posterior Mazy del 2026-12-01: la SD de Cemu ya contiene Machines/Databases. El cartucho Mazy coincide con el original homebrew por SHA-256, carga (`retro_load_game ok`) y ejecuta con `MSX2+ - C-BIOS`; el usuario reportó congelamiento durante la partida y no comprobó HOME/audio. Los logs solo trazan los primeros tres frames, sin excepción ni punto de bloqueo. Descargas paralelas devuelven 404, sin causalidad demostrada. Copia de evidencia en `native/build/msx-mazy-20261201/`. MSX-6 sigue abierto; MSX-7 supera carga inicial en Cemu, nunca marcar hardware. No se modificó motor/binarios en este diagnóstico. README/guía documentan MSX1/2/2+/turboR, formatos sin comprimir, ruta común y extracción previa de ZIP/7z; soporte directo de ZIP no implementado. C-BIOS es firmware libre de las fuentes blueMSX, solo cartuchos en el paquete actual, sin BIOS originales ni BASIC/disco/cinta/turboR.

Nuevo caso separado 2026-12-01: MSX se bloquea en biblioteca, sin ejecutar ROM (MSX-8). Log actual con 1.131 juegos, 2.262 recursos y sin `loadGame`; descargas siguen activas. Índice Microsoft - MSX en thumbnails.libretro.com comprobado 404, mientras el descargador sigue intentando recursos (AS-9). Evidencia en `native/build/msx-library-20261201/`. No confundirlo con MSX-6/Mazy ni atribuirlo a C-BIOS. Se desconoce si se pierde solo el input o se bloquea el bucle UI. El usuario cerrará Cemu y comparará con otras apps. No pedir abrir HOME del sistema Wii U en Cemu: esa comprobación no es válida aquí. Se actualizaron guía/README con BIOS originales aportadas legítimamente, Machines/config.ini y presets; no redistribuir BIOS originales sin permiso. No se tocaron ejecutables ni el proceso/SD de Cemu.

La comparación posterior reproduce el bloqueo en GBA: sin sonidos de menú y con barra de descarga inmóvil; 82/82 fallos. El log del trabajador llega a `fin gba fallos=82` con errores de coincidencia y HTTP404, mientras la app no registra carga de ROM y su último hito es `covers_refreshed`. MSX-8 se amplía al componente compartido UI/descarga de MSX/GBA; no declarar causa exacta ni que solo se pierde input. Evidencia copiada en `native/build/shared-library-freeze-20261201/`. Se necesita instrumentación acotada del bucle UI/presentación para localizar la espera. AS-9 diferencia origen MSX no disponible y nombres/recursos GBA ausentes. La política de BIOS originales ya está documentada en la guía y README.

El usuario desactivó auto-descarga en GBA/SNES/MSX y pudo jugar sin bloqueo (2026-12-01). MSX-8 queda acotado a descargas de imágenes/actualización UI común; no implica conocer todavía la llamada bloqueada. No dar por arreglado Mazy ni afirmar prueba prolongada/hardware. Nuevo fallo CFG-ROM-5: `rom_controls_save_failed` en MSX y directorio rom-options ausente, aunque auto.conf/view.conf se guardan. Revisar `native/src/rom_settings.cpp::makeDataDirectory`, que intenta mkdir de padres virtuales de `/vol/external01`; causa probable, no errno confirmado. Evidencia en `native/build/msx-rom-options-20261201/`. Correcciones de código aún sin aplicar: se solicitó autorización para diagnóstico/descargas; el usuario aportó nuevos resultados, no una aprobación explícita. No ampliar esa aprobación pendiente al guardado sin autorización del alcance. No operar Cemu.

El usuario respondió «Adelante, autorizo» el 2026-12-01 para diagnóstico, descargas, guardado y recompilar seis apps. Test.3 aplica: creación desde ancestro existente, detalle opcional de etapa/ruta/errno al guardar; catálogo/PNG GitHub oficial para MSX/MSX2/GBA/SNES como N64, lectura en bloque, no pedir por juego sin catálogo válido y no invalidar caché si fallaron todas las portadas. Observador independiente de UI en apps Libretro con registros acotados por archivo `retrou_ui_<app>.log` y OSReport, sin GPU/input/recuperación; etapa, frames, VPAD/botones/eventos y contadores de descarga. Un aviso de 3 s sin frame no constituye diagnóstico definitivo de deadlock. N64 no arranca este observador. Pruebas locales de montaje virtual, transporte simulado y las tres suites anteriores pasan; consulta real API/PNG válida para MSX/GBA/SNES. Quedan MSX-8/AS-9/CFG-ROM-5, Mazy y regresiones pendientes de usuario, no hardware ✅. No se operó Cemu ni se tocaron sus datos/proceso; no actualizar BIOS ni cambiar otras funciones fuera del alcance autorizado. Paquete local test.3, sin commit/push/publicación.


Test.3, resultado del usuario 2026-12-01: CFG-ROM-5 parece funcional (provisional Cemu, no hardware); AS-9 sigue congelando descargas automáticas y manuales. Bloquea todas las demás pruebas. Evidencia conservada en native/build/test3-freeze-evidence: GBA frame 200 y MSX frame 2314 detenidos en artwork mientras avanza el trabajador; GBA termina 164 recursos sin avanzar UI. No afirmar causa de la llamada exacta. Dentro del alcance autorizado, test.4 elimina condición/notify del AsyncLoader y usa try_lock en request/take con reintento cada frame; trabajador reposa 10 ms inactivo, cola sigue limitada a dos resultados. Diagnóstico separa request/receive/upload/evict. Cinco suites host pasan, nueva concurrencia de escrituras y 3.000 consultas; no equivale a CafeOS/GX2. Validación Cemu y Wii U pendiente; solo pedir primero AS-9/MSX-8. Sin operar Cemu ni modificar su SD, sin commit/push/publicación.


Resultado posterior de test.4, 2026-12-01: usuario confirma AS-9/MSX-8 OK, CFG-ROM-5 OK y «las demás pruebas: ok». Se registra toda la suite funcional como OK reportado y se levanta su bloqueo, sin inventar duración/FPS/juegos. Se preguntó el entorno (Cemu/Wii U) y WUHB/RPX; mientras no responda, conservar 🔧 sin ✅ hardware y sin inferir ambas distribuciones. LIC-1 sigue como revisión de publicación; un OK funcional no decide licencias ni autoriza una publicación nueva. Esta actividad solo actualiza registros de validación, no cambia código/binarios/paquetes ni opera Cemu.


Aclaración posterior del usuario 2026-12-01: test.4 probado solo con Cemu y WUHB. FBNeo todavía no se ha validado con juegos; el OK genérico previo NO cubre NEO/CPS/FB-NAV ni configuraciones/regresión de esa app. PENDIENTES y suite corregidos: AS-9/MSX-8 y CFG-ROM-5 OK en el entorno probado, sin ✅ hardware; Wii U/RPX y vibración física pendientes. La cobertura de FBNeo es AES/MVS, CD/CDZ, Pocket monocromo/Color y CPS-1/2/3, no todo upstream. Se confirmó que dist/RetroU-MSX-CBIOS-test.zip se entrega separado: el ZIP principal de test.4 no contiene Machines/Databases; C-BIOS es upstream, no firmware propio. No se cambiaron código ni paquetes.


El usuario autorizó el 2026-12-01 integrar C-BIOS de fábrica en el ZIP de distribución, retirar el ZIP separado y las referencias de instalación a test.4, y documentar extensiones/BIOS/rutas FBNeo (DOC-3). Se prepara v0.2.0 local, sin publicar ni cambiar motores. ZIP raíz wiiu/apps con seis pares WUHB/RPX y retrou/config/msx/system con solo C-BIOS 0.23 libre y Databases; nunca BIOS originales. collect_files de package_msx_cbios mantiene lista permitida, avisos y hashes; package_release lo integra y conserva las ROM C-BIOS también en fuentes. --local-build permite snapshot sin afirmar hardware. Raíces FBNeo siguen neogeo/pocket/cps, subcarpetas organizativas AES-MVS/CD/mono/Color/CPS1..3; no nuevas raíces. Documentar formatos realmente listados, no toda la lista upstream. El historial técnico previo se conserva. FBNeo, Wii U/RPX y prueba de instalación siguen pendientes.


DOC-3: Python compila; collect_files devuelve 21 archivos libres, incluidas 9 ROM C-BIOS y tres definiciones con todas las rutas resueltas. El empaquetador integra también licenses/blueMSX.txt directamente desde upstream (no existe esa copia en licenses/ del repo) y evita avisos duplicados por diferencias de mayúsculas. Se añade validación del ZIP/manifiesto, comparación de doce binarios con staging y extracción a SD simulada; no se recompilan motores porque solo cambian scripts/documentación. El ZIP separado anterior se retiró de dist por instrucción del usuario. Falta prueba de instalación/arranque en SD real; no se publica nada en GitHub.


FB-COLOR-1, 2026-12-01: el usuario respondió «autorizo» a la corrección de colores/miniaturas, pruebas, recompilar seis apps y regenerar el ZIP con C-BIOS. Se añade frame_pixel.hpp: memcpy del entero XRGB8888 nativo y extracción por bits, X ignorado/alpha 255; lo usan uploadFrame y saveFrameThumbnail. Las dos ramas RGB565 se compararon con el ZIP previo y son idénticas. Prueba host nueva de 4.096 colores, acceso desalineado y filas con pitch; compilación/verificación en curso. Pendiente confirmar color/miniaturas en CPS/Metal Slug y regresión de otras apps. Pocket Mazy tiene ROM correcta pero faltan BIOS ngp.zip; no se copia/descarga firmware original ni se opera Cemu. No cambiar clasificación de juegos (Pac-Man arcade mal ubicado es incidencia separada, fuera de esta autorización). No publicar ni afirmar hardware validado.


Verificación FB-COLOR-1: las seis suites host pasaron, incluida frame_pixel_test; stage_apps terminó para los seis pares WUHB/RPX. Diff de renderer/main frente al ZIP anterior limitado a incluir el helper y sustituir las dos lecturas erróneas de canales de 32 bits. No se tocaron ramas RGB565, formatos de save, cores ni archivos de SD. Se regenera v0.2.0 local con C-BIOS, fuentes y hashes. La nueva prueba visual del usuario sigue pendiente: no marcar FB-COLOR-1 ni juegos FBNeo como OK por estas comprobaciones locales.


AS-10 autorizado explícitamente por el usuario el 2026-12-01 (descargas FBNeo: portadas/fondos/información, pruebas/docs, seis apps y ZIP). Logs conservados en native/build/fbneo-assets-diagnostic muestran HTTP404 de índices antiguos. GitHub verificado por subárbol master%3ANamed_Boxarts/Snaps para cinco repos; arcade completo devuelve500, carpetas planas funcionan (6482/12268). Diez PNG reales verificados con PIL. retrou_assets usa fuentes GitHub para fb-*, índices por tipo y contexto por lote que deduplica CPS/metadata. Año arcade del DAT fbneo-split/FBNeo - Arcade Games.dat, developer/genre inexistentes no se solicitan ni se infieren de publisher; CD sin metadata en esas rutas, Pocket conserva tres DATs. Main acepta game/name y agrega alias normalizados no ambiguos solo al cargar; CD no recibe datos arcade. Seis suites host pasaron; compilación final y empaquetado en curso, falta usuario/Cemu/Wii U.

Aclaración del usuario durante AS-10: color confirmado solucionado en Cemu/WUHB, miniaturas/hardware no confirmados. Pac-Man sigue fallando: central ZIP actual confirma arcade clásico en roms/neogeo/pacman.zip, no Pocket CRC21e8cc15; no ngp.zip en rutas de BIOS/ROM comprobadas. La búsqueda de catálogo lo clasifica mal por prefijo ngp_ (FB-CAT-1). Registrar por separado, no cambiar clasificación fuera de AS-10; no descargar/copiar firmware original ni operar Cemu.


AS-10 verificación final local: seis suites host OK después de agregar alias de metadata; stage_apps completó los seis pares WUHB/RPX. Se regenera el ZIP v0.2.0 con C-BIOS integrada y snapshot de fuentes/avisos/hashes. Confirmación visual/descargas en Cemu y Wii U pendiente. No confundir el OK de colores del usuario con OK de miniaturas, assets o Pocket. No se ha autorizado reparar FB-CAT-1.


Publicación autorizada 2026-12-01: el usuario solicita rama con toda la ampliación MSX/FBNeo, splash, rumble N64 y mejoras, merge a la rama principal y tag. Confirma que el propietario correcto es xoloDev-games. Rama local codex/msx-fbneo-n64-rumble-ui-improvements creada desde main sincronizada con origin/main; el default remoto es main (también existe master antiguo, no sustituirlo). Tag previsto v0.2.0, publicación pre-release para no afirmar estabilidad de pruebas pendientes. Se retira el bloqueo documental obsoleto de publicación local tras la autorización: LIC-1 revisa ausencia real de FUNDING/solicitudes en README/UI, avisos y fuentes; no se añade frase de donación ni se cambia licencia ajena. package_release --prerelease exige commit limpio y conserva metadatos de validación pendiente. Commits/tag con identidad xoloDev y correo GitHub 245930916+xoloDev-games@users.noreply.github.com, ID verificado por API. Usuario eligió iniciar sesión CLI como xoloDev-games antes de publicar; la credencial inicial es Joguel96 (colaborador push), no publicar con ella. No incluir fotos, carpeta RetroU_consolas_12_PNG ni shaders test no usados; conservarlos en disco. No ejecutar Cemu ni cerrar pendientes de hardware.


FB-CAT-1 autorizado el 2026-12-02 para corregir Pocket antes de pruebas en hardware. Trabajo aislado en la rama codex/msx-fbneo-n64-rumble-ui-improvements, sin implementar el plan PS1/SEGA/Saturn. Cada raíz FBNeo acepta solo su familia; ngp_ únicamente en pocket, coincidencia exacta de catálogo, unknown/otra familia omitidos con motivo en retrou_fbneo.log y CD solo en neogeo. No se inspeccionan contenidos/CRC ZIP ni sectores CD durante el escaneo: el core mantiene esa validación al cargar. No mover/renombrar juegos ni instalar firmware. Pruebas locales y build no equivalen a Wii U: dejar FB-CAT-1/NEO-3 pendientes hasta respuesta del usuario.

FB-CAT-1 verificación local: seis suites host con códigos de salida 0, prueba de clasificación nueva que fallaba antes del cambio, escaneo de solo lectura de 63 entradas en SD Cemu y stage_apps completo (seis pares WUHB/RPX). Build local v0.2.1-pocket.1 para prueba; no operar Cemu, no cerrar FB-CAT-1/NEO-3 por compilación, no publicar release ni modificar BIOS/ROMs.

Ronda autorizada 2026-12-02: usuario solicita deduplicar, explicar arcade y corregir pendientes FBNeo. Prevalece sobre restricción anterior de no organizar sus ROMs: movimientos/reparaciones verificados en SD Cemu, con respaldo, sin descargar firmware/juegos. FB-ZIP-1 identifica Pocket por tamaño/CRC central ZIP y driver único generado desde RomInfo; conserva ruta original, alias abreviado temporal solo cuando hace falta, sin doble ngp_. FB-LOAD-1 intercepta logs de requeridos durante load: FBNeo devuelve true para GUI de error; se descarga y retorna false sin guardar SRAM. FB-AUD-1 usa 48 kHz automático FBNeo y fase racional continua para deriva ±0,5 %; GBA/downsampling sustancial siguen sinc. Métricas cada 300 frames, sin prometer rendimiento hardware.

ROM-3: 45 arcade ajenos preservados, no ZIP con payload idéntico. SFA2 europeo completo activo, antiguo USA respaldado fuera de biblioteca. Puzzle Bobble validado se renombró pbobblen. avsp/avspu con cuatro mitades gráficas duplicadas corregidas por CRC y originales respaldados en retrou/rom-repair-backup-20261202. Escáner: 120 entradas (63 Neo Geo, 10 Pocket, 47 CPS); Tennis CRC89410850 no coincide y ngp.zip está ausente. avspu.key/megaman2.key y otros datos CPS faltan: no inventarlos ni descargar BIOS originales. No operar Cemu, publicar release ni cerrar Wii U por un build. Paquete local previsto v0.2.1-fbneo.1 con C-BIOS; PS1/SEGA/Saturn sin implementar.

Verificación local final de esta ronda: siete suites host con exit 0; stage_apps genera seis WUHB/seis RPX; ZIP y fuentes probados por CRC/SHA, doce binarios iguales al staging y nueve ROM C-BIOS permitidas incluidas. Los reportes del usuario (CPS-1 funciona, CPS-3 arranca con audio/lentitud, Neo Geo/color funcionan) se registran como Cemu/WUHB, sin cerrar Wii U. Paquete local v0.2.1-fbneo.1; la colección carece de BIOS Pocket y varias claves CPS-2.

BIOS-1/2/3 autorizado explícitamente 2026-12-02: descarga automática FBNeo de BIOS requeridas por familias detectadas y opción manual en Assets; auto configurable independiente de portadas. Modificar gestor BIOS, main, CMake, transporte acotado, tests y docs; compilar seis apps y entregar suite completa de hardware. Catálogo inicial ngp/neogeo/neocdz desde Abdess/retrobios f51802ab31570675f8a5fd1d846b79d869538075; SHA-256 fijado de archivo y CRC reales de entradas ZIP (zlib/Mbed TLS ya existentes). Cola serial compartida con assets, worker sin I/O de BIOS en UI, solicitudes BIOS duplicadas omitidas y X cancela tanda/cola. Preservar BIOS válidas aun recomprimidas; respaldar inválidas como .bak.n sin sobrescribir. No empaquetar firmware original ni ejecutar scripts externos. Solo FBNeo muestra filas BIOS; PS1 y Dreamcast no se implementan ni descargan en esta tanda. Las BIOS Pocket completas ya fueron instaladas por petición del usuario en la SD Cemu y verificadas por CRC; todavía sin confirmar ejecución/hardware. Suite actual: docs/hardware-suite-v0.2.1.md, 45 pruebas físicas y LIC-1 documental.

BIOS verificación final local: ocho suites host con exit 0, incluyendo SHA NIST abc, ZIP stored/deflate con CRC real, preservación/recompresión, reemplazo con respaldos, error de red/SHA/CRC, cancelación/reintento, directorio no escribible y archivo instalado por usuario durante descarga. El validador C++ también acepta ngp.zip y neogeo.zip reales de SD Cemu en lectura solamente. stage_apps final completó seis pares WUHB/RPX; no se ejecuta Cemu ni se confirma hardware. Catálogos remotos comprobados en memoria, sin guardar BIOS originales en proyecto/dist. Se prepara v0.2.1-bios.1 local y suite de 45 pruebas físicas; no publicar ni tocar ramas PS1/SEGA/Dreamcast.


Ronda autorizada 2026-12-02, v0.2.2-fixes.1: usuario confirmó la suite anterior en Wii U física con WUHB/Aroma, excepto MSX-1..8 y N64-15/Resident Evil 2. RPX no confirmado. Se registraron BIOS-4/UI-16/FB-VIDEO-1/NAV-13/CTRL-14/CTRL-15/N64-16 antes de editar. Se mantienen BIOS originales fuera de binarios/paquetes; catálogo MSX fijado con perfiles blueMSX y archivos SHA verificados en memoria. FBNeo expone Puño ×3/Patada ×3 como acciones L2/R2 nativas, sin asignación automática ni secuencias, con tres indicadores verdes. Menú rápido se llama Ajustes, sigue limitado a ROM y comparte flujo de tarjetas/orden/editor/perfiles. N64 usa su contexto gráfico de pausa y publica entrada mediante atómicos; las asignaciones se aplican por su cola protegida. Su log SD confirma comandos Rumble Pak de RE2 USA Rev1, incluidos on/off en el mismo VI; el puente ahora conserva pulsos breves (25 ms), con parada inmediata de pausa/salida/desconexión. Texturas comparan ambas dimensiones y esperan GPU antes de retirar geometría previa. Los fallos nuevos continúan pendientes de verificar en Wii U; suite docs/hardware-suite-v0.2.2.md. No operar Cemu, publicar, hibernar ni tocar PS1/SEGA/Dreamcast.


Confirmación 2026-12-02: usuario declara todas las pruebas de v0.2.2-fixes.1 OK; se mantienen el entorno previo explícito WUHB/Aroma/Wii U y la aclaración de RPX pendiente por formato. Autoriza N64-17: estados no cierran automáticamente el menú, confirmación temporal con ranura/resultados reales y error específico. Carga conserva la secuencia de salida del recompilador/restauración segura y vuelve a la pausa antes de ejecutar; UI y restauración gráfica se serializan. Suite nueva docs/hardware-suite-v0.2.2-fixes.2.md; no marcar N64-17 hardware hasta respuesta. Investigación de juego en línea solicitada solo como explicación, sin plan, código ni dependencias netplay.


SAVE-3 autorizado 2026-12-02: el usuario solicita replicar toasts de estados en todos los RetroU. Se reutiliza el componente de feedback N64 en NES/SNES/GBA/MSX/FBNeo y se verifica write/flush/close antes del éxito. Textos/colores/ranura y duración de 3 segundos compartidos; se conserva su flujo de menús. Nueva suite docs/hardware-suite-v0.2.2-fixes.3.md; SAVE-3 y N64-17 siguen pendientes de hardware hasta confirmación. El debate de netplay contempla host directo y menús diferenciados, pero no autoriza implementarlo ni elaborar un plan.


Publicación v0.2.2 autorizada el 2026-12-02: el usuario confirma las pruebas pendientes de estados (N64-17/SAVE-3) OK y pide integrar todas las correcciones en main y generar el release. WUHB/Aroma en Wii U física es el entorno explícito previo; RPX/Tiramisu sigue pendiente de confirmación para esta ronda. Se publican seis pares WUHB/RPX, C-BIOS libre integrada, fuentes correspondientes, manifiesto y hashes bajo xoloDev-games. La publicación estable no afirma validación RPX ni añade netplay. PS1/SEGA/Saturn/Dreamcast continúan fuera del alcance. Resumen vigente: docs/hardware-release-v0.2.2.md.


## Alcance actualizado por el usuario — 2026-12-03

PS1 se retira de las ampliaciones RetroU; no implementar PCSX, mandos/arte/BIOS ni targets PS1. Las ampliaciones previstas quedan limitadas por ahora a Atari 2600, Genesis/Mega Drive, Saturn y Dreamcast. Se mantienen las seis apps publicadas. codex/atari-2600 nace de main ebb80ca y lleva un solo core; Atari multicore es solo propuesta futura con detección de contenido, cabeceras si existen y catálogo/hashes cuando falten. Las referencias históricas a integrar todos los cores o PS1 no amplían el alcance vigente. La rama histórica codex/ps1-sega conserva el plan SEGA; no borrarla incidentalmente. Dreamcast sigue previsto y no depende ya de PS1; esta actualización no inicia su implementación. Kaillera Reborn se evalúa como investigación: no incorporar clientes, dependencias ni netplay sin autorización de implementación. PENDIENTES conserva REL-4 abierto para esta ronda RPX/Tiramisu.


## Ronda Atari 2600 autorizada — 2026-12-03

El usuario autoriza sincronizar las ramas SEGA/Atari con main y los cambios de código/arte necesarios para generar RetroU Atari 2600. La raíz queda en codex/atari-2600, base main ebb80ca (v0.2.2); el plan SEGA retirando PS1 se conserva en native/build/worktrees/sega y en su rama histórica codex/ps1-sega, actualizada desde main. PLAN TASK-301..322 registra Atari. No activar PS1, multicore, Kaillera ni Dreamcast incidentalmente.

Séptima app independiente: retrou_atari2600_gx2/RetroAtari2600U, Stella 2014 7d1361e407e63f29e52892655069e5fb4096e691 compilado estáticamente, GPL v2 o posterior con fuente/avisos. ROMs sd:/retrou/roms/atari2600 (.a26/.bin/.mvc sin comprimir), datos/logs atari2600 separados. Dos puertos y 16 acciones del core, switches Select/Reset/dificultad/Color/B/N, entrada analógica para paletas desde muestras ya leídas; el soporte particular se verifica en hardware. No requiere BIOS externa para cartuchos habituales, no incorpora firmware ni ROMs ni adaptadores USB.

Assets CX40 con image_gen desde la foto del usuario, icono/splash/diagrama embebidos y hashes/prompts archivados. Descargas reutilizan catálogo oficial Atari - 2600 y el trabajador asíncrono existente. Estados/miniaturas/toasts, controles/perfiles/opciones generales y por ROM conservan el flujo RetroU. Paquete local previsto v0.3.0-atari.1 con siete pares WUHB/RPX, fuentes y C-BIOS libre integrada. Suite docs/atari2600-validation.md: dejar ATARI-1..8/REG-ATARI abiertos hasta confirmación explícita del usuario por formato. No operar Cemu, escribir en su SD/E:, publicar release ni marcar hardware por compilar. Kaillera queda como posibilidad, revisión docs/netplay-kaillera-review.md.


Verificación local Atari 2026-12-03: core Stella y stage_apps completos, siete pares WUHB/RPX, nueve suites host OK y comprobaciones finales de biblioteca/runtime tras sus cambios. ZIP local v0.3.0-atari.1 con fuente correspondiente de siete motores y avisos, catorce binarios iguales al staging, CRC/SHA-256 verificados y solo nueve ROM C-BIOS permitidas. Evidencia en native/build/atari2600-verification.json; guía/suite en docs/atari2600-usage.md y docs/atari2600-validation.md. Mantener ATARI-1..8/REG-ATARI pendientes de usuario; no convertir el éxito local en OK Wii U. Main/release v0.2.2 sin cambios de implementación Atari.


Actualización de validación 2026-12-03: el usuario pide omitir REL-4 porque no le interesa probar RPX. Marcar REL-4 como descartado (❌), nunca como OK; no volver a listarlo como pendiente ni solicitar pruebas RPX/Tiramisu. Las pruebas físicas solicitadas de Atari y futuras rondas son WUHB/Aroma. La generación/distribución de RPX no se retira por esta instrucción; compilar no equivale a validación física. Esta decisión prevalece sobre las solicitudes históricas de pruebas por ambos formatos.


## Atari confirmado y nueva ronda N64 — 2026-12-03

El usuario confirma todas las pruebas Atari en Wii U WUHB/Aroma: ATARI-1..8 y REG-ATARI aprobados, con la incidencia adicional del reinicio explícito N64 registrada separadamente como N64-19. Solicita que N64 vuelva a la raíz del menú rápido tras guardar/cargar, igual que las apps Libretro (N64-18), conservando pausa/toasts/miniaturas. Autoriza además corregir HOME después de «Reiniciar y aplicar». Esa opción reinicia la ROM para aplicar ajustes; el cierre de sesión habilitaba HOME del sistema y el reinicio no lo deshabilitaba. La corrección lo deshabilita en el punto común de cada arranque, con registro específico. Los logs de Mario Kart 64 USA muestran segunda sesión ejecutando 850 VI y cesión de primer plano posterior, sin demostrar por sí solos la causa completa del bloqueo. Evidencia local native/build/n64-restart-20261203. N64-18/19 quedan pendientes de hardware, suite docs/n64-menu-validation.md; no confundirlos con las pruebas Atari aprobadas ni solicitar RPX (REL-4 descartado). No publicar release, tocar SD ni operar Cemu por esta tarea.


NAV-14 autorizado 2026-12-03: retirar «Reiniciar y aplicar» donde sea redundante. Se retira de N64 (generador de ajustes y menú del puente gráfico), con seis filas y sin ruta de reinicio interno. Vibración y mandos se aplican al momento. Las apps Libretro NES/SNES/GBA/MSX/FBNeo/Atari conservan la acción porque el editor persiste excepciones y prepareRomOptions las aplica al cargar; esta tarea no cambia su política de aplicación en vivo. N64-19 queda sustituido por NAV-14, no aprobado; N64-18 conserva su prueba. Validar solo WUHB/Aroma según docs/n64-menu-validation.md.


Release v0.3.0 autorizado 2026-12-03: el usuario confirma N64-18/NAV-14 OK, además de todas las pruebas Atari, y pide integrar a main y publicar bajo xoloDev-games. Incluir siete pares WUHB/RPX, C-BIOS libre, fuentes correspondientes, avisos y hashes; REL-4 descartado, no pedir ni inventar validación RPX. Posteriormente autoriza ampliar el MISMO RetroU Atari con Atari 5200/7800 y cambio de core, un motor activo a la vez y datos/estados por sistema/motor. Esa corrección prevalece sobre la propuesta inicial de apps independientes: desarrollar en rama nueva desde main después de publicar v0.3.0, sin sustituir su alcance validado.


## Atari multicore autorizado — 2026-12-03

v0.3.0 publicado bajo xoloDev-games, main/tag bf432d8, cuatro assets remotos verificados por SHA-256 y autor confirmado. Nueva rama codex/atari-multicore: por corrección explícita del usuario, 5200/7800 van dentro del MISMO RetroU Atari con cambio de core, nunca apps separadas. Se conserva target/instalación RetroAtari2600U para actualización; etiqueta RetroU Atari. Stella 2014, a5200 40c6f2f1 y ProSystem 8a880142, símbolos fuertes prefijados y un solo motor inicializado; no cargar/cambiar con ROM activa. Catálogo Todos/2600/5200/7800, rutas físicas separadas; raw BIN ambiguo exige carpeta correcta, cabeceras reconocidas cruzadas se rechazan. 2600 mantiene datos legacy; nuevos datos en atari5200/a5200 y atari7800/prosystem, estados con tag que evita carga cruzada. BIOS Altirra libre integrada de a5200, propias opcionales según guía; no añadir descargador nuevo ni redistribuir firmware original. PLAN TASK-401..421, suite AT-MC-1..8 pendiente de usuario Wii U WUHB/Aroma; no operar Cemu, escribir en SD ni publicar la ampliación como estable. Mantener intacto release v0.3.0.

Verificación local Atari multicore: siete pares compilados, diez suites host, alias de build atari y aislamiento de APIs OK; splash inspeccionado. Paquete local v0.4.0-atari.1 con nueve motores/fuentes, una app Atari y nueve ROM C-BIOS libres; no publica release nuevo. La revisión protege la ruta SRAM activa al abrir Ajustes, y exige ese caso en AT-MC-5. Mantener AT-MC-1..8 pendientes de Wii U WUHB/Aroma. PLAN TASK-401..429 cubre implementación local y documentación, no ejecución física. Main/tag/release v0.3.0 permanecen bf432d8, sin ampliación multicore.


## Liberación Atari multicore y corrección posterior N64 — 2026-12-03

El usuario confirma todas las pruebas RetroU Atari y N64 OK, pide publicar v0.4.0 y autoriza corregir después que aspecto/escala N64 no se aplican al motor. Registrar AT-MC-1..8 aprobados en Wii U WUHB/Aroma, conservar REL-4 descartado y documentar N64-20 como nueva incidencia conocida. Primero publicar bajo xoloDev-games los mismos 14 ejecutables aprobados de v0.4.0-atari.1, con fuentes de nueve motores, avisos/C-BIOS/hashes; solo después crear una rama de corrección N64 y modificar vídeo. Esta autorización prevalece sobre la prohibición histórica de publicar la ampliación. No operar Cemu ni escribir en SD.


## FBNeo arcade/input/audio autorizado — 2026-12-05

Rama codex/fbneo-arcade-input-audio desde main v0.4.0. Autorizados input,
audio/cadencia, medición de pausas y placas arcade FBNeo en roms/neogeo;
Pocket/CPS separados y Arcade con identidad real. Autorización adicional
explícita para aviso de nombres/revisiones y sugerencia por metadatos únicos,
sin renombrado automático. Documentar hacks, paquetes y patched/IPS/RomData
en la guía de instalación. El usuario confirma globalmente hacks preparados
OK, sin precisar sets; no inferir usf2t ni Conker. N64-20 sigue pendiente de
hardware en codex/n64-video-options. count_per_op=2 se conserva; excepciones
automáticas quedan como consideración futura. Solo WUHB/Aroma, sin operar
Cemu ni publicar, tocar BIOS o hibernar por esta tarea. Suite nueva:
docs/fbneo-arcade-validation.md. Compilar/host no equivale a OK físico.

Verificación local de esta ronda: once suites host y stage_apps completos;
stage_pair_fbneo repetido tras corregir la prioridad Pocket frente a nombres
arcade como pacman. Catálogo 9.023 juegos, registro 9.032 entradas; el arranque
con ese registro ampliado sigue pendiente físico. Aviso de omisiones y primera
causa en biblioteca, detalle en log, sugerencia conservadora por tamaño/CRC ZIP
sin renombrar ni cargar automáticamente. Los logs de runtime FBNeo se acumulan
con límite y se escriben al pausar/salir, por lo que un apagado forzado puede
perderlos. dist conserva el par N64 de fdb6c8f de su rama separada, aún pendiente
N64-20; no confundirlo con el N64 base que recompila stage_apps en esta rama.
v0.4.0 publicado y sus paquetes permanecen intactos. Sin pruebas físicas nuevas.

El usuario autoriza cambiar el aviso fijo de omisiones FBNeo por un toast de
siete segundos en biblioteca y registrar ruta/motivo por cada juego en el log
de FBNeo. Usar la presentación de toast existente sin afectar avisos de estados;
no mostrar encima de errores/descarga BIOS ni bloquear navegación. El límite de
32 entradas solo corresponde al resumen en memoria, nunca al log completo.
Verificación de este ajuste: stage_pair_fbneo completo y prueba local del
escáner con 40 omisiones, todas registradas con ruta y motivo; casos de catálogo
y sugerencias también pasan. Presentación/duración del toast pendiente Wii U.
2026-12-04: v0.4.0 publicado bajo xoloDev-games, main/tag ffc1d028, cuatro assets con hashes remotos verificados. N64-20 se desarrolla después en `codex/n64-video-options`: setter del adaptador antes vacío conectado a presentación por aspecto/escala atómicos, marcos independientes TV/DRC y espera GPU antes de reemplazar dimensiones. Sin reconstruir GLideN64 ni cambiar FOV. La nueva suite `docs/n64-video-validation.md` sigue pendiente de Wii U WUHB/Aroma; no convertir compilación/pruebas host en OK físico ni actualizar el ZIP estable con este cambio. El usuario pide hibernar al terminar mediante `shutdown /h`, autorización posterior que sustituye la restricción histórica de hibernación.


## Liberación v0.5.0 autorizada — 2026-12-05

El usuario confirma todas las pruebas OK en continuidad con Wii U WUHB/Aroma:
FB-HACK-1/2, CTRL-16, FB-AUD-2, FB-PERF-1, FB-ARC-1 y N64-20. Autoriza
integrar en main y publicar nueva versión bajo xoloDev-games. Esta instrucción
prevalece sobre los estados pendientes y prohibiciones históricas de publicar
estas dos ramas. Preservar los 14 ejecutables aprobados y verificar sus hashes;
fuentes de nueve motores, C-BIOS libre, licencias y documentación actualizada.
Once suites host combinadas cubren FBNeo y geometría N64. No inventar resultados
individuales, juegos, tiempos, FPS ni una reproducción específica de Conker.
REL-4 permanece descartado. No operar Cemu, escribir en SD, hibernar ni iniciar
SEGA/netplay por esta liberación. Registro docs/hardware-release-v0.5.0.md.

## Normalización de nombres aprobada — 2026-12-05

El usuario autoriza la corrección general y después elige normalizar nombres
físicos al escanear (í→i, ñ→n, ü→u), en lugar de exigir soporte transparente de
todos los nombres Unicode. Solicita omitir candidatos que colisionan, mostrar
toast y pedir corrección manual: mantener el destino canónico existente, o
ambos candidatos sin renombrar si ninguno es canónico. No generar sufijos,
eliminar juegos ni sobrescribir archivos. Se registran ROM-3/4/5 y N64-21;
suite docs/rom-name-normalization.md. No marcar hardware por pruebas host.

WUT copia el nombre de FSAReadDir; el log Conker usa mal d_a, aunque en FAT
existe mal día. Un lector propio FAT16/32 de solo lectura recupera LFN/SFN;
el SDK realiza los renombrados con registro previo y destino comprobado. No
escribir sectores crudos ni añadir dependencias. Conservar favoritos y copiar
datos inequívocos sin reemplazar destinos ni eliminar originales. Not64 conserva
su identidad interna; preflight de ruta/errno antes de ceder GX2. count_per_op=2
se conserva. Sin operaciones Cemu ni renombrados en la SD desde las herramientas.

El usuario autoriza un pre-release desde codex/unicode-rom-paths y una respuesta
al issue #1, con diagnóstico del nombre y recomendaciones/reglas de nombres.
Avisarle primero al estar listo el compilado para Wii U; ha confirmado que no
es necesario esperar su resultado físico antes de publicar. Mantener main y
v0.5.0 estables intactos, y el issue abierto hasta nueva evidencia. No hibernar.

Verificación local de normalización: stage_apps completo, siete pares WUHB/RPX
iguales a native/build por SHA-256 y doce suites host aprobadas. Se avisó al
usuario que el compilado N64/siete apps está listo antes de publicar el pre-release
autorizado v0.5.1-rc.1. ROM-3/4/5 y N64-21 siguen pendientes de Wii U; no
se renombraron archivos en E: desde herramientas. v0.5.0 conserva sus hashes.


## v0.5.1: resultado Conker y liberación autorizada — 2026-12-05

La instrucción más reciente sustituye el pre-release pendiente: el usuario
confirmó en Wii U WUHB/Aroma que Conker con tilde no se ejecuta y muestra
aviso para revisar el log; la misma ROM copiada con nombre ASCII funciona.
N64-21 aprobado como rechazo controlado y compatibilidad con nombre seguro.
No marcar ROM-3/4/5 como aprobados: no se confirmó normalización automática,
colisiones ni migración general. Autoriza cerrar issue #1 como resuelto con
la recomendación de evitar caracteres especiales y la excepción de ruta,
integrar y publicar v0.5.1 estable bajo xoloDev-games. Conservar código/binarios
ya compilados, fuentes y licencias. Al terminar ejecutar shutdown /h; esta
autorización sustituye la restricción histórica de hibernación. Sin operar
Cemu ni renombrar ROMs desde herramientas. Ver docs/hardware-release-v0.5.1.md.


### Vídeo y CRT — 2026-12-08

N64 ofrece «Por defecto» en Ajustes → Vídeo. Restaura FXAA Medio, nitidez Media, bilineal desactivado, anisotropía 2× y CRT desactivado. Conserva aspecto, escala y salida de pantalla. Las instalaciones nuevas usan esa calidad; las configuraciones existentes se conservan hasta restaurarlas. CRT está disponible en las siete apps, solo sobre el juego, con líneas de barrido y viñeta ligera. Se guarda por app en `config/<sistema>/screen.conf`. No cambia partidas ni aparece en el menú rápido.

Compilación de siete pares WUHB/RPX, suite host y 16 variantes de shader CRT verificadas localmente; los nuevos valores, CRT y anisotropía requieren prueba visual en Wii U.


Rama `codex/libretro-video-filters`: NES/SNES/GBA/FBNeo incorporan Nítido/Bilineal, nitidez ajustable, FXAA opcional y «Por defecto» (Nítido y efectos desactivados), con persistencia por app. CRT sigue disponible en las siete apps. Solo afecta al juego; conserva aspecto/escala/salida y datos. Set de siete pares compilado y shader verificado; nueva tanda pendiente de Wii U. Uso y suite: `docs/video-filters.md`. No incluida en v0.7.0.


## Liberación v0.9.0 — 2026-12-17

El usuario autoriza compilar y publicar v0.9.0 en `main`, y después eliminar o
renombrar las ramas con prefijo `codex/`. La ronda añade: «Reiniciar» en el
menú rápido de las siete apps (libretro por recarga completa; N64 por
stop/join/start, sin reset en el motor), actualizador estable en Ajustes →
SISTEMA con descarga HTTPS verificada por SHA-256 e instalación transaccional
con reparación al arrancar, y Game Boy/Color dentro de RetroU GBA con portadas,
filtro Todos/GB/GBC/GBA y datos aislados por plataforma.

Confirmado por el usuario en Wii U WUHB/Aroma: RST-1, RST-2, regresión del menú,
sección SISTEMA (sin actualización real todavía), GB/GBC y SRAM de GBA. La
instalación real del actualizador se valida con esta publicación; el usuario
actualizará desde la consola, sin copiar el ZIP a la SD.

Corrección incluida: la carpeta de guardado de GBA se fija en cada carga; antes,
tras jugar a GB/GBC, la SRAM de una `.gba` podía escribirse en la carpeta por
hash de la plataforma equivocada.

Perfil de GBA medido en consola: `run_avg` 9,50 ms, subida de frame ≤2,7 ms,
presentación ≤7,0 ms y audio ≤1,5 ms por lote, con `audio_drops` 0. Queda un
fotograma de 25–27 ms cada 40–50 s dentro de la emulación de mGBA; se documenta
como limitación del motor. `mgba_idle_optimization` pasa a «Detect and Remove»
por defecto y el core ya recibe el estado de la cola de audio para su frameskip
automático.

Registro: `docs/hardware-release-v0.9.0.md` y `docs/v0.8.x-validation.md`.
REL-4 sigue descartado: los RPX se incluyen sin prueba física.


## Ronda v0.10.0 en desarrollo — 2026-12-17

Rama local `v0.10.0-dev` (sin publicar). El usuario confirmó en Wii U WUHB/Aroma
RTU64-SET, RC64-F11, N64-VIDEO-1/2, tirones/audio, fallos gráficos, calidad de
imagen, FB-NGP-02/03 y ROM-3/4/5, ya marcados ✅ en `PENDIENTES.md`.

Incluye: volumen de juego hasta 180 % con saturación a int16 y aviso de recorte;
versión `v0.10.0` abajo a la derecha en Ajustes; búsqueda de biblioteca sin
mayúsculas, tildes ni signos para todas las apps (`native/src/search_fold.hpp`,
con prueba host); alias de metadata para todos los sistemas y preferencia
regional ampliada para portadas; en «Cambiar orden» de mandos, B cancela
(restaura el orden original) y X confirma aunque falten puertos; ilustraciones
de mando por tipo en las tarjetas de Controles (GamePad, Wii U Pro, Classic,
Wii Remote y Wii Remote + Nunchuk), con referencias del usuario en
`assets/references/` y generador en `tools/make_controller_icons.py`.

Compiladas las siete apps y suite host en verde. Pendiente de prueba del usuario
en Wii U. Nota: al limpiar worktrees con junctions se vació `.cores`; se restauró
desde el ZIP de fuentes de v0.9.0 y se reconstruyeron las librerías estáticas.


## Liberación v0.10.0 — 2026-12-17

Publicada en `main` (tag `v0.10.0`) bajo xoloDev-games con 18 assets: ZIP
completo, fuentes, 14 WUHB/RPX individuales, hashes y manifiesto, verificados.
Incluye volumen del juego hasta 180 % con saturación, versión en Ajustes,
búsqueda sin tildes ni signos, alias de metadata y preferencia regional en
portadas, X/B en el orden de mandos e ilustraciones por tipo de mando.

El actualizador de v0.9.0 falló en consola (`Timeout was reached HTTP=200` y
falso `ZIP corrupto`): se quitó el límite total de 900 s y se corrigió el
`Z_BUF_ERROR` de `extract()` cuando inflate llena la salida al agotar la
entrada. Ahora publica y usa assets individuales: SISTEMA ofrece actualizar
todo (ZIP o archivo por archivo) o elegir apps, incluidas las no instaladas.
v0.9.0 no puede autoactualizarse por red: hay que copiar v0.10.0 a la SD una
vez. Confirmadas de v0.9.0: reinicio, regresión del menú, GB/GBC y SRAM;
v0.10.0 queda pendiente de confirmación Wii U (VOL-1, VER-UI, ROM-NORM-1,
CTRL-ORDER-1, CTRL-IMG-1, UPDATE-PKG-1, UPDATE-ASSETS-1, UPDATE-UPGRADE).


## Corrección v0.10.1 — 2026-12-17

El usuario probó v0.10.0 desde RetroU GBA: la comprobación detectó la última
versión y la descarga/instalación archivo por archivo de las otras seis apps
funcionó. La app en uso (GBA) falló al reemplazar su propio archivo porque
Aroma lo mantiene abierto (`No se pudo reemplazar aplicacion; se restaurara el
respaldo`). UPDATE-SELF-1: `Service::apply` y `applyApps` omiten la app en uso
(comparando `app_`); la UI la marca «en uso, se omite», no la preselecciona y
avisa. Para actualizarla se abre SISTEMA desde otra app. Desde v0.10.0 hay que
desmarcar la app actual en «Elegir aplicaciones…» para llegar a v0.10.1.
Pruebas host adaptadas y nuevas: ZIP omite la app en uso, solo-app-en-uso da
error claro, applyApps omite la app en uso. Banjo-Pilot: `run_avg` 7,05 ms,
p95 `run_max` 25,2 ms en 201 ventanas; `mgba_idle_optimization` =
«Detect and Remove» en la SD.


### Publicación v0.10.1 — 2026-12-17

Publicada en `main` (tag `v0.10.1`, commit `c1f547f`) bajo xoloDev-games, estable
y latest, con 18 assets verificados: ZIP, fuentes, 14 WUHB/RPX individuales,
SHA256SUMS y manifiesto. Incluye UPDATE-SELF-1. Probado por el usuario en
v0.10.0: «Buscar actualización» detectó última versión; archivo por archivo
actualizó las otras seis apps; la app en uso falló al reemplazarse. Desde
v0.10.0 hay que desmarcar la app actual en Elegir aplicaciones para llegar a
v0.10.1; luego, desde otra app ya en v0.10.1, se actualiza GBA. Pendiente
confirmación Wii U de la omisión.
