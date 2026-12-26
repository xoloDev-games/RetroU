# Contexto activo

## N64 online (NET-13) implementado y build de prueba (2026-12-26)
- Implementado stack online propio de N64 (`native/src/n64/n64_netplay.{hpp,cpp}`,
  `n64_session`, `n64_states`, `n64_frontend_core` y UI/menu N64 en
  `gx2_core_test_main.cpp`/`n64_video.cpp`): salas desde `X → Partida online`,
  host/guest, hasta 4 jugadores por puertos locales, reparto dinámico con
  `SlotRemap`, espectador único, unión en caliente con sincronización de
  estado en memoria (~8,7 MiB), retardo de 3 VIs, handshake/huella/contraseña,
  expulsión/cierre/abandono, menú rápido online con pausa coordinada,
  detección de desync cada 120 VIs, guardados online aislados y UPnP/NAT-PMP
  host. `netplay_multi_session` admite pausa, peers conectados y chunks de
  estado de 4000 bytes (hasta 16 MiB); N64 compila con `RETROU_NETPLAY=1`.
- **No validado en hardware ni Cemu**: build de prueba para Discord con dos
  Wii U/Aroma, mismo build y ROM. Cemu no ejecuta N64 de forma fiable (el
  dynarec PowerPC de Not64 no se recompila en Cemu; con caché de shaders de
  Wii U copiada llega a `stage=10 ejecutando` pero queda en negro). El
  diagnóstico de arranque Cemu se revirtió y el parche quedó guardado en
  `native/build/n64-cemu-diagnostics.patch`.
- Build de prueba local `v0.13.0-dev.1` (prerelease/local-build) en
  `dist/releases/v0.13.0-dev.1/`; sin publicar en GitHub. Guía y checklist
  para testers: `docs/n64-netplay-validation.md`.

## Cierre FBNeo online y release v0.12.0 (2026-12-24)
- Online multi-peer de FBNeo validado por el usuario en Cemu multi-instancia:
  hasta 6 slots según driver, 4 puertos locales estáticos, reparto dinámico
  por puertos ocupados (3+3/2+2+2), varios guests, espectador único, hot-join
  con savestate raw de mismo endianness, expulsión con `SlotRemap` en caliente
  sin desplazar slots, menú rápido online, nombres `invitado N`, handshake
  (protocolo/ROM/contraseña) con retorno a biblioteca y desarme al cerrar/salir.
- Fix desync `19e7867`: `RplCore::runFrame()` en multi-peer ejecuta paso fijo
  de 1 frame emulado por frame de red (`netplay_active_ && netplay_slot_mode_`);
  `setNetplayActive()` resetea `frame_clock_`. Log Cemu posterior: sync frame
  905, remap tras `n64_controller_order_started/confirmed_partial`, sin
  `fbneo_multi_desync` y `audio_drops=0`. Sin prueba física Wii U↔Wii U por
  falta de segunda consola; savestate raw mismo-endian (Cemu↔Wii U no
  declarado compatible para FBNeo).
- Decisión: mantener separados los stacks de netplay v6 (NES/SNES) y
  multi-peer FBNeo; compartir UI/flujo de salas sin migrar NES/SNES.
- Release estable `v0.12.0`: `buildVersion` 0.12.0, notas/registro y
  `package_release.py` actualizados; publicado el 2026-12-24 (tag `v0.12.0`,
  commit `cd6c9ed`, 18 assets remotos y hashes SHA-256 verificados; siete
  WUHB/RPX, ZIP, fuentes, manifiesto y `SHA256SUMS.txt`). Suites host en verde
  (`netplay_session_test` sensible a carga, pasa individualmente).
- Contexto histórico previo sigue abajo.

## Tarea actual - Netplay Fase 5: UPnP/NAT-PMP y diagnóstico de red (2026-12-23)
- Implementado `native/src/netplay_nat.{hpp,cpp}`: `Service` en hilo propio con
  descubrimiento SSDP/UPnP IGD, SOAP Add/DeletePortMapping/GetExternalIPAddress,
  fallback NAT-PMP (gateway derivado de IP local o override de pruebas),
  renovación, borrado al detener y cancelación en esperas.
- Integrado en `gx2_core_test_main.cpp`: clave `upnp=` en `netplay.conf`
  (por defecto 1), inicio del servicio para host tras `netplay_init()`, parada
  antes de `netplay_cleanup()`, toggle en Avanzadas de Crear sala, entrada
  «Diagnóstico de red» en Partida online (con sondeo temporal si no hay
  partida), IP pública/puerto externo en «Invitar», banner de primer mapeo y
  log `netplay_nat state=...`.
- Pruebas host: `native/tests/netplay_nat_test.cpp` (parsers + mocks UPnP HTTP
  y NAT-PMP UDP en loopback + fallback/fallo/desactivado) añadida a
  `run-host-tests.cmd`; compila con MSVC y `ws2_32.lib`. Pasa individualmente.
