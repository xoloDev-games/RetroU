# Validación v0.12.0 — juego online NES/SNES/FBNeo

Release estable del 2026-12-24. Incluye el online NES/SNES validado en
v0.11.0 y el nuevo online multi-peer de FBNeo. RPX se incluye sin prueba física
(REL-4 descartado).

## Confirmado por el usuario (FBNeo online, Cemu multi-instancia)

- Reparto dinámico de slots según puertos locales: FBNeo expone 4 puertos
  locales estáticos; con 3 mandos asignados el host recibe 3 slots y el guest
  los restantes (p. ej. 3+3). El reparto 2+2+2 anterior se debía a que la UI
  limitaba los puertos al número de jugadores de la ROM activa; corregido.
  Logs de referencia: `fbneo_multi_start role=host|guest total=6
  host_mask=7 guest_mask=7` y `fbneo_multi_welcome ... slotmask=...`.
- Múltiples guests y espectador único: `slotmask=0` para espectador; un
  segundo guest sin slots recibe `Sala llena`.
- Unión en caliente sin reiniciar la ROM: sincronización de savestate raw
  (`fbneo_multi_sync_begin`/`sync_done`; p. ej. frame 905, size 415819).
- Expulsión desde el menú rápido del host: libera todos los slots del peer
  principal; los guests restantes reciben `SlotRemap` en caliente y el
  expulsado vuelve a la biblioteca (`fbneo_multi_rejected`,
  `fbneo_multi_return_library`). Los slots liberados se reutilizan sin
  recorrer/desplazar los demás.
- Nombres de invitados principales: `usuario`, `invitado de usuario`,
  `invitado 2 de usuario`, etc.; la lista de expulsión solo muestra usuarios
  principales.
- Menú rápido online con Invitar/Expulsar/Cerrar sala/Abandonar sala; en
  multi-peer se ocultan Guardar/Cargar/Reiniciar.
- Validación de handshake multi-peer: ROM no idéntica, contraseña incorrecta y
  handshake incompatible se rechazan con aviso y retorno a biblioteca (log
  `fbneo_multi_rejected reason=ROM no identica`, `fbneo_multi_stopped`,
  `fbneo_multi_return_library`).
- Cierre limpio: al cerrar/abandonar/salir/expulsar se desarma la sesión; el
  siguiente juego abre en local (sin `fbneo_multi_start` no solicitado).
- Detección de desync y corrección: en un primer log apareció
  `fbneo_multi_desync peer=1 frame=5520 ...` tras abrir/confirmar el orden de
  mandos, porque `RplCore::runFrame()` podía ejecutar 0..3 pasos de FBNeo según
  el reloj real en host/guest. Con el paso fijo de 1 frame emulado por frame de
  red en multi-peer (`19e7867`), el usuario repitió el escenario en Cemu
  (host+guest, sync frame 905, `n64_controller_order_started/confirmed_partial`
  y remaps) y el log **no volvió a mostrar `fbneo_multi_desync`**.
- Controles: FBNeo usa controles locales de 4 puertos estáticos; el perfil
  exclusivo `online-controls.conf` se retiró y el online no modifica
  `ports.conf`, `control-map.conf` ni `rom-maps`.
- UI: saltos laterales ±5 en Lista por foco/scroll (Todos/Favoritos/#/A–Z),
  sin vertical en Carrusel y carátulas FBNeo con `contain`.

## Confirmado previamente (NES/SNES)

- **NET-1..NET-8** (2026-12-23): netplay v6 NES/SNES, handshake/huella,
  sincronización y savestates, retardo automático (mínimo 3, menor RTT),
  unión en caliente, expulsión, perfil/contraseña, SRAM/checkpoints, UPnP IGD
  en Cemu host + Wii U WUHB/Aroma guest, diagnóstico de red y cancelación de
  sala armada con X 3 s. Detalle en `hardware-release-v0.11.0.md` y
  `netplay-validation.md`.

## Validación local

- Compiladas las siete apps (WUHB/RPX) y stageados los pares en `dist/`.
- Suites host relevantes en verde, incluidas `netplay_room_test`,
  `netplay_multi_transport_test`, `netplay_format_test`, `netplay_nat_test` y
  las pruebas de UI/navegación aplicables.
- Empaquetado con `python tools/package_release.py --version v0.12.0 --stable`.

## Limitaciones y pendientes

- **FBNeo online no se probó en Wii U física↔Wii U** (el usuario no dispone de
  una segunda consola). La sincronización de estado de FBNeo usa savestate raw
  de mismo endianness (Cemu↔Cemu o Wii U↔Wii U), por lo que Cemu↔Wii U no se
  declara compatible para FBNeo.
- FBNeo multi-peer no implementa rollback; usa avance con retardo de 3 frames
  y sincronización de estado en la unión.
- No hay relay/TURN: CGNAT o NAT doble pueden impedir la conexión directa.
  NES/SNES dispone de apertura automática UPnP/NAT-PMP y diagnóstico de red;
  el multi-peer de FBNeo no tiene conectado ese servicio automático, por lo que
  requiere el puerto TCP accesible (red local o reenvío manual).
- RPX sin validación física (REL-4 descartado).
