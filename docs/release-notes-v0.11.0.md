# RetroU v0.11.0 — juego online NES/SNES

Primer release estable con **juego online para NES y SNES** (WUHB/Aroma y
Cemu). Incluye todo lo publicado en v0.10.1 y añade:

## Netplay NES/SNES

- Salas de hasta 2 jugadores con host que inicia la ROM en solo y guest que
  entra en caliente; sincronización del estado y savestates compartidos.
- Handshake con huella SHA-256 de ROM/core/app, barrera READY tras elegir el
  modo de guardado, contraseña opcional de sala, nombre de usuario compartido,
  perfil/trucos online y expulsión/cierre de sala.
- Retardo automático con mínimo de 3 frames y cálculo por el menor RTT del
  handshake; SNES usa modo delay-only con reloj real (~59,94 Hz) y recuperación
  de frames, sin serializar el estado en cada frame.
- SRAM online separada con checkpoints de 30 s, escritor asíncrono, flush al
  salir y copia de respaldo local con rotación; sin asignación dinámica en el
  checkpoint que congelaba Cemu.
- HUD con ping, retardo y jugadores; menús de invitado sin pausa, menú rápido
  del host y avisos de conexión/errores.
- Fase 5: apertura automática del puerto TCP con **UPnP IGD** (descubrimiento
  SSDP multicast/unicast) y fallback **NAT-PMP**, renovación y borrado del
  mapeo, clave `upnp=` en `netplay.conf`, pantalla **Diagnóstico de red** en
  Partida online y visualización de IP pública/puerto externo en Invitar.
- Cancelación de partida online armada en la biblioteca manteniendo **X 3 s**
  (host y guest), con barra de progreso y toast «la partida en linea fue
  cancelada»; el toque corto de X sigue abriendo las opciones de ROM.
- Corrección Cemu: referencia compartida de `socket_lib` para que
  `netplay_local_ip()` no desactive los sockets del servicio NAT.

## Validación

NET-1..NET-8 confirmados por el usuario en Cemu host + Wii U WUHB/Aroma guest
el 2026-12-23; logs de Cemu confirman el mapeo UPnP en Huawei IGD
(`54321 → 187.223.84.102:54321`), diagnóstico, sala host, cierre y cancelación
de sala host/guest. Pruebas host de netplay incluidas en el repositorio
(`netplay_format_test`, `netplay_session_test`, `netplay_nat_test`).
Los RPX se incluyen para Tiramisu/Homebrew Launcher, pero su prueba física sigue
descartada (REL-4). El fallback NAT-PMP y la conexión de un invitado externo
por IP pública no se probaron en Cemu por falta de un guest fuera de la red y
se validarán en entorno productivo; si el router no coopera, abre manualmente
el puerto TCP 54321 o el que elijas en el router.

## Instalación

Descomprime `RetroU-v0.11.0.zip` en la raíz de la SD combinando `wiiu/` y
`retrou/` con tus datos, o actualiza desde la consola con Ajustes → SISTEMA.
Incluye siete WUHB y siete RPX (también como assets individuales), C-BIOS libre
para MSX, créditos, licencias, fuentes correspondientes, `build-manifest.json`
y `SHA256SUMS.txt`. No contiene juegos ni BIOS originales.
