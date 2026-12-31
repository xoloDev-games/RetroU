# Netplay NES — Fase 1.11 / NET-2 y Fase 2 local

Rama de desarrollo: `feat/netplay`. Fecha local: 2026-12-20.
Estado Fase 1.11: implementado, compilado y con **todas las pruebas en hardware
confirmadas por el usuario**. `NET-2` queda ✅ en `PENDIENTES.md`.

Estado Fase 2: implementado y verificado con pruebas host (2026-12-21). La
prueba en Wii U WUHB/Aroma queda pendiente (`NET-3` en `PENDIENTES.md`); no se
afirma validación física de esta fase.

## Alcance de esta ronda

- Solo NES es el objetivo de prueba actual. SNES comparte el módulo y compila,
  pero no forma parte de esta validación.
- Se completan y conectan los módulos existentes `netplay_session`,
  `netplay_buffer`, `netplay_delay`, `netplay_desync`, `netplay_format` y el
  transporte TCP. No se crea un módulo lockstep paralelo.
- El transporte usa TCP con `TCP_NODELAY` y marco de longitud big-endian de
  4 bytes; los mensajes llevan el encabezado `netplay_format` (`NP`, versión 1,
  tipo y longitud little-endian).
- El host inyecta su entrada local en el puerto 0 del core y la remota en el
  puerto 1. El guest inyecta su entrada local en el puerto 1 y la remota en el
  puerto 0. Ambos capturan la entrada física de su mando configurado como P1.
- `netplay.conf` se lee solo al arrancar la app, en
  `sd:/retrou/config/<sistema>/netplay.conf` (para NES:
  `sd:/retrou/config/nes/netplay.conf`). El host escucha en `INADDR_ANY`; el
  campo `host` de su configuración es informativo.

## Comportamiento de la sesión

1. **Conexión y handshake.** Al conectar se intercambian `READY`; el host envía
   `START` cuando ambos están listos y la sesión pasa a `PLAYING`. Los dos
   pares deben cargar la misma ROM y empezar en el frame 0; no hay transferencia
   inicial de savestate en esta fase.
2. **Retardo de entrada.** Al capturar la entrada física en el frame `t` se
   agenda para el frame `t + D` (`D` = `delay`, 0..10). El par recibe el mensaje
   `INPUT` con el número de frame aplicado `t + D` por adelantado; los primeros
   `D` frames se anuncian neutros. Localmente los primeros `D` frames aplican
   entrada neutra.
3. **Predicción y rollback.** Si aún no llega la entrada remota del frame se
   repite la última entrada remota real conocida. Al llegar una entrada real
   distinta se restaura el estado guardado en el frame más antiguo divergente,
   se reemula hasta el frame actual con `set_input(repeating=true)` y se guarda
   el estado corregido. El frame nuevo se presenta con `repeating=false`.
   Durante `repeating` se suprimen audio, vídeo y textura en `RplCore`.
   El historial de estados es circular (32 entradas) y se recicla; el límite de
   rollback es 28 frames. Si la ventana se supera se detiene el avance del core
   (`stall`) sin bloquear el bucle de interfaz; el estado sigue atendiendo la red.
4. **Desync.** Cada 60 frames confirmados (todos los frames hasta ese punto con
   entrada remota real) se intercambia un hash `STATE_HASH` calculado por
   FNV-1a sobre regiones de memoria del core (`SAVE_RAM`, `SYSTEM_RAM`,
   `VIDEO_RAM`, `RTC`), no sobre el estado serializado completo. Si difiere se
   registra `netplay_session desync frame=<n> local=<hash> remote=<hash>` y se
   incrementa el contador; no hay resincronización automática.
5. **Pausa, cierre y desconexión.** El menú rápido pausa/reanuda la sesión con
   `PAUSE`/`RESUME`. `CLOSE` avisa al par; una desconexión o cierre remoto
   termina la sesión (`netplay_session connection_lost` / `remote_close`) y la app
   vuelve al juego local sin bloquear la interfaz. Pausar no impide seguir
   atendiendo mensajes de red.

## Mensajes y registro

Los eventos de sesión se añaden al log `retrou_rpx.log` de la app con el prefijo
`netplay_session` (`connected`, `ready_sent`, `ready_received`, `start_sent`,
`handshake_complete`, `session_seeded`, `rollback`, `stall`, `desync`,
`local_pause`, `remote_pause`, `local_resume`, `remote_resume`, `local_close`,
`remote_close`, `connection_lost`) además de los ya existentes
`netplay_init`, `netplay_connected peer=...`, `netplay_disconnected` y
`netplay_cleanup`.

Para NES el archivo es `sd:/retrou/logs/nes/retrou_rpx.log`.

## Verificación local realizada

- `native/tests/run-host-tests.cmd`: suite host completa con código de salida 0.
- Nueva prueba `native/tests/netplay_session_test.cpp` (dos procesos reales por
  loopback TCP, core falso determinista con estado de 6000 bytes > 4 KiB):
  - retardos 0, 2 y 10 frames con 140 frames (> 32, recicla el buffer);
  - comprobación de entradas aplicadas local/remota por frame y hashes
    sincronizados en frame 120 sin desync;
  - rollback forzado con guest lento (rollbacks > 0, `repeating=true`
    observado, stalls > 0) sin desync;
  - desync inducido en el guest en el frame 100 detectado en el frame 120 con
    frame y hashes registrados.
- Compilación y staging de los siete pares WUHB/RPX con
  `bash native/build-retrou.sh` (`stage_apps`): OK. Los 14 binarios de
  `dist/wiiu/apps/` coinciden por SHA-256 con sus pares de `native/build/`.
  Esto no equivale a prueba en hardware.

## Resultado de las pruebas en hardware (2026-12-20)

El usuario confirma las siguientes pruebas completas:

### 1. Partida Super Mario Bros. 3 — guest Wii U vs host Cemu

Log revisado: `C:\Users\Lenovo\AppData\Roaming\Cemu\sdcard\retrou\logs\nes\retrou_rpx.log`
(build del 20/12 13:32, `role=host`, `delay=2`, ROM
`Super Mario Bros. 3.nes`).

Evidencia del host Cemu:

- Handshake completo: `connected local=1 remote=2`, `ready_sent`,
  `ready_received`, `start_sent`, `handshake_complete role=host delay=2`,
  `netplay_connected peer=2`, `session_seeded state_size=13837`.
- Sesión estable de ~7200 frames (24 bloques de 300 frames), sin `desync`, sin
  `stall` y sin `connection_lost`.
- Un único rollback en toda la sesión:
  `rollback earliest=5376 frames=19 total=1`; el camino de resimulación se
  ejercitó y el juego siguió sincronizado.
- Rendimiento del host Cemu: `run_avg_ms` ~1,8–2,2 ms, `run_max_ms` habitual
  2,3–3,6 ms, `audio_drops=0`.
- El atajo de emergencia abrió el menú rápido (`core_menu_home_opened
  source=emergency_combo`, `local_pause`) y la UI siguió respondiendo
  (`retrou_ui.log` con frames vivos).
