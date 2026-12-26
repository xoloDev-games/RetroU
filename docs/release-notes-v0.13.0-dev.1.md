# RetroU v0.13.0-dev.1 — prueba de juego online N64

Build de prueba para el Discord (no estable, no validada en hardware). Basada
en v0.12.0: conserva el online de NES/SNES (v6) y FBNeo (multi-peer) y añade
el **online de RetroU64/N64** implementado en esta ronda (NET-13).

## Online N64 (RetroU64) — asumido funcional, pendiente de probar

- Salas desde `X` sobre una ROM → **Partida online** → Crear/Unirse/Diagnóstico.
  Host inicia la ROM en solo; guest entra en caliente con sincronización de
  estado en memoria sin reiniciar la ROM del host.
- Hasta 4 jugadores/slots según los puertos locales asignados (reparto dinámico
  por puertos ocupados, `SlotRemap` en caliente), espectador único y rechazo
  «Sala llena».
- Entrada host-autoritativa con retardo fijo de 3 VIs; detección de desync
  cada 120 VIs.
- Handshake con protocolo, huella de build/ROM/opciones y contraseña SHA-256;
  rechazos (`ROM no identica`, `Contrasena incorrecta`, `Handshake
  incompatible`, `Expulsado por el host`, `Sala cerrada`) devuelven a la
  biblioteca.
- Menú rápido online (`HOME`): Invitar/Expulsar/Cerrar sala (host) y
  Estado de sala/Abandonar sala (guest); Guardar/Cargar/Reiniciar ocultos;
  pausa coordinada al abrir menú.
- Guardados online aislados en `retrou/saves/n64/online/<hash>/`.
- UPnP/NAT-PMP del host con el servicio de Fase 5; Invitar muestra IP pública
  y puerto externo cuando hay mapeo.

## Validación y límites

**No validado en Wii U ni en Cemu.** Se entrega como build de prueba para que
la comunidad lo pruebe en **dos Wii U/Aroma con el mismo build y la misma
ROM**. Cemu no es fiable para N64 (dynarec PowerPC no recompilable por Cemu;
pantalla negra tras `stage=10 ejecutando`). Savestate raw de mismo endianness
(Wii U↔Wii U o Cemu↔Cemu; Cemu↔Wii U no declarado). Sin rollback. Si falla
UPnP/NAT-PMP o hay CGNAT, abrir TCP manualmente (sin relay/TURN).

## Instalación

Descomprime `RetroU-v0.13.0-dev.1.zip` en la raíz de la SD (o usa los WUHB/RPX
individuales). Incluye las siete apps, C-BIOS libre para MSX, créditos,
licencias y fuentes. No contiene juegos ni BIOS originales de fabricantes.
