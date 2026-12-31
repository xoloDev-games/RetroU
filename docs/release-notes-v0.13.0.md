# RetroU v0.13.0 — RetroNet: juego online con descubrimiento de salas

Release estable del 2026-12-30. Añade **RetroNet**, un sistema propio de juego
online con **descubrimiento de salas** (lobby HTTPS, STUN/UDP, *hole punching*
directo y relay WebSocket de respaldo) en **NES, SNES y FBNeo**, manteniendo el
TCP/UPnP clásico como alternativa en Avanzadas. Todo lo nuevo de RetroNet está
validado por el usuario en **Cemu con dos instancias WUHB**; la prueba en
**Wii U física** queda pendiente (igual que NET-14/NET-15/NET-16).

## RetroNet: descubrimiento de salas y juego online

- **Lobby público** `https://retronet.xolodev.dev` con relay de respaldo
  `wss://retronet.xolodev.dev/v1/relay` (Cloudflare Workers + D1 + Durable
  Object). Sin servicios de RetroArch.
- **Crear sala**:
  - *Abierta*: visible en Partida rápida, sin contraseña.
  - *Personalizada*: oculta del listado, acceso por código y contraseña
    opcional.
- **Partida rápida**: lista solo salas abiertas del mismo sistema y del mismo
  hash de contenido de la ROM; al elegir una, arma el invitado y lanza la ROM
  automáticamente.
- **Partida personalizada**: unirse con código de sala y contraseña opcional;
  preflight contra el lobby (sistema, hash de ROM, sala llena, contraseña) con
  aviso legible si no coincide.
- **Diagnóstico** e **Invitar**: código de sala, ruta (`direct`/`relay`),
  estado, error y expulsión de invitados desde el menú rápido del anfitrión.
- **Avanzadas**: interruptor RetroNet/TCP clásico (`retronet=0/1` en
  `netplay.conf`, lobby y código de sala); el TCP/UPnP de NES/SNES se conserva
  como alternativa.
- **Robustez**:
  - Descubrimiento y relay en hilos propios: las peticiones HTTP del lobby y
    los heartbeats ya no bloquean el bucle de red durante la partida.
  - WebSocket no bloqueante tras el handshake y reconexión acotada; cambio
    automático de ruta directa a relay si deja de recibir paquetes (4 s).
  - Watchdog de diagnóstico (`multi_loop_stalled`) y logs separados por rol
    (`retronet_host.log`/`retronet_guest.log`,
    `retrou_rpx_host.log`/`retrou_rpx_guest.log`,
    `retrou_ui_host.log`/`retrou_ui_guest.log`) para no mezclar las dos
    instancias que comparten SD en Cemu.

## NES y SNES

- RetroNet en el flujo de Partida online (Crear sala, Partida rápida, Partida
  personalizada, Diagnóstico, Invitar), con salas de 2 jugadores, unión en
  caliente, sincronización/savestates, SRAM online, retardo automático y
  perfiles/trucos como hasta ahora.
- Validado en Cemu: Partida rápida y personalizada, expulsión, cierre normal
  que elimina la sala, host que cae abruptamente sin congelar la app,
  savestates y limpieza de salas huérfanas por TTL de 45 s.
- Los tirones observados con dos Cemus en SNES se explican por la carga de dos
  instancias en el mismo PC (`run_avg` 11–16 ms frente a ~2,3 ms de NES).

## FBNeo

- **RetroNet multi-peer** (hasta 5 invitados / 6 slots según driver) con
  filtro por plataforma `neogeo` / `pocket` / `cps` y hash de ROM en creación,
  Partida rápida y preflight.
- **Autoasignación de puertos/slots** según los mandos locales, unión en
  caliente con sincronización de estado, expulsión con remap sin desplazar
  slots, detección de desync y paso fijo de 1 frame por frame de red.
- Cierre de invitado detectado en el acto (el host limpia peer/slots y sigue
  sin congelarse), sin reutilizar mensajes viejos al reconectar.
- Validado por el usuario en Cemu: Partida rápida host + invitado, partida con
  **4 jugadores**, autoasignación de puertos y **sin tirones**.
- El online TCP multi-peer anterior sigue disponible con `retronet=0`.

## Qué se conserva de versiones anteriores

- Actualizador desde Ajustes → SISTEMA (ZIP o archivo por archivo, omitiendo
  la app en uso), volumen hasta 180 %, búsqueda sin tildes, orden e
  ilustraciones de mandos, trucos Libretro, filtros de vídeo/CRT, GBA con
  GB/GBC, N64 con RetroU64, Atari multicore 2600/5200/7800 y MSX con C-BIOS
  libre integrada.
- Siete pares WUHB (Aroma) y RPX (Homebrew Launcher/Tiramisu). Los RPX se
  incluyen sin prueba física (REL-4 descartado).

## Limitaciones conocidas

- RetroNet (salas con descubrimiento, relay y multijugador) está validado solo
  en Cemu con dos instancias WUHB; falta la prueba en Wii U física y en redes
  reales/CGNAT. TLS/WSS usan la CA del actualizador.
- FBNeo usa sincronización de savestate raw del mismo *endianness*; no se
  declara compatible Cemu ↔ Wii U para FBNeo.
- El relay WebSocket añade latencia frente al camino directo; se usa como
  respaldo. El plan Free de Cloudflare limita peticiones diarias.
- En NES/SNES el TCP/UPnP clásico sigue siendo la alternativa sin lobby.
- GBA mantiene un fotograma ocasional de 25–27 ms dentro de mGBA.

## Instalación y actualización

- Desde una versión previa con actualizador (v0.10.0 o superior): Ajustes →
  SISTEMA → Buscar actualización (ZIP completo o apps individuales).
- Manual: descomprime `RetroU-v0.13.0.zip` en la raíz de la SD combinando
  `wiiu/` y `retrou/` y conservando tus ROMs, partidas, BIOS y configuración.
- `RetroU-v0.13.0-sources.zip` contiene las fuentes correspondientes (RetroU y
  motores), dependencias, avisos y C-BIOS 0.23 libre.
- `SHA256SUMS.txt` y `build-manifest.json` permiten verificar el paquete.

[Validación](netplay-validation.md) · [Registro](hardware-release-v0.13.0.md)