- Cierre limpio: `local_close`, `netplay_cleanup`, `unloadGame` y
  `global_controls_restored` sin errores.

### 2. Pausa y reanudación coordinadas

Ambos pares registran `remote_pause` y `remote_resume` al abrir/cerrar el
menú rápido. La sesión se mantiene sincronizada.

### 3. Desconexión abrupta

El guest Wii U registra:

```
connection_lost
disconnected
session_ended
netplay_cleanup
```

El host Cemu confirma `remote_close` → `session_ended` → `netplay_cleanup`.
La sesión termina sin bloquear la interfaz y el juego puede volver a la
biblioteca.

### 4. Regresión con `enabled=0`

Sin `netplay.conf` en `sd:/retrou/config/nes/`:

- No hay `netplay_init` en el log — el módulo no se inicializa.
- ✅ **Arranque normal**: todos los hitos de boot se completan.
- ✅ **ROM carga**: `retro_load_game ok` para Super Mario Bros. 3.
- ✅ **Ejecución**: `retro_run before/after 0..2` — el juego corre.
- ✅ **Input**: `input summary: st0=0x0100 vpadOn=1 wpad=[-1,0] maps=[12,12]`
  — el mando funciona correctamente.

## Fase 2 — implementación local (2026-12-21)

Alcance implementado en `netplay_session` y `netplay_format` (protocolo v2):

- **Sala y handshake.** Ambos pares envían `HANDSHAKE`; la barrera de listos
  usa `READY` (inicial y confirmación tras aplicar el estado) y el host envía
  `START` solo cuando el guest aplicó el estado.
- **Huella de conexión.** `FINGERPRINT` de 32 bytes mediante callback
  `get_fingerprint` (opcional en el módulo; la app NES/SNES ya lo conecta); sin
  callback se registra `fingerprint_skipped`. Una huella distinta se rechaza con
  `session_rejected reason=fingerprint_mismatch`. El encabezado valida magic,
  versión de protocolo (`NETPLAY_PROTOCOL_VERSION`), tipo y longitud antes de
  aceptar cualquier mensaje.
- **Estado inicial en trozos.** El host captura su `core_serialize_size()` y
  envía `SYNC_START`, `SYNC_CHUNK` (offset u32, tamaño u16 little-endian y hasta
  1024 bytes de datos) y `SYNC_END`. El guest valida tamaño máximo (64 KiB),
  máximo de trozos (64), offsets secuenciales, límites y que el total coincida
  con su propio `core_serialize_size()` antes de reproducir; cualquier fallo
  produce rechazo controlado sin bloquear la interfaz. Tras aplicar el estado
  se reinicia la línea de tiempo de la sesión en ambos pares.
- **Retardo automático.** `PING`/`PONG` mide el RTT al conectar; el host fija el
  retardo en `max(2, ceil(rtt_ms / 17))` frames (10 máximo) y lo anuncia al
  guest con `DELAY` (`forced=0`) para que ambos usen el mismo valor. El host
  puede forzarlo con `DELAY` (`forced=1`) mediante
  `netplay_session_force_delay` o `netplay_session_send_delay`. No se cambia el
  retardo durante la partida.
- **Controles y slots.** Ambos pares anuncian `CONTROLS` (puertos, mandos por
  consola y flags); la negociación conserva el mínimo de puertos, suma los
  mandos aportados sin superar los puertos y registra `controls_negotiated`.
- **Pausa y mensajes de vida.** `PING`/`PONG` siguen activos durante la pausa;
  `PAUSE`/`RESUME`/`CLOSE`/`KICK` mantienen el comportamiento de Fase 1.
- **Unión en caliente.** `JOIN` solicita el estado; el host pausa el avance,
  reutiliza el camino de `SYNC_START/SYNC_CHUNK/SYNC_END` con su estado actual y
  ambos pares reinician la línea de tiempo al reanudar. El guest puede
  solicitarlo con `netplay_session_send_join_request`.

Mensajes nuevos registrados en `retrou_rpx.log`: `handshake_sent`,
`handshake_received`, `fingerprint_*`, `sync_start_*`, `sync_state_captured`,
`sync_applied`, `sync_end_sent`, `sync_ready_sent`, `ready_ack_received`,
`controls_sent`, `controls_received`, `controls_negotiated`, `rtt_ms`,
`auto_delay`, `delay_auto_sent`, `delay_forced`, `delay_forced_sent`,
`delay_applied`, `join_requested`, `join_request_sent`, `join_handle`,
`join_state_captured`, `force_delay`, `local_kick` y
`session_rejected reason=...`.

### Integración en la app NES/SNES (Fase 2.5 local)

- `netplay_identity`: calcula SHA-256 del contenido de la ROM con caché en
  `sd:/retrou/config/<sistema>/netplay-hash-cache.conf` (ruta, tamaño y fecha),
  hash del perfil de opciones de core y huella final de 32 bytes con versión de
  app, versión de protocolo (`NETPLAY_PROTOCOL_VERSION`), sistema, nombre y
  versión del core, hash de contenido, BIOS (`none` en NES/SNES) y perfil.
- La app pasa `get_fingerprint` a la sesión y registra
  `netplay_fingerprint app=... protocol=... system=... core=... content_sha256=...
  profile_sha256=... biometric=...` antes de conectar.
- `netplay.conf` añade opciones de depuración para la prueba física:
  - `force_delay=0..10`: el host fuerza ese retardo y lo anuncia (`forced=1`);
    desactivado si se omite o es negativo.
  - `join_at=<frames>`: el guest solicita unión en caliente al llegar a ese
    frame jugado (`netplay_join_triggered`).
  - `kick_at=<frames>`: el host expulsa al guest al llegar a ese frame
    (`netplay_kick_triggered`).
- Aviso visible sobre el juego mientras la sesión está en `Conectando...`,
  `Sincronizando...` o `Juego en pausa` (pausa remota). Los textos se precalientan
  al arrancar para no crear glifos a mitad de frame.
- `netplay_session_kick` envía `KICK` y cierra la sesión local; el guest
  registra `remote_kick peer=2` y ambos vuelven a la biblioteca.

Verificación local 2026-12-21:

- `native/tests/netplay_format_test.cpp`: 15/15, incluidos fingerprint,
  sync start/chunk/end, controles, retardo, expulsión, unión y rechazo de
  cabeceras inválidas.
- `native/tests/netplay_session_test.cpp`: 7 escenarios de dos procesos TCP en
  loopback (retardos 0/2/10 con retardo automático efectivo, rollback, desync,
  unión en caliente y expulsión del host) con código de salida 0.
- `native/tests/netplay_identity_test.cpp`: SHA-256 NIST, caché por
  ruta/tamaño/fecha, invalidación al cambiar la ROM y sensibilidad de la huella
  a versión de protocolo, contenido, perfil, BIOS y core.
- Resto de pruebas netplay host (buffer, módulo, transporte, delay, desync y
  simulador) en verde.
