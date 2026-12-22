# Contexto activo

## Tarea actual
- `memory-bank/`, `scripts/gen-deps.py`/`gen-deps.sh`, `AGENTS.md` y los
  cambios de netplay/UI ya están commiteados (`2c61579`, `5a90a8b`); las seis
  apps Libretro/Atari están compiladas y stageadas en `dist/` (21/12 19:50).
- Diagnóstico del cierre de Cemu en NES (21/12 21:18, guest sin sala):
  - `retrou_rpx.log.1` termina en `netplay_session_init_ok role=guest` y Cemu
    muere ~0,4 s después; el minidump `Cemu.exe.12128.dmp` muestra la excepción
    original `0x80000003` (int3 de `assert_dbg`) en `CEMU+0x324dba`
    (`nsysnetExport_setsockopt`, fallo de host `setsockopt(TCP_NODELAY)`),
    enmascarada como `0xc0000409` durante el despacho SEH.
  - Causa: en Windows/Cemu `getpeername()` devuelve éxito con una dirección
    remota aunque el `connect()` no bloqueante siga pendiente/rechazado; el
    guest marca conectado, llama a `socket_set_nodelay()` y Cemu hace
    `assert_dbg()` al fallar `setsockopt(TCP_NODELAY)`.
  - Los dumps previos (16:45 y 19:26) tienen la misma excepción original
    `CEMU+0x324dba`; la hipótesis anterior de `getsockopt(SO_ERROR)` era
    incorrecta.
- Pendiente de autorización del usuario: corregir `socket_peer_ready()` en
  `__WUT__` (confirmar con `send(fd, "", 0, 0) == 0` tras `getpeername`),
  actualizar docs/memory-bank, recompilar y stagear.
- Segunda ronda aplicada 21/12 (sin probar aún en hardware):
  - `netplay.cpp`: `socket_peer_ready()` confirma con `send(0)`; nuevo
    `netplay_drop_connection()` y `netplay_probe_room()`.
  - Preflight del guest antes de cargar ROM; si no hay sala no inicia la ROM y
    avisa en biblioteca.
  - Host: rechazo/expulsión/desconexión deja la sala abierta y sigue en solo
    (`netplay_session_reset_host`, `handleHostPeerDrop`), con avisos de
    expulsión y desconexión acordados. El motivo de rechazo solo se muestra en
    el guest; el mensaje de unión solo en el host.
  - HUD ping/retardo/jugadores solo con menú rápido abierto (host/guest); sin
    «Sala abierta. Esperando invitado...».
  - Trucos online: claves `cheat.N` en el perfil (límite 3072 bytes), envío al
    conectar y `PROFILE` de actualización si el host cambia trucos; invitado
    aplica códigos en el core y no puede editarlos online. Descarga de trucos
    oculta durante la ROM y cancelada al lanzar (Libretro y N64).
  - SNES: `NETPLAY_MAX_STATE_SIZE` = 2 MiB (savestate 823407 bytes) para evitar
    `state_too_large`.
  - `kick_at`/`join_at` se limpian al guardar sala desde la UI (dejar de
    autodisparar el kick de depuración).
  - Compiladas y stageadas las siete apps (seis Libretro/Atari + N64); suite
    host completa en verde (pendiente validación Cemu/Wii U).
- Tercera ronda 22/12 (en curso):
  - Preflight del guest ahora hace handshake real de solo lectura (AUTH,
    huella, perfil) antes de cargar la ROM: contraseña incorrecta o ROM
    distinta no inician ROM; el host valida en `host_handshake_phase`
    ejecutando frames en solo, sin pausar ni mostrar Sincronizando. Solo
    transiciona a SYNCING cuando el guest real envía READY.
  - Savestates online: host guarda/carga un slot y envía el estado al guest
    (`NETPLAY_MSG_SLOT_STATE_START/CHUNK/END/ACK`); el guest aplica/guarda el
    mismo estado y ambos reinician la línea de tiempo conservando la pausa.
    El host no reanuda hasta recibir ACK (`netplay_session_shared_state_pending`).
  - SNES rendimiento: estado > `NETPLAY_ROLLBACK_MAX_STATE_SIZE` (128 KiB)
    activa `delay_only_mode`: sin savestate por frame ni rollback; espera la
    entrada remota real de cada frame y mantiene hashes cada 60 frames. El
    NES conserva rollback normal. Sincronización usa 64 trozos/frame y búfer
    TX de 64 KiB.
  - Menú guest: 5 opciones (`Continuar, Invitar, Mapear controles, Abandonar
    sala, Salir del juego`). «Abandonar sala» reinicia la ROM para cargar SRAM
    local si el guardado es aparte; si es compartido sigue jugando normal.
    «Salir del juego» desconecta y vuelve a la biblioteca.
  - Compiladas y stageadas las siete apps (seis Libretro/Atari + N64) con
    protocolo v5; suite host completa en verde, incluido el escenario nuevo
    `delay only estado grande` (200000 bytes, activa `delay_only_mode`).
  - Pendiente validación en Cemu/Wii U (ambos lados con build v5): rendimiento
    SNES, preflight, savestates compartidos, menú guest y desconexiones.

## Decisiones técnicas recientes
- Protocolo netplay v5 (v4 + mensajes `NETPLAY_MSG_SLOT_STATE_*` para
  savestates compartidos host→guest). Cemu y SD deben usar el mismo build.
  Username local, host inicia en solo y guest entra en caliente, Invitar en
  menús de host/guest, máximo 2 jugadores real.
- El username se guarda en `sd:/retrou/config/netplay-user.conf` y se comparte
  entre todas las apps; `netplay.conf` conserva el valor por app como respaldo.
- En WUT/Cemu no se llama `getsockopt(SO_ERROR)` (Cemu hace assert si es != 0);
  tampoco basta `getpeername` en Windows/Cemu (éxito con connect pendiente):
  confirmar conexión real antes de `setsockopt(TCP_NODELAY)`.
- El menú rápido se construye con `CoreMenuItem` dinámico; no usar índices fijos.
- Trucos Libretro (NES/SNES/GBA/GB/GBC/MSX) usan `retro_cheat_set/reset` del
  core; FBNeo y Atari indican «Trucos no disponibles».
- `.context/deps.json` se regenera con tree-sitter y se ignora en git.

## Archivos en progreso
- `memory-bank/*.md` (nuevo)
- `scripts/gen-deps.py`, `scripts/gen-deps.sh` (nuevo)
- `AGENTS.md`, `.gitignore`
- Cambios sin commitear de la ronda anterior:
  `native/src/gx2/gx2_core_test_main.cpp`, `native/src/netplay.cpp`,
  `native/tests/netplay_session_test.cpp`

## Siguientes pasos
- Regenerar `.context/deps.json` tras cualquier cambio de imports/firmas.
- Verificar compilación/staging de las seis apps Libretro/Atari y actualizar
  documentación de validación de la ronda anterior.
- Validar en Wii U/Cemu username compartido, invitación, unión a sala
  inexistente, orden de menús, toasts y trucos.
