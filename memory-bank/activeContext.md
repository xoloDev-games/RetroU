# Contexto activo

## Release v0.13.0 — RetroNet (2026-12-30, publicada)
- El usuario pidio liberar todo lo de RetroNet y juego online con
  descubrimiento de salas; Wii U fisica aun no probada (se documenta como
  pendiente, alcance Cemu como NET-14/15/16).
- `buildVersion` 0.13.0 (`native/src/updater.hpp`); notas
  `docs/release-notes-v0.13.0.md`, registro `docs/hardware-release-v0.13.0.md`,
  `docs/release.md`, `README.md`, `docs/netplay-validation.md`,
  `PENDIENTES.md` (REL-130 ✅) y `tools/package_release.py` (manifiesto,
  release_date 20261230, docs incluidos) actualizados.
- Siete apps recompiladas/stageadas con `bash native/build-retrou.sh`
  (incluye N64 RetroU64) y empaquetado con
  `python tools/package_release.py --version v0.13.0 --stable`:
  `dist/releases/v0.13.0/` con ZIP (149 MB), fuentes (106 MB), 14 binarios,
  manifiesto y SHA256SUMS.
- Publicado el 2026-12-30 en `main` (commit de release `420f477`, tag
  `v0.13.0`) y GitHub xoloDev-games: release estable/latest con 18 assets;
  hashes remotos de `SHA256SUMS.txt` y `build-manifest.json` verificados
  contra los locales. Commit posterior de docs/contexto de publicacion.

## RetroNet multi-peer en FBNeo — NET-16 (2026-12-30)
- `netplay_retronet::MultiBridge`: host con hasta 5 invitados sobre
  `HostSession` (ids logicos 1..5 ↔ peerId RetroNet) y guest sobre
  `GuestSession`; colas de envio/recepcion con id logico, difusion host,
  `connectedGuests`, `roomCode/pathKind/error/status`.
- `netplay_multi::MultiTransport` y `netplay_multi_session::Session`:
  `startHostRetronet`/`startGuestRetronet`, cola pendiente para el Hello del
  guest antes de conectar; TCP/UPnP clasico intacto como fallback.
- `retrou_fbneo_gx2`: `RETROU_RETRONET=1` + `retronet_client`; UI compartida
  con Partida rapida/personalizada, salas abiertas/personalizadas; `system`
  FBNeo = plataforma `neogeo`/`pocket`/`cps` (`fbneoRetronetSystemForPlatform`)
  y filtro por sistema + hash de contenido; preflight valida
  sistema/hash/lleno/contrasena; auto-lanzamiento de ROM via `launchLibraryRom`
  (el preflight FBNeo TCP clasico se omite).
- Invitar/Diagnostico de FBNeo usan estado externo publicado cada frame
  (`netplay_retronet_publish_external`) desde `fbneoMulti.retronet*()`.
- `testNetplayRetronetMultiBridge` en `retronet_client_test.cpp` (host + 2
  guests por relay WS simulado, mensajes directos y difusion, salida de
  guests) en verde; `RetroFBNeoU.wuhb` compilado/staged en `dist` 30/12 11:16.
  Pendiente validar en Cemu/Wii U con ROMs FBNeo reales (salas por plataforma,
  partida rapida, multi-peer/slots/sync, expulsion, fallback TCP).
- 2026-12-30 (prueba Cemu NET-16): conexion/sync funcionan; tirones por carga
  de dos Cemus (log FBNeo `run_avg` 11-13 ms, max 33 ms, audio_wait 2.2-2.7 s
  por 300 frames). Fallos corregidos: (1) host se congelaba al desconectarse
  guest porque FBNeo esperaba sus inputs hasta expulsion manual; nuevo
  `popDisconnected` desde `MultiBridge`->`MultiTransport`->`Session`, FBNeo
  limpia peer/puertos/slots, cancela `fbneoHostSyncing` y hace rebalance/remap;
  (2) segunda conexion fallaba porque `MultiTransport` encolaba `Reject` para
  un id logico ya libre y se entregaba al guest nuevo al reutilizar el id;
  ahora host envia directo a `MultiBridge` sin cola y se purgan mensajes del
  peer al desconectarse; (3) guest detecta caida (`host_timeout/host_closed`)
  o fallo de conexion RetroNet y vuelve a biblioteca con aviso. WUHB en `dist`
  30/12 15:33.
