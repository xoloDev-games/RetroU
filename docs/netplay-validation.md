# Netplay NES — Fase 1.11 / NET-2

Rama de desarrollo: `feat/netplay`. Fecha local: 2026-12-20.
Estado: implementado, compilado y con **primera prueba en hardware confirmada
por el usuario**: partida de Super Mario Bros. 3 en Wii U WUHB/Aroma contra
Cemu. `NET-2` queda ✅ en `PENDIENTES.md`; las comprobaciones adicionales no
cubiertas por ese log se indican al final.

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

## Resultado de la primera prueba en hardware (2026-12-20)

El usuario confirma una primera partida exitosa de **Super Mario Bros. 3** con
Wii U WUHB/Aroma como guest contra Cemu como host. Log revisado:
`C:\Users\Lenovo\AppData\Roaming\Cemu\sdcard\retrou\logs\nes\retrou_rpx.log`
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

Nota: el log no muestra `local_resume` porque se salió desde el menú rápido;
la reanudación coordinada entre ambos pares no queda evidenciada por esta
captura.

## Comprobaciones adicionales no cubiertas por esta primera prueba

1. **Pausa y reanudación coordinadas.** Abrir y cerrar el menú rápido en un
   lado y comprobar que el otro queda pausado y se reanuda; revisar
   `remote_pause`/`remote_resume` en ambos logs.
2. **Desconexión abrupta.** Cerrar la app o cortar la red en un lado y
   comprobar que el otro registra `remote_close`/`connection_lost`, sale de la
   sesión sin bloquearse y puede volver a la biblioteca. El cierre ordenado por
   menú ya se vio limpio en el host.
3. **Regresión local NES.** Con `enabled=0` (o sin `netplay.conf`), confirmar
   que la NES arranca, recibe entrada normal, guarda/carga estados, abre el
   menú rápido y vuelve a la biblioteca como antes.
4. **Log del guest Wii U.** Si se conserva, adjuntarlo para confirmar también
   en el otro extremo la ausencia de `desync`/`stall` y el cierre.

## Límites conocidos de esta fase

- Sin transferencia de estado inicial ni verificación de huella de ROM/perfil
  (Fase 2 del plan); ambos pares deben partir de la misma ROM y datos iniciales.
- Sin resincronización automática tras desync; se registra y continúa.
- La captura física local usa la configuración de P1 del mando; no hay UI de
  netplay ni indicador en pantalla en esta ronda.
- Si se supera la ventana de rollback se detiene el avance del core (`stall`)
  hasta recibir entrada remota; no se bloquea la interfaz.