- `retrou_nes_gx2` y `retrou_snes_gx2` (Wii U) compilan, enlazan y quedan
  stageados en `dist/wiiu/apps/RetroNESU/` y `RetroSNESU/` (WUHB y RPX con el
  mismo SHA-256 que `native/build/`).
- Pendiente de prueba en Wii U WUHB/Aroma: sync inicial, huella con ROM/core/
  perfil reales (incluido rechazo por ROM o perfil distinto), retardo automático
  y forzado con latencia real, controles, unión en caliente, expulsión y
  rechazo de paquetes corruptos enviados a mano. La integración posterior de
  Fases 2.5–4 se describe en la sección siguiente.

### Resultado de las pruebas en Wii U WUHB/Aroma (NES) — 2026-12-21

Logs revisados: `C:\Users\Lenovo\AppData\Roaming\Cemu\sdcard\retrou\logs\nes\retrou_rpx.log`
y `E:\retrou\logs\nes\retrou_rpx.log`, ambos con `build Dec 21 2026 12:13:37`.

- **Rechazo por ROM distinta (SMB3 host vs SMB2 guest): OK.** Conectaron,
  intercambiaron fingerprint (content `5745a73c...` vs `41300bc4...`) y ambos
  registraron `fingerprint_mismatch` → `session_rejected reason=fingerprint_mismatch`
  → `netplay_session_ended` → `netplay_cleanup`. Cada juego siguió en local por
  separado, comportamiento esperado del rechazo.
- **Sesión completa (SMB3 en ambos): OK.**
  - Sync inicial de 13837 bytes en 14 trozos; `sync_applied` en guest y
    `handshake_complete` en ambos con `delay=3`.
  - Retardo automático: host midió RTT 35/38 ms y anunció `delay=3`; guest lo
    recibió y aplicó (`forced=0`).
  - Controles: `controls_negotiated ports=2 gamepads=2 flags=0`.
  - Unión en caliente: guest `join_request_sent` / `netplay_join_triggered
    frame=300`; host `join_handle`; segunda sincronización de 13837 bytes en 14
    trozos y segundo `handshake_complete` en ambos.
  - Expulsión: host `local_kick peer=2` / `netplay_kick_triggered`; guest
    `remote_kick peer=2`; ambos `netplay_session_ended` y `netplay_cleanup`.
  - Sin `desync`, `stall`, `connection_lost`, `invalid_message` ni
    `sync_size_mismatch` durante la sesión.
- **Incidencia observada (sin causa confirmada):** una primera sesión SMB3/SMB3
  anterior a las anteriores quedó en `Conectando...` en ambos pares y ambos
  cerraron por menú (`local_close`, `netplay_cleanup`) sin que apareciera
  `netplay_session connected` en ningún log. No hay error de fingerprint ni de
  sync en esa sesión; el transporte no registra intentos TCP fallidos, por lo
  que no se puede atribuir a una causa concreta. Repetir la prueba si vuelve a
  ocurrir y conservar ambos logs.
- **SNES:** configurado y compilado, pendiente de prueba física.
- **Pendiente de esta ronda:** `force_delay` en hardware, rechazo por perfil
  distinto, paquete corrupto manual y confirmación SNES.

## Implementación Fases 2.5–4 (2026-12-21, integración en app NES/SNES)

Protocolo v3 (`NETPLAY_PROTOCOL_VERSION=3`):

- **Huella estructurada** de 84 bytes: versión de protocolo, versión de app,
  hashes de 16 bytes de core, contenido, BIOS y perfil. Cada diferencia
  produce `REJECT` con código y texto legible (`version de protocolo distinta`,
  `version de la aplicacion distinta`, `compilacion del core distinta`,
  `ROM distinta`, `BIOS distinta`, `perfil...`, `contrasena incorrecta`); el
  receptor registra `remote_reject` y se muestra el motivo en pantalla.
- **Contraseña opcional** por sala: `AUTH` con SHA-256 de 32 bytes; cada lado
  valida la del par si tiene contraseña configurada.
- **Perfil 2.5**: el host envía `PROFILE` (prefijo de 16 bytes con el hash de su
  perfil + opciones/trucos serializados de forma canónica, máx. 2048 bytes).
  El guest comprueba el prefijo contra la huella del host, guarda
  `sd:/retrou/config/<sistema>/online/<16hex>/profile.conf` y aplica las
  opciones como capa autoritativa de la partida online; al arrancar con
  `netplay.conf` habilitado se carga ese perfil online. Logs:
  `profile_sent`, `profile_received`, `profile_applied`, `profile_same`,
  `netplay_online_profile_saved`, `netplay_online_profile_loaded`.
  NES/SNES no tienen editor de trucos; el perfil admite claves `cheat.*` si el
  sistema las aporta en el mapa de opciones.

Persistencia online (Fase 3):

- Directorios separados: `sd:/retrou/saves/<sistema>/online/<16hex>/` para SRAM
  y `sd:/retrou/config/<sistema>/online/<16hex>/` para perfil.
- Al iniciar netplay se siembra la SRAM online desde la local si no existe y se
  cambia el directorio de guardado del core al online; la SRAM local no se toca
  durante la partida.
- Checkpoints cada 30 s solo con `confirmed_count == frame_count` y SRAM con
  hash cambiado, escritos por un hilo escritor (`AsyncSramWriter`) con temporal,
  flush, cierre, renombrado y rotación de hasta 3 copias `.bak.1..3`.
- Al cerrar se vacía la SRAM, se para el hilo y se registra
  `netplay_online_sram_flush`. Si el modo es compartir progreso (guest) o el
  host no eligió partida aparte, se copia la SRAM online sobre la local con
  rotación de 3 respaldos (`netplay_sram_commit_local`) y se restaura en memoria
  la SRAM local al salir de la sesión (`netplay_local_sram_restored`).
- Diálogo de SRAM en el guest al conectar: «Compartir progreso del host»
  (respalda la local y la reemplaza al terminar) o «Guardar aparte» (la local
  no cambia). El host elige «Partida aparte» en Crear sala.

Interfaz (Fase 4):

- En la biblioteca, `X` abre el menú «Opciones de la ROM» replicado de N64:
  «Añadir/Quitar de favoritos», «Trucos» y «Partida online» (esta última solo
  en apps con netplay, NES/SNES). N64 conserva su menú de favoritos + Trucos.
  Desde «Partida online» se entra a Crear sala / Unirse a sala / Salir. El pie
  de biblioteca muestra `X OPCIONES`.
- Crear sala automática: detecta la IP local y muestra IP y puerto; deja
  editables la contraseña y el máximo de jugadores (2 reales: host + invitado),
  con una pantalla «Avanzadas…» para el puerto y «Partida aparte» sí/no. Aviso
  de privacidad y texto informativo de que UPnP no está incluido (abrir el
  puerto TCP manualmente).
- Unirse a sala: nombre de usuario local (`username=` en `netplay.conf`, por
  defecto `Invitado`), IP/host, puerto, contraseña, última sala recordada y
  guardado de hasta 5 salas recientes en `netplay-rooms.conf`.
