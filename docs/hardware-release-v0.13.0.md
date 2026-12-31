# Validación v0.13.0 — RetroNet y juego online con descubrimiento de salas

Release estable del 2026-12-30. Incluye RetroNet (lobby HTTPS, descubrimiento
de salas, partida rápida/personalizada, hole punching UDP y relay WebSocket de
respaldo) en NES, SNES y FBNeo, además de los commits NET-14/NET-15
(`7626f96`) y NET-16 (`c3d0382`). RPX se incluye sin prueba física (REL-4
descartado). Pendiente la prueba en Wii U física.

## Confirmado por el usuario en Cemu (dos instancias WUHB)

### NES y SNES (NET-14/NET-15, 2026-12-29)

- Partida rápida (auto-lanzamiento de ROM por sistema + hash aunque el nombre
  difiera) y Partida personalizada (código + contraseña opcional, sala oculta).
- Filtro forzado por sistema de la sala y hash de contenido.
- Expulsión del invitado, cierre normal que elimina la sala del listado, host
  desconectado abruptamente sin congelar la app, savestates correctos y sala
  huérfana limpiada por TTL de 45 s.
- Tirones en SNES atribuidos a la carga de dos Cemus en el mismo PC
  (`run_avg` 11–16 ms, pico 33–66 ms frente a ~2,3 ms de NES).

### FBNeo (NET-16, 2026-12-30)

- Sala abierta por plataforma (`neogeo`/`pocket`/`cps`) y Partida rápida con
  auto-lanzamiento; varias pruebas con host + invitado.
- Partida con **4 jugadores**: funciona correctamente, sin congelaciones ni
  desconexiones.
- **Autoasignación de puertos/slots** correcta.
- **Sin tirones** tras mover poll/heartbeat del lobby a hilos propios y pasar
  el cruce hilo de juego/red a `SpinLock` (se eliminaron los bloqueos HTTPS
  periódicos del bucle de red).
- Cierre de invitado abrupto: el host limpia peer/slots y sigue jugando;
  reconexión de un invitado nuevo sin rechazos viejos.
- Diagnóstico de las pruebas intermedias (documentado en
  `docs/retronet-client.md`):
  - 1.ª prueba: host congelado al irse el invitado (faltaba propagar
    `popDisconnected`) y rechazo viejo al reutilizar el id lógico.
  - 2.ª prueba: el host quedaba bloqueado tras el `Welcome` porque los
    heartbeats HTTP del lobby corrían dentro del bucle de red (Cemu: HTTPS
    ~0,7–1 s cada 15 s y reconexión WS con timeout 10–15 s > timeout de peer).
  - 3.ª prueba: watchdog `multi_loop_stalled role=host stage=2 iter=3386`
    mostró el deadlock entre hilo de juego y de red en el `std::mutex`
    compartido de `MultiBridge` (en Cemu/WUT perdía el despertar con alta
    contención). Se sustituyó por `retronet::SpinLock` y se sacó el envío de
    la cola fuera del lock; el invitado ya no se queda colgado y el host no se
    congela.

## Cambios relevantes de la ronda

- `native/src/netplay_retronet.{hpp,cpp}`: `Bridge` (NES/SNES) y `MultiBridge`
  (FBNeo, ids lógicos 1..5 ↔ peerId de 32 bits), `probeRoom`, `listRooms`,
  búsqueda asíncrona, estado/ruta/error, watchdog y logs de red.
- `native/src/retronet/`: cliente C++/WUT (`HostSession`/`GuestSession`,
  STUN, relay WebSocket libcurl+mbedTLS, capa fiable), `asyncLobby` (hilos de
  lobby/heartbeat propios en producción), WS no bloqueante tras handshake y
  reconexión 4/6 s, `rn_spinlock.hpp`.
- `native/src/netplay.cpp/.hpp`: `retronet` en `netplay_config`, preflight,
  `RetronetSocketGuard`, logger por rol (`retronet_host.log`/`_guest.log`) y
  hook `netplay_retronet_set_role_hook`.
- `native/src/netplay_multi_transport.*`, `netplay_multi_session.*`,
  `gx2/gx2_core_test_main.cpp`: backend RetroNet multi-peer en FBNeo,
  plataforma → sistema de sala, sync con deadline real de 10 s, 8 KB/frame y
  `StateEnd` único, limpieza de peer caído, logs por rol
  (`retrou_rpx_host.log`/`_guest.log`, `retrou_ui_host.log`/`_guest.log`).
- Lobby Cloudflare (`C:\proyectos\RetroNet\cloudflare`): v0.2.1 con
  `listed`, migración D1 `0003_listed.sql`, relay Durable Object; dominio
  `https://retronet.xolodev.dev`.
- `native/CMakeLists.txt`: `RETROU_RETRONET=1` y `retronet_client` enlazados
  en `retrou_nes_gx2`, `retrou_snes_gx2` y `retrou_fbneo_gx2`.

## Validación local

- Siete apps compiladas/stageadas (WUHB + RPX) y coincidentes por SHA-256 con
  `dist/wiiu/apps/`.
- Suite host completa en verde (incluye `retronet_client_test` con
  `testNetplayRetronetBridge` y `testNetplayRetronetMultiBridge`, más
  `netplay_room`, `netplay_multi_transport`, `netplay_nat`, etc.).
- Empaquetado con `python tools/package_release.py --version v0.13.0 --stable`.

## Pendiente

- Prueba de RetroNet en Wii U física (TLS/WSS con la CA del actualizador,
  relay del Durable Object, red real/CGNAT y falsos cortes con timeout de
  10 s). Igual que NET-14/NET-15/NET-16, no se declara validación física.
- RPX/Tiramisu: sin prueba física (REL-4 descartado).
