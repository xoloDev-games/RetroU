# Contexto activo

## Tarea actual - Netplay SNES v6 (2026-12-22)
- Usuario autorizo corregir la lentitud de emulacion SNES online y el
  congelamiento ?Sincronizando...? al unirse un guest (NET-6).
- Diagnostico de logs (Cemu host + Wii U guest):
  - El guest enviaba READY antes de elegir el modo SRAM; el host entraba en
    SYNCING y esperaba el ACK durante todo el dialogo del guest.
  - En SNES el core va sobrado en ambos equipos, pero `delay_only` ejecutaba
    como maximo un frame por vuelta y, si faltaba la entrada remota, devolvia
    sin emular mientras el bucle presentaba: el frame perdido no se recuperaba
    (camara lenta + tirones). Ademas se re-subia el mismo frame, se hacia hash
    sincrono de ~200 KiB cada 60 frames y se escribia `rtt_ms` a SD cada
    segundo.
  - El HUD mostraba 283 ms falsos: el RTT se media durante pausa/estado
    compartido; el RTT real de juego era 16-33 ms.
- Implementado (protocolo v6, Cemu y SD deben usar el mismo build):
  - `netplay_session_block_ready()`: el guest no envia READY hasta cerrar el
    dialogo SRAM (que se abre al iniciar la sesion); el host sigue jugando en
    solo con `host_handshake_phase` sin mostrar ?Sincronizando...?.
  - `run_delay_only_scheduler()`: reloj real ~59,94 Hz (`16683 us`), recupera
    hasta 3 frames atrasados por vuelta (deuda maxima 8) presentando solo el
    ultimo; los frames ya no se pierden por esperar entrada remota.
  - Autoretiro con margen +1 frame (`ceil(rtt/17)+1`) y solo durante
    `host_handshake_phase`; ping/auto-delay ignorados en pausa/sync/estado
    compartido.
  - `RplCore::frameSerial()` evita re-subir textura si no hay frame nuevo;
    hash FNV de estado desenrollado 4 bytes; log `rtt_ms` de juego cada 30 s
    con `waits`/`catchups`.
  - Pruebas host: nuevo escenario `READY bloqueado hasta elegir SRAM` y atasco
    inyectado de 100 ms en `delay only estado grande` con
    `delay_catchups > 0`; suite netplay en verde.
  - Siete apps compiladas y stageadas en `dist/wiiu/apps/` (WUHB/RPX).
- Pendiente: validar en Cemu/Wii U (ambos lados v6) ausencia de congelamiento
  largo al unirse, fluidez/velocidad SNES online, HUD ping y regresion NES +
  savestates compartidos. En el host Cemu se observo un bloqueo posterior a
  ?Cargar estado? + `local_resume` (`UI stalled frame=11051 stage=core`); con
  v6 el log `delay_only_clock_started` permite acotar si reaparece.
- Documentacion actualizada: `docs/netplay-validation.md` (cuarta ronda),
  `memory-bank/*`, `PENDIENTES.md` (NET-6). `.context/deps.json` regenerado.

## Decisiones tecnicas recientes
- Protocolo netplay v6 (v5 + bloqueo READY hasta SRAM; mensajes iguales).
- `delay_only` solo para estados > 128 KiB (SNES); NES conserva rollback.
- En WUT/Cemu no usar `getsockopt(SO_ERROR)`; confirmar conexion con
  `send(fd,"",0)==0` antes de `TCP_NODELAY`.
- `netplay_session_reset_host()` conserva listener; el host no llama
  `stopNetplay()` al rechazar/expulsar/perder guest.
- `delay_only` reinicia su reloj en pausa/resume y al reiniciar timeline.