- 2026-12-30 (segunda prueba Cemu NET-16): el guest ya vuelve solo con
  "Se perdio la conexion", pero el host queda congelado tras el Welcome
  (`fbneo_multi_sync_begin`) y el fallback relay del guest no llega a
  procesarse (`host_timeout` a los 10 s; sin `host direct_fallback`,
  `host_relay_switch_on_rx` ni `multi_host_peer_lost`). Diagnostico: el hilo
  de red del host deja de completar `HostSession::update()`; los heartbeats
  HTTP bloqueantes (`heartbeatRoom` cada 15 s, `pollPeers`, `heartbeatPeer`
  del guest cada 40 s y `leaveRoom`) corrian dentro del bucle de red y el
  relay WS reabria con timeout 10-15 s (> `kPeerTimeoutMs`). Correcciones:
  (a) `SessionOptions::asyncLobby`: hilo de lobby propio en `HostSession`
  (poll/heartbeat/leaveRoom) y en `GuestSession` (heartbeat de peer); en
  produccion (`!injectedDeps_`) el bucle de red no hace HTTP durante la
  partida (tambien elimina tirones periodicos); (b) `MultiBridge` activa
  `setCurlWsLogger` (logs `ws_tx/ws_rx/ws_fail`), registra cambios de ruta
  (`multi_host_path`/`multi_guest_path`), saca el logging de debajo del
  mutex y lanza un watchdog (`multi_loop_stalled role/stage/age_ms`) con
  etapas del bucle; (c) el WS tras el handshake se pasa a no bloqueante
  (`CURLINFO_ACTIVESOCKET`) y reconecta con 4 s/6 s; (d) sync FBNeo: deadline
  real de 10 s (tambien si falla `sendStateStart`), 8 KB/frame, `StateEnd`
  unico, y al expirar envia Reject y libera slot con `fbneoHandlePeerGone`;
  (e) `fbneo_multi_welcome_send_failed` si falla el Welcome. Builds 30/12
  15:58 en `dist` (FBNeo/NES/SNES); `retronet_client_test: OK` y resto de
  suites netplay en verde (`netplay-session-test` flaky TCP ya conocido,
  paso al reintentar).
- 2026-12-30 (tercera prueba Cemu NET-16, build 15:58): el watchdog nuevo lo
  localiza: `multi_loop_stalled role=host stage=2 age_ms=... iter=3386
  main_stage=...` repetido cada 3 s desde `t=46622` (justo tras
  `multi_host_peer_connected`), mientras el hilo de lobby del host sigue
  haciendo HTTP cada 5/15 s y el monitor escribe. El host no envia ni
  `Welcome` (el guest nunca completa el sync) y su hilo principal tampoco
  llega al deadline de 10 s: ambos hilos de la app quedan bloqueados en el
  `std::mutex` compartido de `MultiBridge` (hilo principal empujando ~8
  mensajes/frame y hostLoop sacando la cola cada 5 ms; en Cemu/WUT el mutex
  de sistema puede perder el despertar). Correcciones: `retronet::SpinLock`
  (`native/src/retronet/rn_spinlock.hpp`, atomic_flag) sustituye a
  `std::mutex` en `MultiBridge`/`Bridge` y en `lobbyMutex_`/
  `peerHeartbeatMutex_` de `HostSession`/`GuestSession`; hostLoop saca la cola
  de envio bajo lock y envia fuera (si la capa fiable esta llena devuelve el
  resto al frente); watchdog registra `main_stage` (110-142) y `main_age_ms`
  para saber si el hilo principal esta atascado dentro de `MultiBridge` y en
  que metodo, y etapas 21/22/3/41/42 en hostLoop. Logs divididos por rol:
  al conocerse el rol (`setBootLogRole`, hook `netplay_retronet_set_role_hook`
  desde `netplay.cpp` y llamadas en la UI de FBNeo) `bootLog` escribe en
  `retrou_rpx_host.log`/`retrou_rpx_guest.log` y `UiWatchdog` en
  `retrou_ui_host.log`/`retrou_ui_guest.log` (con `t=` y `[H]`/`[G]`, tambien
  en partida), rotados al arrancar; `retrou_rpx.log` solo conserva el arranque
  previo al rol. Tag `multi_bridge=20261230-fbneo-spinlog`. Builds 30/12 20:32
  en `dist` (FBNeo/NES/SNES); `retronet_client_test: OK`. Pendiente nueva
  prueba Cemu.