- Protocolo v4: el nombre de usuario se intercambia con `NETPLAY_MSG_USERNAME`
  y forma parte de la barrera de listos. El host inicia la ROM de inmediato y
  juega en solo; cuando entra un guest se ejecuta el handshake y la
  transferencia de estado en caliente, reanudando ambos desde el estado actual.
- Menús de sala: el host tiene «Invitar», «Expulsar invitado» (si hay guest) y
  «Cerrar sala»; el guest tiene «Invitar» y «Abandonar sala». La sección
  «Invitar» muestra IP, puerto, contraseña (si se definió en esta sesión; si
  solo hay hash, indica «definida en netplay.conf») y máximo de jugadores.
- Aviso al conectar: `<<Usuario>> se ha conectado a la partida` en el host y
  confirmación en el guest, mediante banner temporal.
- El host no espera a un guest para avanzar; el timeout de conexión de 5 s
  sigue aplicando solo al guest que no encuentra la sala.
- `netplay.conf` añade `password=` (texto que se convierte a SHA-256) o
  `password_sha256=` (64 hex) y `separate_save=0/1`. La UI guarda el hash y
  recientes; nunca escribe contraseña en claro. `enabled` ya no autostartea:
  lanzar un juego con `A` desde la biblioteca inicia siempre en local, sin
  cargar perfil online ni abrir sesión. Solo se activa si la sala se armó desde
  el menú `X` → Partida online (crear sala como host o configurar unión como
  guest); ese armado es de un solo uso y se consume al lanzar el juego.
  `auto_start=1` queda solo como opción de depuración.
- Si el guest no encuentra la sala en 5 s, la sesión se cierra con el mensaje
  en pantalla «Sala no encontrada o host no disponible» y el log
  `connection_timeout`; no se queda colgado en Conectando ni cierra la app.
- Menú del cliente (HOME como guest durante PLAYING): no pausa el juego, envía
  entrada neutral mientras está abierto, permite mapear controles y abandonar
  la sala.
- Menú rápido del host: guardar/cargar estados (solo host), Ajustes con lista
  blanca (solo `@controls` cambiable durante la sala; audio/vídeo/filtros/CRT/
  opciones de ROM bloqueadas con aviso), Reiniciar bloqueado, Expulsar invitado
  y Cerrar sala. El guest no puede guardar/cargar estados online.
- HUD sobre el juego: Ping, Retardo y Jugadores; avisos Conectando,
  Sincronizando y Juego en pausa; banner de errores/rechazos en pantalla.

Verificación local 2026-12-21 (fases 2.5–4):

- `netplay_format_test`: 17/17 (fingerprint estructurado, auth/reject,
  username v4, sync, controles, retardo, unión, cabeceras inválidas).
- `netplay_session_test`: 11 escenarios en loopback: retardos 0/2/10,
  rollback, desync, unión en caliente, expulsión, intercambio de perfil,
  contraseña correcta, contraseña incorrecta y host iniciando solo con guest
  entrando en caliente.
- `netplay_identity_test` y `netplay_persistence_test`: SHA-256/caché, perfil
  canónico/parseo/capa, rutas online, escritura atómica, rotación de 3
  respaldos, copia segura, escritor asíncrono y flush.
- `retrou_nes_gx2`, `retrou_snes_gx2`, `retrou_gba_gx2` y
  `retrou_atari2600_gx2` compilan; NES/SNES quedan stageados en `dist/` con
  WUHB/RPX.
- Pendiente de prueba física: UI completa (crear/unirse, teclado, contraseña,
  diálogo SRAM, menú cliente, expulsión/cierre desde menú), perfil online entre
  pares con opciones distintas, checkpoints de 30 s, respaldos/restauración de
  SRAM, y confirmación SNES. Fase 5 (UPnP/NAT-PMP y diagnóstico de red) no está
  implementada.

## Correcciones de la ronda 2026-12-21

- Usuario compartido entre todas las apps en `sd:/retrou/config/netplay-user.conf`;
  por defecto `Invitado`. Se puede editar en Crear sala y Unirse a sala, y el
  host también lo usa. `netplay.conf` conserva `username=` por app como respaldo.
- El cierre de Cemu al unirse a una sala inexistente se debía a que en
  Windows/Cemu `getpeername()` devuelve éxito con la dirección remota aunque el
  `connect()` no bloqueante siga pendiente o rechazado; el guest llamaba a
  `setsockopt(TCP_NODELAY)` sobre un socket aún no conectado y Cemu hace
  `assert_dbg` cuando el `setsockopt` del host falla. En `__WUT__` ya no se usa
  `getsockopt(SO_ERROR)` y `getpeername()` se confirma con un `send()` de 0
  bytes (`socket_peer_ready()`); si no hay sala, la sesión cierra a los 5 s con
  «Sala no encontrada o host no disponible». (Los minidumps de 16:45, 19:26 y
  21:18 muestran la misma excepción original `0x80000003` en `CEMU+0x324dba`,
  dentro de `nsysnetExport_setsockopt`.)
- Menú rápido con orden dinámico (`CoreMenuItem`): `Invitar` es la segunda opción
  tras `Continuar`; `Trucos` va después de `Ajustes` como en N64; `Cerrar sala`,
  `Salir del juego` y `Cerrar aplicación` son las últimas opciones (el guest
  conserva `Abandonar sala` antes de salir/cerrar).
- El toast de sala creada/configurada desaparece al pulsar `A` para iniciar una
  ROM desde la biblioteca.
- Pruebas host: `netplay_session_test` añade el escenario de guest sin sala
  existente (timeout de 5 s) y sigue en verde (12 escenarios). Las seis apps
  Libretro/Atari compilan y quedan stageadas.

## Segunda ronda de correcciones (2026-12-21)

Cambios incluidos tras las pruebas en NES/SNES:

- **Preflight del guest:** antes de cargar la ROM, el guest hace
  `netplay_probe_room()` contra host:puerto con el timeout de 5 s. Si no existe
  la sala o no se puede conectar, no se inicia la ROM: se queda en la biblioteca
  con el aviso «Sala no encontrada o host no disponible» y los logs
  `netplay_preflight_failed`/`netplay_preflight_ok`.
- **Rechazo y sala del host:** si el guest es rechazado (contraseña, ROM,
  protocolo/core/BIOS/perfil, sincronización), el host registra
  `netplay_host_peer_rejected` y reinicia su sesión a sala abierta en solo
  (`netplay_host_room_waiting`) sin mostrar el motivo en pantalla; el motivo
  solo se muestra en el guest. El host conserva el listener y admite otro guest.
- **Expulsar invitado:** el host muestra `<<usuario>> ha sido expulsado del
  servidor` y el guest `has sido expulsado del servidor`; ambos quedan
  cubiertos por `netplay_host_kick`/`netplay_guest_kicked`. La sala del host
  sigue abierta esperando otro invitado.
- **Mensajes de unión:** el host mantiene `<<usuario>> se ha conectado a la
  partida`; el guest ya no muestra ningún mensaje de unión (solo lo registra en
  `netplay_guest_connected`).
