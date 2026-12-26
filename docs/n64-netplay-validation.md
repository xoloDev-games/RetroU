# Netplay RetroU64 (N64) — versión de prueba

Fecha: 2026-12-26. Build de prueba para el canal de errores del Discord
(`v0.13.0-dev.1`). **No validado en hardware ni en Cemu**; se entrega
asumiendo que el flujo funciona para que la comunidad lo pruebe en dos
Wii U/Aroma con el mismo build y la misma ROM.

## Qué incluye

- Online multi-peer propio de N64, separado del netplay v6 de NES/SNES y del
  multi-peer de FBNeo. Usa `netplay_multi_transport`/`netplay_multi_session`
  con hasta **4 slots** (los que indique el driver/ROM) y hasta **4 jugadores**
  según los puertos locales asignados en `Ajustes → Controles`.
- **Salas** desde la biblioteca: `X` sobre una ROM → **Partida online** →
  Crear sala / Unirse a sala / Diagnóstico de red / Salir. El host arranca la
  ROM en solo y acepta invitados en caliente; el guest entra y sincroniza el
  estado sin reiniciar la ROM del host.
- **Reparto dinámico de slots** por puertos locales ocupados: cada peer envía
  cuántos mandos tiene asignados; el host reasigna con `SlotRemap` en caliente.
  Un peer sin slots queda como **espectador** (máximo uno; un segundo recibe
  «Sala llena»).
- **Sincronización de estado** en memoria (~8,7 MiB: RDRAM, registros, TLB,
  eventos) al unirse un guest, con restauración por el mismo flujo de carga de
  estado (parada de CPU, `gfx_reset`, reset de caché dynarec). Válido para
  mismo endianness: **Wii U↔Wii U** o Cemu↔Cemu; no se declara compatible
  Cemu↔Wii U.
- **Entrada con retardo fijo de 3 VIs** (host autoritativo): el host difunde
  las entradas combinadas de los 4 puertos por frame; los guests aplican las
  mismas entradas y envían las suyas con el mismo retardo.
- **Handshake**: protocolo, huella (versión de app, motor, sistema, plataforma,
  ROM/opciones) y contraseña SHA-256 si la sala la tiene. Un rechazo (`ROM no
  identica`, `Contrasena incorrecta`, `Handshake incompatible`, `Sala llena`,
  `Expulsado por el host`, `Sala cerrada`) devuelve al guest a la biblioteca
  con aviso.
- **Menú rápido online** (`HOME` durante la partida):
  - Host: Continuar, **Invitar**, **Expulsar invitado**, Ajustes, Trucos,
    **Cerrar sala**, Salir del juego, Cerrar aplicación.
  - Guest: Continuar, **Invitar/Estado de sala**, Ajustes, Trucos,
    **Abandonar sala**, Salir del juego, Cerrar aplicación.
  - Guardar/Cargar estado y Reiniciar quedan ocultos en online.
  - Invitar muestra IP local, IP pública/puerto externo si UPnP/NAT-PMP mapeó
    el puerto, puerto, contraseña y jugadores conectados.
  - Expulsar lista solo invitados principales; al expulsar se liberan sus
    slots, se reasigna el slot libre si hay espectador esperando y se envía
    `SlotRemap` a los guests restantes.
- **Pausa coordinada**: abrir el menú rápido en host o guest pausa la sala
  (mensaje `Pause`); al cerrar el menú se reanuda. El estado de menú del guest
  no avanza frames mientras la sala está pausada.
- **Detección de desync**: hash de estado (RDRAM + registros + cola de
  eventos) cada 120 VIs enviado por los guests; el host registra
  `n64_netplay_desync` si difiere.
- **Guardados online aislados**: el host/guest usan
  `retrou/saves/n64/online/<hash>/` para EEPROM/SRAM/Flash/Controller Pak
  durante la partida online, sin tocar las partidas locales.
- **UPnP/NAT-PMP**: para host se usa el servicio existente de Fase 5 con la
  IP local y el puerto de la sala; si el router no coopera, abre el puerto TCP
  manualmente en el router. La pantalla Invitar se actualiza con la IP
  pública/puerto externo cuando el mapeo está activo.

## Cómo probar (Wii U/Aroma)

1. Copiar el mismo `RetroN64U.wuhb` en dos Wii U (o dos SD) y la misma ROM en
   `sd:/retrou/roms/n64/`.
2. En ambas consolas: `Ajustes → Controles` → asigna los mandos que vaya a
   usar cada consola en `Mando 1..4` (los puertos son 4; el reparto online
   cuenta los asignados).
3. Host: biblioteca → `X` sobre la ROM → **Partida online** → **Crear sala** →
   elige puerto/contraseña/usuario → abre la ROM.
4. Guest: biblioteca → `X` sobre la ROM → **Partida online** → **Unirse a
   sala** → IP del host, puerto y contraseña → abre la ROM.
5. Comprobar en el log de cada consola:
   `sd:/retrou/logs/n64/retrou_rpx.log` líneas `n64_netplay_*`
   (config, welcome, sync_begin/sync_done, start, remap, pause, kick,
   desync, return_library) y `netplay_nat*` si el host mapea el puerto.
6. Pruebas mínimas: host+guest 1 mando cada uno; host 3 mandos + guest 1;
   guest espectador; unirse en caliente; expulsar al guest y reconectar;
   cerrar sala/abandonar; salir del juego y comprobar que la siguiente ROM
   abre en local; contraseña incorrecta y ROM distinta deben volver a
   biblioteca.

## Limitaciones conocidas / pendiente de validación

- **No probado en Wii U física ni Cemu**. Cemu no es entorno de prueba válido
  para N64: el motor Not64 usa dynarec PowerPC y Cemu no puede recompilar la
  zona de código dinámico (el arranque llega a `stage=10 ejecutando` con los
  shaders de la SD de Wii U copiados, pero la ejecución queda en negro).
- En Wii U física el rendimiento de N64 es el del motor RetroU64; el retardo
  de red añade 3 VIs. No hay rollback.
- Sincronización de estado raw solo entre build y endianness iguales (Wii U↔
  Wii U o Cemu↔Cemu); no mezclar Cemu y Wii U.
- Los guardados N64 online están aislados por hash de contenido; no hay
  commit automático al guardado local al terminar la sesión.
- Si el router no soporta UPnP/NAT-PMP o hay CGNAT/NAT doble, hay que abrir
  el puerto TCP del host manualmente; no hay relay/TURN.
- Los cambios de controles/orden durante una partida online no se aplican en
  caliente (se configura antes de crear/unirse a la sala).
