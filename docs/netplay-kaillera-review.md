# Kaillera Reborn: posibilidad futura — 2026-12-03

Evaluación de fuentes y protocolo; no hay cliente integrado, dependencias nuevas, servidor desplegado ni prueba Wii U. El usuario decide conservarlo como posibilidad y prioriza Atari 2600.

Kaillera Reborn es un directorio/comunidad de clientes, servidores y documentación, no un motor Wii U listo para enlazar: https://github.com/kaillerareborn/kaillerareborn.github.io. El protocolo clásico intercambia controles mediante servidor y espera las entradas de los participantes; no proporciona automáticamente rollback ni compatibilidad entre diferentes motores.

Una integración en RetroU es técnicamente plausible: cliente nativo, sockets Wii U, bucle de emulación por frame e inyección de entradas de red. Los clientes C#/WPF o DLL Windows consultados no se cargan directamente. El antiguo port C++/SDL a GCW Zero demuestra que existe trabajo fuera de Windows, pero sus dependencias Linux, temporización, endian y licencias requieren revisión; no constituye un port Wii U validado.

## Encaje con mínima configuración

Con servidor público accesible, las Wii U serían clientes y normalmente iniciarían conexiones salientes: se evita pedir redirección de puertos a cada jugador, sujeto a las políticas de sus redes. La sala puede tener un anfitrión lógico aunque un servidor externo transporte las entradas. Hay dependencia de disponibilidad, permisos, capacidad y latencia de ese servidor; no se presume autorización ni continuidad gratuita de servidores comunitarios.

El modo P2P es una alternativa distinta: un listado de salas no garantiza perforación NAT ni elimina CGNAT/firewalls. Requiere comprobar cada implementación y, en su caso, añadir descubrimiento/perforación y relay. Alojar un servidor en casa vuelve a introducir la necesidad de acceso entrante. Kaillera no elimina por sí mismo este problema.

## Consideraciones para un futuro piloto

- Misma ROM, revisión de core, opciones, SRAM/estado inicial, región y secuencia determinista. No prometer interoperabilidad Wii U/PC/otros emuladores solo por compartir protocolo.
- Mensajes little-endian y entradas con codificación explícita; evitar casts de estructuras nativas en PowerPC big-endian. Validar tamaños, orden, retransmisión, timeouts y desconexiones.
- Mantener red/UI responsivas durante esperas; el protocolo clásico con retardo puede añadir input lag o detener el avance si falta un jugador. No asumir rollback.
- Menú cliente sin pausar: seguir emulación/red y enviar entrada neutral. Menú host: pausa coordinada y aviso remoto. Kick no equivale a un baneo persistente. Son políticas RetroU por diseñar, no funciones gratuitas del protocolo.
- Desactivar estados manuales durante partidas online inicialmente; cualquier carga del host requeriría coordinación y estado idéntico en todos. Guardar/cargar localmente no basta.
- Auditar la licencia del cliente exacto y su compatibilidad con cada ejecutable; no atribuir una licencia única a todo Kaillera ni copiar clientes de licencia no confirmada. Conservar la UI nativa RetroU y usar otros frontends solo como referencia.

Fuentes primarias: protocolo https://kaillerareborn.github.io/resources/kailleraprotocol.txt; sincronización https://github.com/caromdreamer/direlera-rs/blob/main/GAME_SYNC_PROTOCOL.md; servidor https://github.com/hopskipnfall/EmuLinker-K; cliente GCW Zero https://github.com/aovrn/p2pkaillera-gcw0; cliente C#/WPF https://github.com/benbaker76/KailleraNET. No se contactó a los autores ni se operó ningún servidor.