- **HUD y avisos:** la línea `Netplay Ping ... Retardo ... Jugadores ...` solo
  se dibuja con el menú rápido abierto (host `coreMenu`; guest
  `netplayClientMenu`). Se eliminó «Sala abierta. Esperando invitado...». Los
  estados `Conectando...`, `Sincronizando...` y `Juego en pausa` siguen
  visibles.
- **Desconexiones:** si el host pierde al guest muestra `Se perdio la conexion
  con <<usuario>>` (o `<<usuario>> ha abandonado la sala` si fue cierre normal)
  y sigue en sala en solo; el guest que pierde al host muestra `Se perdio la
  conexion con el servidor`. La SRAM online se vacía/restaura con los respaldos
  atómicos existentes (`netplay_online_sram_flush`, `netplay_local_sram_restored`
  y rotación `.bak.1..3` cuando aplica).
- **Perfil/trucos online:** el perfil serializado admite claves `cheat.N` con
  los códigos activos del host (límite de perfil ampliado a 3072 bytes). El host
  las envía en la conexión y, si cambia trucos durante la partida, reenvía
  `PROFILE` (`netplay_profile_update_sent` / `profile_update_applied`) para que
  el guest aplique los mismos trucos antes de reanudar. El guest no puede
  cambiar trucos mientras está en partida online. El guest aplica el perfil y
  guarda el perfil online (incluidos los trucos) como antes.
- **Descarga de trucos:** mientras hay una ROM en ejecución ya no se ofrece
  «Descargar trucos» en el panel (Libretro y N64); las descargas pendientes se
  cancelan al lanzar el juego (`prepareLaunch`/`prepareRetroCheats`). En la
  biblioteca (antes de lanzar) sigue disponible.
- **SNES `state_too_large`:** `NETPLAY_MAX_STATE_SIZE` sube de 64 KiB a 2 MiB
  para cubrir el savestate de Snes9x (823407 bytes en el log). La transferencia
  usa los mismos trozos de 1 KiB (4 por frame).
- **Opciones de depuración:** al guardar sala desde la UI se limpian `kick_at`
  y `join_at` para que no queden activos en sesiones normales; si un
  `netplay.conf` antiguo conserva `kick_at=900`, conviene borrar la línea. El
  `force_delay` sigue disponible para la prueba de retardo forzado.
- `netplay_session_reset_host()` y `netplay_drop_connection()` mantienen el
  listener del host al caer/rechazar/expulsar un guest.
- Verificación local: suite host completa en verde (`netplay_session_test`
  incluye comprobación de `reset_host` y del límite de estado SNES; pruebas de
  trucos actualizadas) y las siete apps recompiladas y stageadas (seis
  Libretro/Atari + N64 con el panel de trucos actualizado). Pendiente de
  validar en Cemu/Wii U.

## Tercera ronda (2026-12-22)

Protocolo v5 (requiere actualizar Cemu y SD al mismo build):

- **Validación previa del guest:** antes de cargar la ROM el guest hace un
  handshake de validación (`preflight_only`: AUTH, username, controles, huella
  y perfil, sin enviar READY ni sincronizar). Contraseña incorrecta, ROM
  distinta, protocolo/app/core/BIOS incompatible se rechazan sin iniciar la
  ROM; el motivo se muestra en la biblioteca del guest.
- **Validación del host sin pausar:** mientras un guest se valida, el host
  permanece en `PLAYING` con `host_handshake_phase` y sigue ejecutando frames
  en solo; solo pasa a `SYNCING` cuando el guest real envía READY. Un intento
  fallido o un preflight no congelan ni muestran «Sincronizando...» en el host.
- **Rendimiento SNES:** con savestates mayores de 128 KiB
  (`NETPLAY_ROLLBACK_MAX_STATE_SIZE`) se activa `delay_only_mode`: no se
  serializa el estado en cada frame ni se mantiene el buffer de rollback; cada
  par espera la entrada remota real del frame y sincroniza hashes cada 60
  frames. NES conserva rollback por frame. La transferencia de estado usa 64
  trozos por frame y búfer TX de 64 KiB para acortar la pausa de sync/join.
- **Savestates online compartidos:** al guardar/cargar un slot en partida
  online, el host envía el estado al guest con
  `NETPLAY_MSG_SLOT_STATE_START/CHUNK/END`; el guest aplica el estado, guarda
  el mismo slot y ambos reinician la línea de tiempo en pausa
  (`shared_state_begin/ack/applied`). El host no reanuda hasta recibir el ACK.
- **Menú del guest:** `Continuar`, `Invitar`, `Mapear controles`,
  `Abandonar sala`, `Salir del juego`. «Abandonar sala» se desconecta y sigue
  en local: si el guardado es aparte reinicia la ROM para cargar la SRAM
  local; si es compartido continúa la partida. «Salir del juego» desconecta y
  vuelve a la biblioteca.
- Verificación local 2026-12-22: suite host completa en verde, incluido el
  escenario nuevo `delay only estado grande` (estado falso de 200000 bytes,
  activa `delay_only_mode`, sin rollback y con hashes cada 60 frames). Las seis
  apps Libretro/Atari y N64 se compilan y stagean.
- Pendiente de validar en Cemu/Wii U: rendimiento SNES con `delay_only_mode`,
  preflight de contraseña/ROM sin iniciar ROM ni pausar al host, savestates
  compartidos y nuevas opciones del menú guest.

## Límites conocidos de Fase 1.11

- Sin resincronización automática tras desync; se registra y continúa (la
  recuperación de desync del plan 2.13 no está implementada en esta ronda).
- La captura física local usa la configuración de P1 del mando; la Fase 2/4
  añade HUD de estado y menús de sala, sin menú completo de opciones online.
- Si se supera la ventana de rollback se detiene el avance del core (`stall`)
  hasta recibir entrada remota; no se bloquea la interfaz.

## Cuarta ronda (2026-12-22): protocolo v6

Requiere actualizar Cemu y SD al mismo build (v5/v6 incompatibles).

- **Sincronizando sin esperar al dialogo SRAM:** el guest bloquea el envio de
  `READY` (`netplay_session_block_ready`) hasta que el usuario elige
  ?Compartir progreso del host? o ?Guardar aparte?. El dialogo se abre al
  iniciar la sesion del guest. Mientras tanto el host permanece en
  `host_handshake_phase`, ejecutando frames en solo y sin mostrar
  ?Sincronizando...?; solo pasa a `SYNCING` cuando llega el `READY` real.
  La transferencia breve del estado ocurre despues, ya sin dialogo pendiente.
- **Velocidad real del core SNES en `delay_only`:** el bucle de sesion sigue un
  reloj real de ~59,94 Hz (`NETPLAY_DELAY_ONLY_FRAME_US = 16683`). Si falta la
  entrada remota de un frame, la espera no pierde tiempo de emulacion: al
  llegar se recuperan los frames atrasados en rafaga (hasta 3 por vuelta,
  presentando solo el ultimo, con deuda maxima de 8 frames). Antes se ejecutaba
  como maximo un frame por vuelta y cada espera ralentizaba el juego de forma
  permanente. El reloj se reinicia en pausa/reanudacion y al reiniciar la linea
  de tiempo.
