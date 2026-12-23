# RetroU v0.11.0-dev.2 ? netplay NES/SNES (dev)

Release de desarrollo basada en v0.10.1 para validar netplay en NES y SNES.

## Incluye
- Netplay TCP para NES y SNES (WUHB/Aroma y Cemu): sala de m?ximo 2 jugadores,
  retardo autom?tico con m?nimo 3 frames y filtrado por menor RTT del handshake,
  uni?n en caliente, sync de estado, savestates compartidos, SRAM online con
  checkpoints/respaldos, perfil/trucos online, preflight de contrase?a/ROM,
  expulsi?n y sala persistente.
- SNES: modo delay-only con reloj real (~59,94 Hz) y recuperaci?n de frames;
  sin serializaci?n de estado por frame.
- Correcciones de estabilidad: sin congelamiento en ?Sincronizando...? durante
  el di?logo SRAM; checkpoint SRAM sin asignaci?n din?mica (evita el cuelgue de
  Cemu tras reanudar); watchdog con sub-etapas de diagn?stico.
- Siete apps WUHB y RPX, C-BIOS libre integrada, fuentes correspondientes y
  licencias. RPX se incluye sin validaci?n f?sica (REL-4 descartado).

## Validaci?n
NET-1..NET-6 confirmados por el usuario en Cemu host + Wii U WUHB/Aroma (guest
v6) el 2026-12-23; suite host en verde. Detalles en `docs/netplay-validation.md`.
Pendiente/limitaci?n: Fase 5 (UPnP/NAT-PMP y diagn?stico de red) no implementada;
el puerto TCP debe abrirse manualmente. Netplay solo est? integrado en NES/SNES.