- NET-8 (misma ronda): en biblioteca, mantener X 3 s con `netplayArmed`
  (host/guest) cancela la partida online; barra de progreso en el banner, toast
  de 3 s `la partida en linea fue cancelada` mediante `netplayNoticeBanner`,
  log `netplay_ui_armed_cancel`; el toque corto de X sigue abriendo el menú de
  opciones de ROM al soltar. Estado `netplayCancelHoldActive/Cancelled` y
  detección de X mantenida en GamePad y Pro/Classic.
- Documentación: `docs/netplay-validation.md` (sexta ronda) y `PENDIENTES.md`
  (`NET-7` y `NET-8` 🔧). Pendiente de validar en Cemu/Wii U WUHB/Aroma y de
  commit/push cuando el usuario confirme (no publicar release sin autorización).
- Nota: la suite host completa puede fallar de forma intermitente en
  `netplay_session_test` por temporización bajo carga (escenarios distintos en
  cada ejecución); individualmente pasa.
- Log Cemu 2026-12-23: NET-8 confirmado (`netplay_ui_armed_cancel` host y
  guest); sesión SNES v6 activa (guest JOGUEL96, delay=3, sync 823407/805,
  RTT 16-34 ms, sin UI stalled). Fase 5 fallaba en 0-1 ms por
  `netplay_local_ip()` llamando `socket_lib_finish()` en Cemu; corregido con
  `netplay_socket_lib.hpp` (`acquire/release` compartido entre netplay,
  `netplay_local_ip` y `netplay_nat`). Recompiladas NES/SNES y stage_apps OK.
- Segundo log de diagnóstico (13:13, build con fix): `Buscando router` 0 ms ->
  `Solicitando puerto` NAT-PMP 1505 ms -> `No disponible` 4515 ms; agota los
  dos gateways y no hay respuesta del router (gateway real de la red
  `192.168.1.254`; firewall de Cemu permite UDP; Python tiene regla Block).
  Se amplía `netplay_nat`: SSDP también prueba `upnp:rootdevice` y unicast a
  gateways; NAT-PMP hace bind efímero; los mensajes incluyen detalle
  `bind/send/recv` y errno.
- Cierre 2026-12-23: con ese build el router **Huawei IGD** respondió; Cemu
  mapeó UPnP `192.168.1.130:54321 -> 187.223.84.102:54321` (diagnóstico 186 ms,
  sala host 1399 ms), `netplay_nat_stopped`/flush/cleanup al cerrar, sin UI
  stalled. Usuario indicó marcar NET-7/NET-8 ✅ y publicar `v0.11.0` estable
  (primer release online NES/SNES). `buildVersion` subido a `0.11.0`; notas,
  registro de validación y manifiesto actualizados; empaquetado/push/release en
  curso. v0.11.0 publicado el 2026-12-23 (tag v0.11.0, commit 04a4568, 18
  assets remotos verificados). Próximas prioridades de réplica: FBNeo
  (NET-11) y N64 (NET-13). Investigación 2026-12-23 sobre GBA: solo mGBA
  PR#345 (abierto, no mergeado) expone `RETRO_LINK_PROTOCOL_GBA_SIO` (hasta 4
  jugadores) mediante la nueva interfaz libretro `GET_LINK_INTERFACE`; Gambatte
  cubre GB/GBC (link interface y Network Server/Client 2P); VBA-M libretro usa
  NO_LINK=1; VBA-Next/gpSP/SkyEmu/NanoBoyAdvance no tienen link/netpacket. MSX
  (NET-10) y Atari (NET-12) pospuestos por el usuario; GBA (NET-9) pendiente de
  decidir si adaptar mGBA PR#345 o descartar por ahora.
- FBNeo 6P (NET-11) en curso: punto 1 completado con módulo aislado
  `netplay_room.{hpp,cpp}` (propiedad slot→peer 0..5, entradas de 6 slots,
  Hello/Welcome/Input/Frame little-endian, merge respetando propiedad) y prueba
  host `netplay_room_test` en verde. Puntos 2-4 pendientes: transporte/sesión
  multi-peer delay-only, refactor de controles locales FBNeo a 4 puertos y
  integración FBNeo/RplCore/UI.
- Avance 2026-12-23: FBNeo ya compila con `RETROU_NETPLAY=1` y fuentes v6
  (`target_sources` en CMake), `RplCore` responde
  `RETRO_ENVIRONMENT_GET_SAVESTATE_CONTEXT` (`ROLLBACK_NETPLAY` durante
  netplay), huella FBNeo añade `_fbneo_platform`/`_fbneo_driver`, y
  `NETPLAY_MAX_STATE_SIZE` sube a 8 MiB. `stage_pair_fbneo` completo
  (`dist/wiiu/apps/RetroFBNeoU`, 16:44). Controles locales FBNeo ya usan
  `ports.conf` de 4 puertos y `n64Devices`/`setPortDevices` (4 puertos en
  `RplCore`). IMPORTANTE: esto usa el netplay v6 host+1 guest; el protocolo
  multi-peer/6P (punto 2) y su UI siguen pendientes, no probar 6 jugadores aún.