- **Retardo automatico:** el host solo lo ajusta durante
  `host_handshake_phase`, con margen de +1 frame sobre `ceil(rtt / 17 ms)` para
  absorber jitter de red/sondeo sin faltar entradas cada frame. Ya no se mide
  RTT ni se reajusta durante `SYNCING`, pausa o savestates compartidos, por lo
  que el HUD no muestra valores inflados (p. ej. 283 ms tras cargar estado).
- **Menos trabajo por frame en juego:** se omite la subida/presentacion de la
  textura si el core no genero un frame nuevo (`RplCore::frameSerial()`), el
  hash de estado SNES procesa 4 bytes por iteracion y los logs `rtt_ms` de
  juego se espacian a 30 s (incluyen `waits`/`catchups`) en lugar de escribir
  a SD cada segundo.
- **Pruebas host:** `netplay_session_test` anade el escenario
  `READY bloqueado hasta elegir SRAM` y una inyeccion de atasco de 100 ms en
  `delay only estado grande` que exige `delay_catchups > 0`; suite completa en
  verde. Las siete apps se compilan y stagean. Pendiente de validar en
  Cemu/Wii U con ambos lados v6: ausencia de congelamiento largo al unirse,
  suavidad/velocidad SNES online, HUD de ping y regresion NES/savestates.


## Quinta ronda (2026-12-23): cuelgue de checkpoint SRAM en Cemu

- La instrumentacion `sub=` del watchdog localizo el cuelgue del host Cemu en
  `stage=core sub=checkpoint_copy_sram(103)`: justo al reanudar tras el menu
  rapido, al vencer el checkpoint de 30 s se llamaba a `core.copySram(std::vector)`
  y su asignacion dinamica de 8 KiB quedaba bloqueada consumiendo CPU.
- Se anade `RplCore::copySramTo()`: copia la SRAM a un bufer estatico de 128 KiB
  mediante `memcpy`, sin `std::vector` ni heap. El checkpoint de juego y el flush
  de `stopNetplay` usan ese camino.
- `AsyncSramWriter` reserva `pending_` y `writeBuffer_` (128 KiB) una sola vez en
  `start()`, y `submit()`/`worker()` reutilizan la capacidad sin asignar en cada
  checkpoint. Se anaden sub-etapas de respaldo `sram_get_size`/`sram_get_data`/
  `sram_copy` en el watchdog.
- Verificado por el usuario el 2026-12-23 en Cemu host (solo actualizo Cemu, guest
  Wii U con v6) vs NES: sesion SNES larga (~22 000 frames de UI, >6 min) con
  pausa/reanudacion, checkpoints, sync y cambios de perfil/cheats, sin
  `UI stalled` ni congelamiento. Cerro Cemu directamente sin salida limpia del
  juego. Se observo que con retardo automatico 2 se acumulaban
  `waits`/`catchups` (~1000 en la sesion) con RTT 16-34 ms; se sube
  `NETPLAY_AUTO_DELAY_MIN` a 3 frames para dar margen frente al jitter.
- Ajuste posterior 2026-12-23: el retardo automatico usa el menor RTT observado
  durante la validacion (`handshake_min_rtt_ms`) en lugar del ultimo, para que
  un pico de carga/dialogo del guest no fije delay=10 al sincronizar.

- Cierre 2026-12-23: el usuario confirma correctas las actividades NET-1, NET-2,
  NET-3, NET-4 y NET-5 (Cemu host + Wii U guest v6, WUHB/Aroma).
- Prueba final de fluidez SNES 2026-12-23 (build 10:50:07): logs de Cemu con
  `auto_delay delay=4 rtt_ms=49 min_rtt_ms=49`, `handshake_complete role=host
  delay=4`, `rtt_ms=16/33 waits=1 catchups=305/632` (sin esperas de entrada;
  los catchups son el ajuste de fase del bucle de Cemu), `UI stalled` = 0 y
  frames `UI alive` a ~60 fps durante toda la sesi?n. El usuario confirma que
  se siente m?s fluido. Se procede a commit, push y release dev.

## Sexta ronda (2026-12-23): Fase 5 — UPnP IGD / NAT-PMP y diagnóstico de red

Objetivo: abrir automáticamente el puerto TCP del host en el router cuando el
router lo permita, sin bloquear la UI y sin relay/TURN. Sigue siendo necesario
que el invitado externo use la IP pública y el puerto externo mostrados en
«Invitar»; si el router no coopera, hay que abrir el puerto TCP manualmente.

- **Módulo `native/src/netplay_nat.{hpp,cpp}`:** servicio en hilo propio con
  `Service::start/stop/status` y estados `Idle/Searching/Mapping/Mapped/Failed/Disabled`.
  El host lo arranca tras `netplay_init()` y lo detiene antes de
  `netplay_cleanup()` (en `__WUT__`/Cemu `socket_lib_finish` desactiva los
  sockets globales; el módulo no llama `socket_lib_init/finish`).
- **UPnP IGD:** descubrimiento por SSDP multicast (`239.255.255.250:1900`),
  lectura de la descripción del dispositivo, selección de
  `WANIPConnection`/`WANPPPConnection` y llamadas SOAP
  `AddPortMapping`/`DeletePortMapping`/`GetExternalIPAddress`. Reintenta con
  lease permanente si el router devuelve el error 725 y limpia un mapeo previo
  conflictivo (718). Renueva el mapeo antes de caducar y lo elimina al cerrar
  la sala.
- **NAT-PMP:** si UPnP falla, prueba el gateway derivado de la IP local
  (`x.x.x.1`/`.254`) en UDP 5351 con peticiones de IP externa y mapeo TCP;
  también renueva y borra con lifetime 0. En consola no hay API fiable de
  gateway, por lo que se usa esa heurística; en pruebas host se puede fijar
  `gateway_ip`/`natpmp_port`.
- **`netplay.conf`:** nueva clave `upnp=0/1` (también acepta `nat=` o
  `nat_traversal=`), por defecto `1`. La UI la muestra en «Avanzadas» de
  Crear sala como «UPnP/NAT-PMP: Sí/No».
- **Diagnóstico de red:** nueva entrada en Partida online con IP local, puerto
  TCP, ajuste, estado, router/gateway, IP pública, puerto externo, mensaje y
  ping/retardo de la sesión. Si no hay partida, abre un sondeo temporal del
  puerto configurado y lo cierra al salir (elimina el mapeo). En «Invitar» se
  muestran IP pública/puerto externo cuando el mapeo está activo y un aviso
  claro para abrir TCP manualmente si falla. El primer mapeo exitoso en
  partida muestra un banner temporal.
- **Logs:** cada cambio de estado del servicio se registra como
  `netplay_nat state=... method=... internal=... external=... router=...
  lease=... elapsed_ms=... msg=...`, además de `netplay_nat_start`,
  `netplay_nat_stopped` y `netplay_nat_diag_start/stop`.