- 2026-12-30 (cierre NET-16): el usuario valida en Cemu con dos instancias
  WUHB varias pruebas de FBNeo online (Partida rapida, host+guest): todo
  funciona y ya no aparecen tirones. Ademas prueba con 4 jugadores: funciona
  perfecto (sin congelaciones ni desconexiones) y la autoasignacion de
  puertos/slots tambien funciona perfecto. NET-16 marcado ✅ en
  `PENDIENTES.md`
  (alcance Cemu; prueba fisica Wii U pendiente, igual que NET-14/NET-15).
  Commit local en `main` (sin push ni release). Suite host completa en
  verde; `RetroFBNeoU.wuhb`, `RetroNESU.wuhb` y `RetroSNESU.wuhb` en `dist`
  30/12 20:32.

## Integracion RetroNet NES/SNES - NET-15 (2026-12-29)
- `native/src/netplay_retronet.{hpp,cpp}`: `Bridge` (hilo de red propio con
  `HostSession`/`GuestSession`, colas fiables, estado/codigo/ruta/error) y
  `probeRoom()` (`GET /v1/rooms/:id` para preflight).
- `netplay.cpp/.hpp`: `netplay_config.retronet` + lobby/codigo/contrasena/
  force_relay; con `RETROU_RETRONET=1` `netplay_init` usa el Bridge y
  `send/recv/has_data/peer_is_connected/get_peer_count` delegan en el; TCP+UPnP
  clasico se conserva (`retronet=0`/`transport=tcp` o Avanzadas).
- `netplay.conf`: `retronet=`, `lobby=`, `room_code=`, `retronet_force_relay=`;
  por defecto lobby `https://retronet.xolodev.dev`.
- UI NES/SNES: Crear sala RetroNet (codigo en Invitar), Unirse por codigo +
  contrasena, preflight por lobby (inexistente/llena/requiere contrasena),
  Invitar y Diagnostico con codigo/ruta/estado/error, Avanzadas con toggle
  RetroNet/TCP. Enlazado solo en `retrou_nes_gx2`/`retrou_snes_gx2`.
- Verificado local: `retrou_nes_gx2` y `retrou_snes_gx2` WUHB compilan con
  curl/mbedTLS y se copian a `dist/wiiu/apps/RetroNESU/` y
  `dist/wiiu/apps/RetroSNESU/` (WUHB+RPX, SHA-256 igual a `native/build`)
  mediante `stage_pair_nes`/`stage_pair_snes` (sin TLS vars: se quitaron
  `thread_local` y atomico 64 bits de `rn_protocol.cpp`/`netplay.cpp` por
  limitaciones de WUT/elf2rpl y PPC32);
  suite host completa en verde incluido `testNetplayRetronetBridge` (crear
  sala, preflight, guest relay WS simulado, mensajes 2 sentidos).
- Ampliacion 2026-12-29: menu Crear sala / Partida rapida / Partida
  personalizada / Diagnostico / Salir. Crear sala: Abierta (`listed=true`, sin
  contrasena, visible en Partida rapida) o Personalizada (`listed=false`,
  oculta, contrasena opcional). Sala expone `fingerprint` = SHA-256 del
  contenido de la ROM y `system`. Partida rapida consulta `listRooms` con
  `system=RETROU_CORE_SYSTEM` + hash de la ROM seleccionada, vuelve a filtrar
  en cliente (sistema, hash, listed, sin contrasena, con hueco), y al elegir
  sala auto-lanza la ROM seleccionada (`netplayPendingLaunchRom` +
  `launchLibraryRom`). Preflight rechaza sala de otro sistema/hash, llena o con
  contrasena no introducida. `netplay.conf`: `retronet_listed=0/1`.
  Lobby Cloudflare v0.2.1: version `397e3bd1-e027-4e21-9345-28d63fb20505`,
  deploy `85daf67c-7b90-431b-a29b-6647cfa9cc9d`, migracion D1 `0003_listed.sql`;
  verificado en vivo (oculta no aparece en GET /v1/rooms, abierta si, acceso
  por codigo y filtro por sistema). Futuro FBNeo: `system` = `neogeo`/`pocket`/
  `cps`. Sin commit/push/release.
