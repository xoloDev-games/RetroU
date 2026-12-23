# Contexto activo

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
  curso. Próximas prioridades de réplica: FBNeo (NET-11) y N64 (NET-13);
  también GBA (NET-9), MSX (NET-10) y Atari (NET-12).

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