- **Pruebas host (`netplay_nat_test.cpp`):** parsers SSDP/UPnP/HTTP/SOAP y
  NAT-PMP, servidores simulados UPnP (GET descripción, AddPortMapping,
  GetExternalIPAddress, DeletePortMapping al detener) y NAT-PMP en loopback,
  fallback NAT-PMP tras fallo UPnP, escenario de fallo total y modo
  desactivado. Compila con MSVC (`ws2_32.lib`) y se ejecuta desde
  `run-host-tests.cmd`.
- **Límites:** no es relay ni reduce latencia; CGNAT o NAT doble pueden impedir
  la apertura automática (en ese caso el diagnóstico lo refleja y se indica
  abrir TCP o usar VPN). Algunos routers exigen UPnP activado en su panel o no
  implementan IGD correctamente. Pendiente de validación en Cemu/Wii U (NET-7):
  mapeo con router real/compatible, fallback NAT-PMP, borrado al cerrar sala,
  diagnóstico con y sin partida y regresión sin la clave `upnp=`.
- **Corrección Cemu (referencia de `socket_lib`):** el primer log de Cemu del
  2026-12-23 mostró `netplay_nat state=No disponible ... elapsed_ms=0/1`
  inmediatamente tras `netplay_nat_start/diag_start`. Causa: `netplay_local_ip()`
  llamaba a `socket_lib_init()`/`socket_lib_finish()` en `__WUT__`; en Cemu
  `socket_lib_finish()` desactiva los sockets globales y el siguiente
  `socket(SOCK_DGRAM)` del servicio NAT fallaba al instante, aunque el
  listener TCP ya abierto siguiera funcionando. Se añade
  `netplay_socket_lib.hpp` con referencia compartida (`acquire()`/`release()`):
  `netplay_init/cleanup`, `netplay_local_ip` y el servicio NAT la usan, y
  `socket_lib_finish()` solo se llama cuando la última referencia se libera.
  El log también confirmó NET-8 (`netplay_ui_armed_cancel` host y guest) y la
  sesión SNES host/guest con `handshake_complete role=host delay=3`, sync de
  823407 bytes/805 trozos y sin `UI stalled`. Pendiente volver a probar el
  diagnóstico y el mapeo en Cemu con el build corregido.
- **Diagnóstico Cemu posterior:** con el fix, `netplay_nat` agotó los tiempos
  reales (`elapsed_ms=1505` tras SSDP y `4515` tras NAT-PMP en `192.168.1.1` y
  `.254`; gateway real de la red `192.168.1.254`), sin respuesta del router.
  Se amplía el diagnóstico: SSDP envía también `upnp:rootdevice` y M-SEARCH
  unicast a los gateways candidatos, y el mensaje de fallo incluye detalle de
  `bind`, `sendto` (ok/fallo y errno) y `recvfrom` para distinguir router mudo
  de fallo de sockets. NAT-PMP hace `bind` explícito en puerto efímero y
  registra el mismo detalle. Pendiente de repetir con el build 13:20.
- **Cancelar partida online armada (NET-8):** en la biblioteca, con sala de
  host o guest armada (`netplayArmed`) y sin menús/ajustes abiertos, mantener X
  durante 3 s cancela la partida online y deja la app en modo local. El banner
  de sala indica «Manten X 3 s para cancelar» y muestra una barra de progreso
  mientras se mantiene; al completarse aparece un toast de 3 s con el texto
  «la partida en linea fue cancelada» y se registra `netplay_ui_armed_cancel`.
  Un toque corto de X se conserva: al soltar antes de 3 s se abre el menú de
  opciones de la ROM como antes. Aplica a GamePad y Pro/Classic y no afecta al
  juego en curso.

## Cierre NET-7/NET-8 y release v0.11.0 (2026-12-23)

- Las consultas SSDP adicionales (`upnp:rootdevice` + M-SEARCH unicast a los
  gateways) localizaron el router **Huawei IGD** en `192.168.1.254`. Log Cemu:
  `netplay_nat state=Puerto abierto method=UPnP internal=192.168.1.130:54321
  external=187.223.84.102:54321 router=Huawei IGD lease=3600` (diagnóstico en
  186 ms y sala host en 1399 ms). Al cerrar sala/salir: `netplay_nat_stopped`,
  flush SRAM `ok=1`, `local_close`, `netplay_cleanup` y vuelta a `Inactivo`;
  sin `UI stalled`.
- NET-8 confirmado por logs de Cemu: `netplay_ui_armed_cancel role=host` y
  `role=guest method=hold_x_3s`; el usuario solicitó el toast de 3 s «la
  partida en linea fue cancelada».
- El usuario indicó 2026-12-23 marcar **NET-7 y NET-8 como OK** y liberar el
  primer release online de NES/SNES. NAT-PMP fallback e invitado externo por
  IP pública se probarán en entorno productivo (el router respondió UPnP, no
  NAT-PMP). `v0.11.0` estable empaquetado; `docs/hardware-release-v0.11.0.md`.
- Próxima réplica: NET-9 GBA, NET-10 MSX, NET-11 FBNeo (prioridad del usuario),
  NET-12 Atari y NET-13 N64 (prioridad del usuario).

## Netplay FBNeo multi-peer y release v0.12.0 (2026-12-24)

Implementación aislada del netplay v6 de NES/SNES en
`native/src/netplay_room.{hpp,cpp}` (propiedad slot→peer de 6 slots, mensajes
Hello/Welcome/Reject/Input/Frame/State/Ready/PeerPorts/SlotRemap/Hash),
`native/src/netplay_multi_transport.{hpp,cpp}` (TCP host + hasta 5 guests con
framing y colas) y `native/src/netplay_multi_session.{hpp,cpp}` (sesión
host-autoritativa con reparto dinámico de slots, espectador único, remap en
caliente y sincronización de estado raw para mismo endianness). Se integra en
`RplCore`/`gx2_core_test_main.cpp` solo para FBNeo.

### Comportamiento validado por el usuario en Cemu multi-instancia

- **Hasta 6 jugadores** según slots del driver; varios slots por peer
  (3+3, 2+2+2) y hasta 4 puertos locales por peer. FBNeo expone 4 puertos
  locales estáticos en `Ajustes → Controles` aunque la ROM sea de 2P; el core
  ignora los puertos sobrantes. El reparto 2+2+2 inicial se debía a que
  `controlPortCount()` limitaba FBNeo a `players` de la ROM activa.
- **Reparto dinámico** por puertos locales ocupados y orden de llegada; el
  host reasigna con `SlotRemap` sin reiniciar; al expulsar a un peer principal
  se liberan sus slots y se asignan a quien los necesite (p. ej. espectador)
  **sin desplazar** los slots de los demás.
- **Espectador único** (`slotmask=0`); un segundo guest sin slots recibe
  `Sala llena` y vuelve a biblioteca.
- **Hot-join** con sincronización de estado sin reiniciar la ROM del host
  (`fbneo_multi_sync_begin`/`fbneo_multi_sync_done`).
