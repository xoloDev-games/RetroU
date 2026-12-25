# RetroU v0.12.0 — juego online NES/SNES/FBNeo

Release estable con **juego online para NES, SNES y FBNeo** (WUHB/Aroma y
Cemu). Incluye todo lo publicado en v0.11.0 y añade el online multi-peer de
FBNeo:

## Netplay FBNeo (multi-peer)

- Salas de **hasta 6 jugadores** según los slots del driver (2P, 3P, 4P o 6P);
  el host puede tener varios slots (p. ej. 3) y cada guest recibe los suyos
  (p. ej. 3+3, 2+2+2), con hasta 4 controles locales por peer.
- **Reparto dinámico** de slots según los puertos locales ocupados: host y
  guests reportan sus mandos asignados y el host reasigna con `SlotRemap` en
  caliente, sin reiniciar la ROM. Los slots liberados por una expulsión se
  reutilizan para el siguiente peer/espectador sin desplazar a los demás.
- **Espectador único**: un guest sin slots puede ver la partida; un segundo
  guest sin slots recibe el rechazo «Sala llena».
- **Unión en caliente (hot-join)** con sincronización de estado por savestate
  raw para pares del mismo endianness (Cemu↔Cemu o Wii U↔Wii U), sin reiniciar
  la ROM del host.
- **Expulsión** desde el menú rápido del host («Expulsar invitado»): libera
  todos los slots del peer principal expulsado; los guests restantes reciben
  el remap y el expulsado vuelve a la biblioteca con el aviso correspondiente.
  La lista de invitados muestra solo usuarios principales, con nombres
  `usuario`, `invitado de usuario`, `invitado 2 de usuario`, etc.
- **Menú rápido online** en FBNeo: Invitar, Expulsar, Cerrar sala/Abandonar
  sala; Guardar/Cargar/Reiniciar quedan ocultos en multi-peer.
- **Validación de handshake** en multi-peer: ROM/fingerprint no idéntica,
  contraseña incorrecta y handshake incompatible se rechazan con aviso y
  vuelta a la biblioteca; ya no se desconecta e inicia la ROM en local.
- **Detección de desync** cada 60 frames (hash de estado del core): aviso en
  pantalla y log `fbneo_multi_desync peer=... frame=... local=... remote=...`.
  El avance del core en multi-peer usa un **paso fijo de 1 frame emulado por
  frame de red**, evitando divergencias por el reloj real (`FrameClock`) al
  abrir menús o pausar; en local se conserva la cadencia original.
- **Controles locales de FBNeo con 4 puertos estáticos**: pueden asignarse
  hasta 4 mandos aunque la ROM sea de 2P; el core ignora los puertos que el
  driver no use. Ya no se carga el perfil `online-controls.conf` exclusivo:
  el online usa los controles locales y no modifica `ports.conf`,
  `control-map.conf` ni `rom-maps`.
- **Cierre limpio**: al cerrar sala, abandonar, salir de la ROM, ser expulsado
  o rechazado se desarma la sesión online (`netplayArmed`/`netplayConfig`), de
  modo que el siguiente juego abre en local salvo que se arme una sala nueva.
- **Biblioteca/UI**: saltos laterales ±5 en Lista por foco/scroll en Todos,
  Favoritos, # y A–Z; sin navegación vertical en Carrusel; carátulas FBNeo de
  Neo Geo con ajuste `contain` en Lista, Carrusel y Cards.

## Netplay NES/SNES

Se conserva el protocolo v6 de v0.11.0: salas de 2 jugadores, unión en
caliente, sincronización y savestates compartidos, retardo automático, SRAM
online con checkpoints, perfil/trucos, UPnP/NAT-PMP con diagnóstico de red y
cancelación de sala armada manteniendo X 3 s. Sin cambios de protocolo.

## Validación

- **NES/SNES**: NET-1..NET-8 confirmados por el usuario en Cemu host + Wii U
  WUHB/Aroma guest el 2026-12-23 (v0.11.0). Conservan su flujo de sala y la
  apertura automática de puerto UPnP/NAT-PMP; FBNeo usa el mismo menú de salas
  pero el servicio NAT automático no está conectado a su multi-peer.
- **FBNeo**: flujo multi-peer validado por el usuario en **Cemu con varias
  instancias** (host + guests): 3+3 y reparto dinámico, múltiples guests,
  espectador, unión en caliente sin reinicio, expulsión con remap en caliente,
  nombres `invitado N`, handshake/ROM/contraseña, desarme al salir y corrección
  del desync (logs sin `fbneo_multi_desync` tras abrir/confirmar el orden de
  mandos). **No se realizó prueba física Wii U↔Wii U por falta de un segundo
  equipo**; el savestate raw de FBNeo es de mismo endianness, por lo que
  Cemu↔Wii U no se declara compatible para FBNeo. El resto de apps conserva su
  estado previo; los RPX se incluyen sin prueba física (REL-4 descartado).

## Instalación

Descomprime `RetroU-v0.12.0.zip` en la raíz de la SD combinando `wiiu/` y
`retrou/` con tus datos, o actualiza desde la consola con Ajustes → SISTEMA.
Incluye siete WUHB y siete RPX (también como assets individuales), C-BIOS libre
para MSX, créditos, licencias, fuentes correspondientes, `build-manifest.json`
y `SHA256SUMS.txt`. No contiene juegos ni BIOS originales.
