# Notas de impacto y acoplamientos

- `native/src/gx2/gx2_core_test_main.cpp` es compartido por las siete apps.
  Los macros `RETROU_NETPLAY`, `RETROU_N64_ENGINE`, `RETROU_CORE_SYSTEM`,
  `RETROU_FBNEO`, `RETROU_MSX`, `RETROU_ATARI_MULTI` cambian el código activo:
  un cambio sin guardas puede romper otra app o N64.
- `rpl_core.cpp` enlaza símbolos Libretro directos (`retro_*`) en apps no
  Atari; en Atari multicore usa `atari_core_api.hpp` con símbolos aislados por
  prefijo (`atari2600_`, `atari5200_`, `atari7800_`). Añadir una función de core
  exige tocar `rpl_core.hpp`, `rpl_core.cpp`, `atari_core_api.hpp` y CMake.
- `netplay_format.hpp`/`.cpp` define el protocolo v5. Un cambio de campos,
  payloads o versión rompe la compatibilidad entre pares (Cemu y SD deben
  actualizarse juntos) y requiere actualizar `netplay_session.cpp` y las
  pruebas de formato/sesión. Los mensajes `SLOT_STATE_*` sincronizan slots
  guardados/cargados por el host.
- `native/src/netplay.cpp` no debe usar `getsockopt(SO_ERROR)` en `__WUT__`:
  Cemu hace `assert_dbg()` si el valor es distinto de cero. Tampoco basta
  `getpeername()`: en Windows/Cemu devuelve éxito con una dirección remota
  aunque el `connect()` no bloqueante siga pendiente o rechazado, y entonces
  `socket_set_nodelay()` provoca el `assert_dbg()` de
  `nsysnetExport_setsockopt` en Cemu (excepción original `0x324dba`). Hay que
  confirmar la conexión real (p. ej. `send(fd, "", 0) == 0`) antes de
  `mark_connected()`/`setsockopt(TCP_NODELAY)`; la sesión cierra con timeout
  de 5 s (`connection_timeout`).
- `netplay_session` arranca al host en `PLAYING` (juego solo) y al guest en
  `CONNECTING`; al conectar un guest el host pasa por handshake/sync en caliente.
  Cualquier cambio en estados, timeline o callbacks afecta a 12 escenarios host.
  `netplay_session_reset_host()` reinicia la sesión del host conservando
  listener/usuario/contraseña/retardo; el host no debe llamar a `stopNetplay()`
  al rechazar, expulsar o perder un guest. El guest distingue `remote_kicked`.
- El preflight del guest (`netplay_probe_room`) se ejecuta antes de
  `core.loadGame`; si falla no se inicia la ROM. El host sigue escuchando tras
  cerrarse la conexión de prueba (`handleHostPeerDrop` + reset de sala).
- Trucos online: el perfil de netplay incluye claves `cheat.N`; el host
  reenvía `PROFILE` al cambiar trucos (`netplay_session_send_profile_update`);
  el guest aplica el perfil con `netplayApplyProfileCheats()` y no puede
  cambiarlos online. `NETPLAY_PROFILE_MAX`/`kMaxSerializedSize` son 3072.
- SNES: `NETPLAY_MAX_STATE_SIZE` es 2 MiB; no volver a bajarlo por debajo de
  823407 bytes o Snes9x falla con `state_too_large`. Estados mayores de
  `NETPLAY_ROLLBACK_MAX_STATE_SIZE` usan `delay_only_mode` (sin rollback por
  frame) para no serializar ~823 KiB a 60 fps; el NES mantiene rollback.
- `host_handshake_phase`: el host valida AUTH/huella/perfil al guest mientras
  sigue ejecutando `run_solo_host_frame`. Solo pasa a `SYNCING` cuando llega
  READY real; los intentos fallidos/rechazados no pausan al host.
  `preflight_only` en el guest permite el handshake de validación sin enviar
  READY ni sincronizar. No romper esa condición al tocar el handshake.
- La transferencia de savestates compartidos requiere pausa en ambos; el host
  no debe reanudar hasta que `netplay_session_shared_state_pending()` sea
  falso (ACK del guest). Al aplicar estado se reinicia la línea de tiempo
  conservando `local_paused/remote_paused`.