- Prueba FBNeo 2P en Cemu/Wii U (2026-12-23): fluidez/audio/inputs OK, pero
  `netplay_session desync frame=60/120/...` desde el primer hash y partidas
  divergentes. Causa: los savestates de FBNeo son raw (`memcpy` de áreas,
  `retro_memory.cpp` StateWriteAcb/StateReadAcb) sin conversión de endianness;
  Cemu x86 little-endian vs Wii U PPC big-endian corrompe el estado al aplicar
  el sync inicial. Se probó `fresh_start` (reset ambos lados sin sync) pero el
  usuario pidió **revertirlo**: las pruebas online reales serán Wii U contra
  Wii U en producción (mismo endianness); Cemu↔Wii U no es un par válido para
  FBNeo. Revertido `fresh_start` de `netplay_session`/main; build FBNeo 21:46
  restaurado con sync normal. Se mantienen integración FBNeo 2P, RplCore
  contexto netplay, fingerprint y límite 8 MiB. Punto 2 multi-peer/6P sigue
  pendiente.

## Ronda anterior - Netplay SNES v6 / fix cuelgue Cemu (2026-12-23)
- Confirmado por el usuario en Cemu host + guest Wii U v6 (solo actualizo Cemu):
  - Todos los escenarios funcionales de netplay NES/SNES pasan (union sin
    congelar en Sincronizando, fluidez SNES, savestates compartidos, menu guest,
    regresion NES).
  - Cemu se congelaba tras un rato en SNES. La instrumentacion `sub=` del
    watchdog lo localizo en `stage=core sub=checkpoint_copy_sram(103)`, justo
    al vencer el checkpoint de 30 s tras reanudar del menu rapido.
- Causa corregida:
  - `core.copySram(std::vector&)` hacia `out.assign(...)` (asignacion dinamica
    de 8 KiB) en el hilo principal; en Cemu quedaba bloqueada/consumiendo CPU.
  - `RplCore::copySramTo()` copia a `g_netplaySramBuffer[131072]` global con
    `memcpy`, sin heap. Checkpoint de juego y flush de `stopNetplay` lo usan.
  - `AsyncSramWriter` reserva `pending_` y `writeBuffer_` en `start()` y los
    reutiliza en `submit()`/`worker()`, sin asignar por checkpoint.
  - Watchdog conserva sub-etapas de diagnostico (`sub=...`), incluidas
    `sram_get_size`/`sram_get_data`/`sram_copy`, `checkpoint_*`, `rpl_core_run`,
    `rpl_audio_*`, `netplay_*`.
- Verificacion 2026-12-23: Cemu SNES host + Wii U guest v6 jugo >6 min
  (UI frames 0..22185, alive cada 10 s, sin `UI stalled`), con pausa,
  reanudacion, checkpoints y multiples cambios de perfil/cheats. Cerro Cemu
  directamente (sin salida limpia del juego). NES sin regresion.
- Retardo automatico minimo subido a 3 frames (`NETPLAY_AUTO_DELAY_MIN = 3`)
  para reducir los `waits`/`catchups` observados con delay=2 y RTT 16-34 ms.
  Ademas, el calculo usa el menor RTT del handshake (`handshake_min_rtt_ms`)
  para ignorar picos de carga/dialogo del guest que fijaban delay=10.
  Prueba final validada en log el 2026-12-23: delay=4, waits=1 estable, sin
  UI stalled; usuario confirma mas fluido. Se procede a commit/push/release dev.
- `NET-6` marcado ? en PENDIENTES.md. `.context/deps.json` regenerado.
- 2026-12-23: usuario confirma NET-1..NET-5 como correctos. Solo queda la
  prueba final de fluidez SNES con retardo m?nimo 3; tras validar el log se
  cierra, commitea, pushea y publica release dev.

## Decisiones tecnicas recientes
- Protocolo netplay v6 (Cemu y SD deben usar el mismo build).
- `delay_only` solo para estados >128 KiB (SNES); NES conserva rollback.
- No asignar heap en checkpoints SRAM durante juego (bufer estatico + writer
  preasignado).
- En WUT/Cemu no usar `getsockopt(SO_ERROR)`; confirmar conexion con
  `send(fd,"",0)==0` antes de `TCP_NODELAY`.
- `netplay_session_reset_host()` conserva listener; el host no llama
  `stopNetplay()` al rechazar/expulsar/perder guest.
- 2026-12-24: fix desync FBNeo multi-peer (`19e7867`): `RplCore::runFrame()`
  usa paso fijo de 1 frame emulado cuando `netplay_active_ && netplay_slot_mode_`
  (FrameClock puede devolver 0..3 pasos distintos en host/guest); al activar o
  desactivar netplay se resetea `frame_clock_`. RetroFBNeoU recompilado a las
  23:30; validado en Cemu (host+guest, sync frame 905, remap tras orden de
  mandos): sin `fbneo_multi_desync`. Pendiente Wii U fisica.