- Lobby con dominio propio `https://retronet.xolodev.dev` (Worker custom domain
  en la zona `xolodev.dev`; relay `wss://retronet.xolodev.dev/v1/relay`), sin
  mostrar el subdominio workers.dev personal. `loadNetplayConfig` migra `lobby=`
  antiguo. Partida rapida ahora consulta el lobby en hilo propio
  (`netplay_retronet_search_start/pending/finish/cancel` en `netplay.cpp`), sin
  curl/TLS en el hilo de UI; pantalla 5 muestra «Buscando partidas abiertas...»
  y registra `netplay_quick_search_start`/`done` con el motivo del error.
- Pendiente NET-15: validar en Cemu/Wii U contra el lobby real
  (crear/unirse, partida rapida con auto-lanzamiento, abierta/personalizada con
  y sin contrasena, sala inexistente/llena/sistema u hash distinto, ruta
  directa/relay, latencia por HTTP bloqueante del hilo de red). Si Partida
  rapida falla, revisar en `retrou_rpx.log` la linea `netplay_quick_search_done`
  (incluye el error exacto de curl/lobby).
- Diagnostico logs Cemu 2026-12-29: `Couldn't resolve host name` transitorio
  al inicio del dominio y `Problem with the SSL CA cert` por el CAPATH por
  defecto de WUT (`.../10054000/content/scerts`) que mbedTLS intenta leer aunque
  haya CAINFO_BLOB. Corregido en `rn_curl.cpp` apuntando CURLOPT_CAPATH a
  `/vol/external01/retrou/config/retronet-ca-empty` (directorio vacio) y
  manteniendo el blob CA. Despues aparecio `BADCERT_FUTURE`: el certificado
  dedicado de Workers Custom Domain se emitio el 30/12 02:56 GMT y el reloj
  local de Cemu/Wii U (21:22, hora local) lo veia futuro. Solucion: se quito el
  custom domain y se dejo `retronet.xolodev.dev` como DNS proxied (`AAAA 100::`)
  + Worker Route `retronet.xolodev.dev/*` en la zona `xolodev.dev`, que sirve
  el certificado Universal SSL de la zona con NotBefore 19/12/2026 05:45 GMT
  (valido para el reloj de consola). Subdominio workers.dev renombrado de
  joguel96 a `xolodev` (`retronet-lobby.xolodev.workers.dev`, fallback).
  Verificado en vivo: config, create/delete, listed oculto/abierto y filtro por
  sistema. Builds NES/SNES en `dist`.
- 2026-12-29 (tanda 3): corregido bug por el que el host anunciaba
  `fingerprint` vacio (np.retronet_hash se copiaba antes de
  `buildNetplayFingerprint()`), por lo que Partida rapida devolvia 0 salas
  aunque la sala personalizada si funcionaba; ahora se copia despues y se
  registra `hash=` en `netplay_init`. Mitigacion de tirones: `HostSession` deja
  de sondear el lobby (HTTPS bloqueante) mientras hay un peer conectado,
  `HostOptions.roomTtlSeconds=300` (heartbeat de sala ~100 s) y
  `SessionOptions.peerHeartbeatMs=40000` (guest). Desconexion abrupta: timeout
  de peer/host de 15 s sin paquetes; el host borra el peer y llama
  `leaveRoom` para liberar la plaza; el guest cierra con `host_timeout` y la
  sesion v6 sale con «Se perdio la conexion». Dos Cemus en el mismo PC siguen
  compitiendo por CPU/GPU (y suele usarse relay, RTT ~30-50 ms).