- La SRAM online sustituye temporalmente el directorio de guardado del core
  (`core.setSaveDirectory`); toda salida debe pasar por `stopNetplay` para
  vaciar el escritor asíncrono, restaurar la SRAM local y cerrar la sesión.
- `netplay-user.conf` es la fuente compartida de username entre apps; el
  `username=` de `netplay.conf` por app es respaldo/migración. El username
  efectivo se normaliza (máx. 24, vacío = `Invitado`).
- Los menús de opciones y rápidos usan `CoreMenuItem` dinámico: no volver a
  asumir índices fijos (`Guardar=1`, `Reiniciar=4`, etc.).
- Paneles de trucos (`libretro_cheat_panel.hpp`, `n64/cheat_panel.hpp`): con
  `playing=true` no existe la fila de descarga y las filas se desplazan;
  `prepareLaunch` llama a `stopDownloads()`. Si se añade otra opción al panel,
  mantener el mapeo de filas para ambos modos.
- `libretro_cheat_panel.hpp` llama a `retro_cheat_reset/set` mediante
  `RplCore`; FBNeo/Atari son no-op en el core Libretro. El catálogo está fijado
  a `libretro-database` `2e90a30e...`; MSX convierte `address/value` a MFC.
- El actualizador omite la app en uso (Aroma mantiene su WUHB abierto); no
  cambiar `applyApps`/UI sin conservar esa omisión.
- Los datos de usuario viven siempre en `sd:/retrou/`; no usar `retroarch/`.
  Los cambios de código/scripts requieren autorización explícita previa salvo
  investigación de solo lectura (regla general de `AGENTS.md`).

- Netplay v6: `netplay_format.hpp` es version 6; actualizar ambos pares.
- Ready gate: el guest arranca con `ready_gate_blocked` y
  `netplaySramDialogOpen=true`; al elegir SRAM se llama
  `netplay_session_block_ready(false)`. El host no debe salir de
  `host_handshake_phase` hasta recibir READY. `preflight_only` sigue sin READY.
- `delay_only` (SNES): `run_delay_only_scheduler()` usa reloj real
  (`session_now_us`) y recupera hasta 3 frames por vuelta; no volver a ejecutar
  un unico frame por llamada ni perder frames cuando falte input remoto.
  `session_clear_timeline`/pausa resetean `delay_clock_started`.
- Ping/auto-delay: `session_ping_allowed()` excluye pausa/sync/estado compartido;
  `netplay_session_update_auto_delay()` solo actua en `host_handshake_phase` y
  anade +1 frame de margen. El HUD usa `last_rtt_ms` ya filtrado.
- Subida de frame: `RplCore::frameSerial()` se incrementa por frame ejecutado;
  `gx2_core_test_main.cpp` solo llama `uploadFrame` si cambio el serial (excepto
  N64, que no usa `RplCore`). No resetear el serial al cargar ROM.
- Logs de juego: `rtt_ms` se limita a cada 30 s durante PLAYING para no escribir
  a SD cada segundo (I/O sincrono en Wii U); los logs de sync/pausa siguen.

- Checkpoint SRAM sin heap: `RplCore::copySramTo()` escribe en
  `g_netplaySramBuffer` (128 KiB estatico) con `memcpy`; no volver a usar
  `copySram(std::vector&)` en el bucle de juego (en Cemu se bloqueo la
  asignacion de 8 KiB al reanudar tras el menu). `AsyncSramWriter` reserva
  `pending_`/`writeBuffer_` en `start()` y los reutiliza.
- Watchdog `sub=`: `g_coreSubstage` se actualiza desde hooks de
  `netplay_session`, callbacks de red/checkpoint y `RplCore`. Mantener las
  sub-etapas al tocar estos caminos; ampliar `debugSubstageName` si se anaden.
- Retardo automatico: `NETPLAY_AUTO_DELAY_MIN` es 3 frames desde 2026-12-23
  (antes 2); el host calcula `ceil(rtt/17)+1` solo en `host_handshake_phase`.
