# Validación v0.11.0 — juego online NES/SNES

Release estable del 2026-12-23. Entorno de validación del usuario: **Cemu
(host)** y **Wii U física con WUHB/Aroma (guest)**; RPX se incluye sin prueba
física (REL-4 descartado).

## Confirmado por el usuario

- **NET-1..NET-6** (2026-12-23): netplay v6 para NES/SNES, handshake, huella,
  sincronización de estado, savestates compartidos, retardo automático
  (mínimo 3, filtrado por menor RTT), unión en caliente, expulsión, perfil,
  contraseña y persistencia SRAM/checkpoints. SNES sin congelamiento en
  Sincronizando ni `UI stalled` en sesiones largas; fluidez confirmada.
- **NET-7 (Fase 5)** (2026-12-23): el usuario indicó marcarlo OK y dejó la
  prueba de invitado externo y NAT-PMP para entorno productivo. Evidencia en
  logs de Cemu:
  - Diagnóstico de red: `netplay_nat_diag_start port=54321`,
    `method=UPnP`, `state=Puerto abierto`, router `Huawei IGD`,
    `external=187.223.84.102:54321`, lease `3600`, `elapsed_ms=186`; al salir
    `netplay_nat_diag_stop` y estado `Inactivo ... Detenido`.
  - Sala host con ROM: `netplay_nat_start enabled=1 local_ip=192.168.1.130
    port=54321`, mapeo UPnP en `elapsed_ms=1399` con IP pública/puerto externo;
    al cerrar sala/salir `netplay_nat_stopped`, flush SRAM `ok=1`, restauración
    local, `local_close` y `netplay_cleanup`; UI sin `UI stalled`.
  - La detección del router requirió las consultas SSDP adicionales
    (`upnp:rootdevice` y M-SEARCH unicast al gateway). El mapeo real se
    confirmó con Huawei IGD; NAT-PMP no se ejercitó porque UPnP respondió
    primero y el router no contestó NAT-PMP en las pruebas previas.
- **NET-8** (2026-12-23): cancelación de partida online armada manteniendo X
  3 s en host y guest; logs de Cemu registran `netplay_ui_armed_cancel
  role=host|guest method=hold_x_3s`. Toast de 3 s «la partida en linea fue
  cancelada» y barra de progreso incluidos.

## Validación local

- Compiladas las siete apps y stageados los pares WUHB/RPX; `netplay_nat_test`
  y `netplay_format_test` en verde; `netplay_session_test` puede ser sensible a
  temporización bajo carga en este entorno, sin cambios de protocolo.
- Empaquetado con `python tools/package_release.py --version v0.11.0 --stable`.

## Pendiente en producción

- Conectar un invitado externo usando la IP pública y el puerto externo
  mostrados en Invitar; confirmar NAT loopback/UPnP en el router real.
- Ejercitar NAT-PMP en un router que lo soporte (o con UPnP desactivado) y
  confirmar que el borrado del mapeo desaparece en el panel del router.
- En redes con CGNAT/NAT doble no habrá apertura automática: abrir TCP
  manualmente o usar una VPN; no hay relay/TURN en esta versión.
- Online solo está integrado en NES/SNES; el resto de sistemas queda pendiente
  de réplica (NET-9..NET-13).
