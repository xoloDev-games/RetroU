# Contexto activo

## Tarea actual - Netplay SNES v6 / fix cuelgue Cemu (2026-12-23)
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