- Auto-retardo: usa `handshake_min_rtt_ms` (menor RTT durante
  `host_handshake_phase`) en vez del ultimo RTT; minimo 3 frames. Evita fijar
  delay=10 por picos de carga/dialogo del guest.

- Fase 5 (`netplay_nat.{hpp,cpp}`): en `__WUT__`/Cemu los sockets se gestionan
  con `netplay_socket_lib.hpp` (`acquire/release` con contador atomico).
  `netplay_init/cleanup`, `netplay_local_ip` y el servicio NAT adquieren su
  referencia; nunca llamar `socket_lib_finish()` directamente (en Cemu desactiva
  los sockets globales aunque `netplay_local_ip` haya hecho init/finish anidado).
  `stopNetplay()` detiene (y une el hilo) el servicio antes de
  `netplay_cleanup()`. No usar `getsockopt(SO_ERROR)` en `__WUT__`; la conexión
  HTTP se confirma con `getpeername` + `send(fd,"",0)==0`, igual que
  `netplay.cpp`. La UI no debe bloquearse en `Service::status()` (mutex breve);
  el sondeo temporal del diagnóstico se detiene al salir de la pantalla 4.
  Cambiar `Config`/`Status` o claves `upnp=`/`nat=` requiere actualizar
  `netplay_nat_test.cpp` y la sección Fase 5 de `docs/netplay-validation.md`.
- Cancelar partida online armada (NET-8): `netplayCancelHoldActive` intercepta
  X en la biblioteca solo con `netplayArmed` y sin overlays; al soltar antes de
  3 s reinyecta `VPAD_BUTTON_X` en `navTrigger` para abrir el menú de ROM. No
  romper ese diferido ni la detección de X en GamePad/Pro/Classic. El toast usa
  `netplayNoticeBanner`/`netplayNoticeUntil` (3 s) y limpia `netplayUiBanner`.

- RetroNet FBNeo multi-peer (NET-16, 2026-12-30): `MultiBridge` (`netplay_retronet.cpp`) traduce ids logicos 1..5 <-> peerId y expone `popDisconnected`; `MultiTransport::sendTo` del host va directo a `MultiBridge` (sin cola de pendientes) y `MultiBridge` purga la cola del peer al perderse. En `gx2_core_test_main.cpp`, `fbneoHandlePeerGone` debe limpiar peer/puertos/slots y cancelar `fbneoHostSyncing`; el sync del host usa deadline real de 10 s y `StateEnd` unico. `SessionOptions::asyncLobby` (activado en produccion por `Bridge`/`MultiBridge` cuando no hay `Deps` inyectadas) crea hilos de lobby en `HostSession`/`GuestSession`; `close()` los une antes de liberar salas. No llamar `setCurlWsLogger` con un callback que muera antes que las sesiones; `MultiBridge` lo reinstala en `start()`. Pruebas con `Deps` inyectadas siguen en modo sincrono (FakeLobby no es thread-safe).

- RetroNet FBNeo tercera prueba (2026-12-30): el cruce hilo de juego <-> hilo de red de `MultiBridge`/`Bridge` usa `retronet::SpinLock` (`native/src/retronet/rn_spinlock.hpp`), no `std::mutex`; no meter I/O, HTTP ni llamadas a sesiones dentro de `mutex_` (hostLoop saca el lote y envia fuera). `HostSession::lobbyMutex_` y `GuestSession::peerHeartbeatMutex_` tambien son SpinLock. Logs por rol: `setBootLogRole` (gx2 main) conmuta `bootLog` y `UiWatchdog` a `retrou_rpx_<rol>.log` / `retrou_ui_<rol>.log`; netplay.cpp llama `netplay_retronet_set_role_hook` desde `netplay_retronet_set_role` (FBNeo y `netplay_init`) y la UI FBNeo llama `setBootLogRole` al crear/unirse. El watchdog de `MultiBridge` (`multi_loop_stalled`) reporta `stage` del hilo de red (1/21/22/3/4/41/42/5/6) y `main_stage`/`main_age_ms` del hilo de juego.