- **Expulsión** desde `menú rápido → Expulsar invitado` (solo usuarios
  principales; nombres `usuario`, `invitado de usuario`, `invitado 2 de
  usuario`...), con `SlotRemap` aplicado en los guests restantes y retorno del
  expulsado a biblioteca (`fbneo_multi_rejected`, `fbneo_multi_return_library`).
- **Menú rápido online** con Invitar/Expulsar/Cerrar sala/Abandonar sala;
  Guardar/Cargar/Reiniciar ocultos en multi-peer. El menú del guest no pausa
  la partida (envía entradas neutrales); el del host sí pausa.
- **Validación de handshake**: `Hello.protocol != 1` → `Handshake
  incompatible`; fingerprint (versión/app/core/sistema/plataforma/driver/hash
  de ROM) distinta → `ROM no identica`; contraseña incorrecta → `Contrasena
  incorrecta`. El guest muestra el aviso, registra `fbneo_multi_rejected`,
  detiene la sesión y vuelve a la biblioteca (no inicia la ROM en local).
- **Controles**: se retiró el perfil `online-controls.conf` exclusivo; el
  online usa los controles locales (`ports.conf`, `control-map.conf`,
  `rom-maps`) sin modificarlos.
- **Cierre limpio**: al cerrar/abandonar/salir/ser expulsado o rechazado se
  limpian `netplayArmed`/`netplayConfig`/banner; el siguiente juego abre en
  local salvo nueva sala manual.
- **Detección de desync**: hash de estado del core cada 60 frames enviado por
  los guests; el host compara y avisa/registra `fbneo_multi_desync peer=...
  frame=... local=... remote=...`.
  - Primer log con desync: apareció en frame 5520 justo tras abrir/confirmar
    `orden de mandos` (`n64_controller_order_started/confirmed_partial` y
    remaps), aunque los hashes coincidían desde el frame 3600 hasta 5460.
    Causa: `RplCore::runFrame()` usaba `FrameClock::due()` y podía ejecutar
    0..3 pasos emulados por llamada según el reloj real, distinto en host y
    guest (más aún al pausar/abrir menú, que resetea el reloj y encola
    silencio de audio).
  - Fix `19e7867`: en multi-peer (`netplay_active_ && netplay_slot_mode_`)
    `runFrame()` ejecuta exactamente 1 paso; al activar/desactivar netplay se
    resetea `frame_clock_` para no afectar la cadencia local.
  - Segundo log Cemu del usuario con el fix: host+guest, sync en frame 905,
    `n64_controller_order_started`, remaps aplicados y
    `n64_controller_order_confirmed_partial`, partida posterior con
    `audio_drops=0` y **sin ninguna línea `fbneo_multi_desync`**.

### Limitaciones

- **Sin prueba física Wii U↔Wii U**: el usuario no dispone de segunda consola.
  El savestate de sincronización de FBNeo es raw de mismo endianness
  (Cemu↔Cemu o Wii U↔Wii U); Cemu↔Wii U no se declara compatible para FBNeo.
  NES/SNES mantienen su validación previa Cemu host + Wii U guest (v6).
- Multi-peer no implementa rollback: retardo fijo de 3 frames y sync de estado
  en la unión; la apertura automática UPnP/NAT-PMP es propia del flujo
  NES/SNES (`netplay_init`), no del multi-peer FBNeo.
- Release `v0.12.0` empaquetado con `python tools/package_release.py --version
  v0.12.0 --stable`; siete pares WUHB/RPX y fuentes incluidas.


## RetroNet y release v0.13.0 (2026-12-30)

Sistema online con descubrimiento de salas (`https://retronet.xolodev.dev`,
relay `wss://retronet.xolodev.dev/v1/relay`):

- **NET-14**: cliente RetroNet C++/WUT (`native/src/retronet/`): protocolo RN,
  STUN sobre el mismo socket UDP, cliente HTTP/JSON del lobby, capa fiable
  ordenada sobre DATA, sesiones Host/Guest con hole punching y relay
  WebSocket de respaldo (libcurl+mbedTLS, CA del actualizador).
- **NET-15** (NES/SNES): `netplay_retronet::Bridge` en `netplay.cpp`; UI
  comun de salas (Crear sala abierta/personalizada, Partida rapida por
  sistema + hash de ROM con auto-lanzamiento, Partida personalizada con codigo
  y contraseña opcional, Diagnostico, Invitar, Avanzadas RetroNet/TCP).
  Validado por el usuario en Cemu (dos WUHB): Partida rapida/personalizada,
  expulsion, cierre normal que elimina la sala, host caido abruptamente sin
  congelar, savestates y limpieza de sala huerfana por TTL 45 s. SNES con
  tirones por carga de dos Cemus (`run_avg` 11-16 ms vs ~2,3 ms NES).
- **NET-16** (FBNeo): `netplay_retronet::MultiBridge` (hasta 5 invitados,
  ids logicos 1..5 <-> peerId RetroNet) sobre `HostSession` multi-peer;
  `MultiTransport`/`Session` con backend RetroNet; `system` de sala segun
  plataforma (`neogeo`/`pocket`/`cps`) + hash de contenido para creacion,
  Partida rapida y preflight; estado externo publicado a Invitar/Diagnostico.
  Validado por el usuario en Cemu (varias pruebas con dos WUHB):
  - host + invitado con Partida rapida, sin congelaciones ni desconexiones;
  - partida con **4 jugadores**;
  - **autoasignacion de puertos/slots**;
  - **sin tirones** tras pasar poll/heartbeat del lobby a hilos propios
    (`SessionOptions::asyncLobby`) y el cruce hilo de juego/red de
    `MultiBridge`/`Bridge` a `retronet::SpinLock` (en Cemu/WUT el
    `std::mutex` compartido perdia el despertar con alta contencion; el
    watchdog `multi_loop_stalled role=host stage=2 iter=3386` lo localizo);
  - invitado caido: el host limpia peer/slots y sigue (`popDisconnected`);
    nuevo invitado sin recibir Reject viejo; el guest detecta `host_timeout`
    y vuelve a biblioteca con aviso.
- Diagnostico: WS no bloqueante tras handshake y reconexion 4/6 s; sync de
  FBNeo con deadline real de 10 s (tambien si falla `sendStateStart`), 8 KB
  por frame y `StateEnd` unico; watchdog `multi_loop_stalled` con `stage` y
  `main_stage`/`main_age_ms`; logs por rol (`retronet_host.log`/`_guest.log`,
  `retrou_rpx_host.log`/`_guest.log`, `retrou_ui_host.log`/`_guest.log`) para
  no mezclar las dos instancias que comparten SD en Cemu.
- Commits: `7626f96` (NET-14/NET-15) y `c3d0382` (NET-16).
- **Pendiente**: prueba en Wii U fisica (TLS/WSS con CA del actualizador,
  relay del Durable Object, red real/CGNAT y falsos cortes con timeout de
  10 s). No se declara validacion fisica.
- Release `v0.13.0` empaquetado con `python tools/package_release.py --version
  v0.13.0 --stable`; siete pares WUHB/RPX y fuentes incluidas.