- 2026-12-29 (tanda 4): Partida rapida ya encuentra salas (`host hash=` en log,
  rooms=1, quick_join OK) y el preflight casa hash. Nuevo fix: tras
  `netplay_cleanup()` Cemu hace `socket_lib_finish()` y cualquier HTTP
  posterior de RetroNet fallaba al instante ("Couldn't connect ... port 443
  after 0 ms"); `netplay_retronet_probe_room`/`list_rooms` ahora usan un
  `RetronetSocketGuard` que mantiene socket_lib activo. Se anadio logging del
  Bridge (`netplay_retronet host_start/host_room_created/host_peer_connected/
  host_peer_lost/host_session_ended/guest_connect/guest_connected/
  guest_connect_failed/guest_session_ended` via `netplay_set_logger(bootLog)`)
  y timeout de peer/host subido a 25 s.
- 2026-12-29 (tanda 5): el log mostro `host_peer_connected path=direct` y a los
  25 s `host_peer_lost error=peer_timeout` + `guest_session_ended
  error=host_timeout`: el camino directo (dos Cemus en el mismo PC/NAT) dejaba
  de entregar paquetes en ambos sentidos tras el handshake y el cliente no
  tenia fallback. Corregido en `rn_session`: `relayAllowed` optimista si el
  lobby ofrece WS, y si no llegan paquetes DIRECTOS durante 2 s se degrada a
  relay WebSocket (`directFailed`, sin volver a subir a directo); se sigue
  usando `lastSeen` para el timeout de 25 s. Nuevos logs `host_path`/
  `guest_path path=relay` muestran la caida.
- 2026-12-29 (tanda 6): el log con `bridge=20261229-fallback3` sigue mostrando
  `guest_session_ended error=host_timeout` y `host_peer_lost error=` sin
  `host_path/guest_path path=relay`; el log compartido por dos Cemus se pisa
  lineas. Se anadio diagnostico en `rn_session` via `SessionOptions.log`:
  `relay_ws=`, `ws_open`, `ws_connect_failed error=`, `ws_close error=`,
  `host/guest direct_fallback ws_open=`, `peer_timeout`, `host_timeout path=`.
  Marcador `bridge=20261229-fallback4`. WUHB en `dist` 22:19. Probar tambien
  con `retronet_force_relay=1` en netplay.conf para aislar relay.
- 2026-12-29 (tanda 7): log con fallback4: `host ws_open` y `guest ws_open`
  correctos; tras `direct_fallback` ambos pasan a `path=relay`, pero siguen
  `host peer_timeout` y `guest host_timeout path=relay relay_ws=1 ws_open=1`.
  Causa encontrada en `CurlWebSocketTransport::flushTx` (`rn_curl.cpp`):
  cuando `curl_ws_send` devuelve `CURLE_AGAIN` con `sent > 0` (libcurl ya
  bufferizo bytes), no se avanzaba `txOffset_`; el siguiente intento reenviaba
  el payload desde el inicio duplicando/corrompiendo frames RN (en Cemu el
  socket TLS devuelve AGAIN con frecuencia). Corregido avanzando por `sent`
  tambien en AGAIN y forzando `ws_flush` con frame vacio si queda pendiente.
  Marcador `bridge=20261229-fallback5`. WUHB en `dist` 22:2x. Relay live
  verificado con Node (`retronet.xolodev.dev`, forceRelay, eco OK).
- 2026-12-29 (tanda 8): con fallback5 el log sigue mostrando `ws_open` y
  `guest direct_fallback ws_open=1` pero `guest host_timeout path=relay
  relay_ws=1 ws_open=1`; los frames WS no llegan. Se anadio instrumentacion en
  `rn_curl.cpp` (`setCurlWsLogger`): `ws_connect_ok`, `ws_tx_first len/rc/sent`,
  `ws_rx_first flags/bytes/left`, `ws_fail reason=`, y en Bridge
  `hostId`/`peerId`/`token=set`. Marcador `bridge=20261229-fallback6`, WUHB en
  `dist` 22:28.
- 2026-12-29 (tanda 9): log fallback6 valida token y WS: `ws_connect_ok`,
  `ws_tx_first len=24 rc=0 sent=24`, `ws_rx_first flags=2 bytes=24 left=0`,
  hostId=1475474201 peerId=908861608. El relay entrega frames; el problema es
  que al caer guest a relay, host seguia con `path=direct` (su tick de
  fallback no llegaba a ejecutarse/registrarse) y enviaba los Data por UDP
  directo roto. Corregido: al recibir CUALQUIER paquete viaRelay de un peer
  cuyo path es direct, host/guest cambian inmediatamente a relay
  (`host relay_switch_on_rx` / `guest relay_switch_on_rx`). Marcador
  `bridge=20261229-fallback7`, WUHB en `dist` 22:39.
- 2026-12-29 (tanda 10): fallback7 log muestra token/WS OK, `guest
  direct_fallback`, `host relay_switch_on_rx`, un unico `ws_rx_first flags=2
  bytes=24` y aun `host_timeout`. Se instrumentan los 12 primeros frames WS con
  su tipo RN (`ws_tx type=N len= rc= sent=`, `ws_rx type=N flags= bytes= left=`)
  para ver que mensajes cruzan (Bind=6, Punch=1, PunchAck=2, Data=3,
  Keepalive=4, Bye=5). Marcador `bridge=20261229-fallback9`, WUHB `dist` 22:45.
- 2026-12-29 (tanda 11, causa raiz): logs separados `retronet_host.log` /
  `retronet_guest.log` (via `netplayBridgeLog` en main, con `t=` SDL_GetTicks;
  `retronet_log_cb` prefija H/G) mostraron `host peer_timeout` 22 ms despues de
  `host_peer_connected` y `guest host_timeout` 29 ms despues del fallback.
  Causa: en `HostSession::update`/`GuestSession::step` se capturaba `now` al
  entrar, pero `processPacket` (UDP/WS dentro de update/step) actualizaba
  `lastSeenMs`/`lastDirectSeenMs`/`lastHostSeenMs_` con un `nowMs()` posterior;
  al restar `now - lastSeen` en uint64 se producia underflow y timeout/fallback
  instantaneos. Corregido recalculando `liveNow = nowMs()` tras procesar
  paquetes y comparando con `>` antes de restar. Marcador
  `bridge=20261229-fallback11`, WUHB `dist` 22:56.
- 2026-12-29 (tanda 12, feedback usuario): conexion, expulsion y host
  desconectado abruptamente ya funcionan sin congelar; el guest tardaba ~25 s
  en reaccionar (timeout) y una sala con host muerto seguia en el listado
  porque el TTL de sala se habia subido a 300 s. Ajustes: keepalive cada 2 s
  (host y guest), timeout de peer/host 10 s, fallback directo->relay 4 s, y
  TTL de sala 45 s otra vez (heartbeat ~15 s) para que la sala huerfana
  desaparezca del listado en <1 min. Marcador
  `bridge=20261230-timeout10s-ttl45`, WUHB `dist` 23:07. Sala huerfana de
  prueba 6ZFER5 borrada de D1 manualmente.
- 2026-12-29 CIERRE NET-14/NET-15 ✅ (Cemu): usuario confirma NES y SNES conectando por
  Partida rapida/personalizada, expulsion, desconexion abrupta del host sin
  congelar, savestates correctos y cierre normal que elimina la sala del
  listado; SNES con tirones atribuidos a limitacion del PC (dos Cemus).

## Cliente RetroNet C++/WUT — NET-14 (2026-12-29)
- Modulo nuevo y aislado `native/src/retronet/` (no enlazado a las apps):
  `rn_protocol` (paquetes RN), `rn_net` (UDP WUT/WinSock/POSIX), `rn_stun`
  (RFC 5389), `rn_rendezvous` (API HTTP/JSON del lobby, JSON de
  `update_json.hpp`), `rn_reliable` (capa fiable ordenada sobre DATA con
  ACK acumulativo+bitmap, fragmentacion y RTO), `rn_session` (HostSession y
  GuestSession: STUN, union, hole punching, relay WebSocket de respaldo,
  keepalive, heartbeat, mensajes fiables por peer), `rn_curl`
  (`CurlHttpTransport` + `CurlWebSocketTransport` con libcurl 8.7.1
  `CONNECT_ONLY=2L` y `curl_ws_*`, CA de `update_ca_bundle.hpp`).
- Target CMake `retronet_client` -> `native/build/libretronet_client.a`
  compilado para WUT; prueba host `native/tests/retronet_client_test.cpp`
  (en `run-host-tests.cmd`) en verde: codec, STUN loopback, fiable con
  perdida/reorden/duplicados, JSON rendezvous, Host+Guest directo y por relay
  WS simulado (hub tipo Durable Object), con UDP real en loopback.
- Lobby online real: `https://retronet.xolodev.dev`
  (Worker `retronet-lobby`, D1 `retronet-lobby`, Durable Object RelayRoom).
  Version desplegada `69c8b6b9-b884-4dbe-8923-9a084f7e14fa`; relay
  `wss://retronet.xolodev.dev/v1/relay?token=...`.
- Pendiente NET-14: integrar en motores/UI online de RetroU y validar en
  Wii U/Cemu contra el lobby real (el modulo C++ solo soporta relay WS, no el
  relay UDP del demonio autoalojado). Sin commit/push ni release.
- Pendiente acordado MAME-1 (2026-12-29): crear RetroU MAME (app/core MAME
  para romsets MAME no cubiertos por FBNeo) **despues de liberar lo de los
  servidores online**; no iniciar antes.
- Contexto historico previo sigue abajo.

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
