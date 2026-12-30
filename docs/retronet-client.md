# Cliente RetroNet C++/WUT (NET-14) — 2026-12-29

Cliente portable en C++17 del sistema RetroNet, preparado para compilarse en
Wii U/WUT y ejecutar las pruebas host en Windows. Implementa la misma
investigación que el lobby de Cloudflare (descubrimiento HTTPS, STUN, UDP hole
punching, relay WebSocket de respaldo) y una capa fiable sobre los paquetes
`DATA`. Sustituye la dependencia de servicios de RetroArch: no comparte
protocolo, configuración ni salas con RetroArch.

**Estado:** modulo aislado en `native/src/retronet/`. La biblioteca
`libretronet_client.a` compila para WUT (target CMake `retronet_client`) y la
prueba host `retronet_client_test` pasa. **No esta enlazado aun en las siete
apps ni validado en Wii U/Cemu contra el lobby real.**

## Archivos

| Archivo | Contenido |
|---|---|
| `native/src/retronet/rn_protocol.{hpp,cpp}` | Paquetes RN (cabecera de 24 bytes, big-endian), IDs y hex |
| `native/src/retronet/rn_net.{hpp,cpp}` | `UdpSocket` no bloqueante (WUT/POSIX/WinSock), `resolveIpv4`, `localIpv4For`, reloj/espera |
| `native/src/retronet/rn_stun.{hpp,cpp}` | Binding Request/Response RFC 5389 (IPv4), `XOR-MAPPED-ADDRESS`, `stunQuery` sobre el socket de juego |
| `native/src/retronet/rn_rendezvous.{hpp,cpp}` | `HttpTransport`, `RendezvousClient` (config, lista, crear, heartbeat, borrar, unirse, sondeo de peers, heartbeat/salida de peer) usando `update_json.hpp` |
| `native/src/retronet/rn_reliable.{hpp,cpp}` | Capa fiable ordenada sobre `DATA`: fragmentacion, ACK acumulativo + bitmap de 32, ACK piggyback, RTO exponencial |
| `native/src/retronet/rn_ws.hpp` | Interfaz `WebSocketTransport` / `WebSocketFactory` |
| `native/src/retronet/rn_curl.{hpp,cpp}` | `CurlHttpTransport` y `CurlWebSocketTransport` (libcurl 8.7.1 `CONNECT_ONLY=2L`, `curl_ws_send/recv`, CA de `update_ca_bundle.hpp`) |
| `native/src/retronet/rn_session.{hpp,cpp}` | `HostSession` y `GuestSession` |
| `native/tests/retronet_client_test.cpp` | Pruebas host (unitarias + e2e loopback) |

## API principal

```cpp
retrou::retronet::HostSession host;
HostOptions opts;
opts.rendezvousUrl = "https://retronet.xolodev.dev";
opts.name = "Sala de JOGUEL96"; opts.game = "Super Mario Bros 3"; opts.system = "nes";
std::string error;
if (!host.start(opts, &curlHttp, wsFactory, &error)) { /* error */ }

// En un hilo de red, periodicamente (p. ej. cada 5-19 ms):
host.update();

// Mensajes fiables por peer (la sesion los trocea en DATA y los reenvia):
host.sendToPeer(peerId, data, len);
while (host.pollMessage(&fromPeerId, msg)) { /* msg completo y ordenado */ }
host.close();
```

`GuestSession::connect(opts, &curlHttp, wsFactory, &error)` es bloqueante:
hace `GET /v1/config`, STUN, `POST /peers`, perforacion directa y, si no hay
camino en ~2,5 s, relay WebSocket; termina cuando hay camino o vence
`connectTimeoutMs` (20 s por defecto). Despues se llama a `update()`,
`send()`, `pollMessage()` y `close()` igual que en el host.

- **Hilo:** `update()`/`connect()` pueden hacer HTTP bloqueante (curl) y
  `sleepMs(5)` durante la union; deben ejecutarse desde un hilo de red.
- **Relay:** el cliente C++ soporta el relay WebSocket de Cloudflare
  (`relay.transport == "websocket"`, con token). El relay UDP del demonio
  autoalojado no se implementa aqui; si el lobby solo ofrece UDP, la sesion
  funciona sin respaldo (solo directo).
- **Capa fiable:** mensaje maximo 256 KiB configurable, MTU 1200 bytes
  (payload RN maximo 1376), ventana 32 fragmentos, RTO 200 ms..1 s. El
  protocolo de frames/sesion de RetroU (v6 o multi-peer) iria por encima de
  `send`/`pollMessage`; no se ha conectado aun.
- **STUN:** si falla, la sesion continua solo con candidatos LAN o relay.
- **Cerrar:** `close()` envia `BYE` a los peers, espera vaciado del relay,
  borra la sala (host) o sale de ella (guest), y cierra sockets/WebSocket.

### Flujo de la sesion (portado de host.js/guest.js)

1. `GET /v1/config` -> STUN (`stun.cloudflare.com:3478`), relay WS y TTL.
2. Host: bind UDP, STUN con ese socket, candidato LAN (IP local hacia el STUN)
   y `POST /v1/rooms`. Guest: bind UDP, STUN, `POST /v1/rooms/:id/peers`.
3. Guest envia `PUNCH` directo a los candidatos del host. Host descubre peers
   por sondeo corto (`wait=0`, `pollIntervalMs` 1500 ms en Cloudflare) y envia
   `PUNCH` a los candidatos del guest. `PUNCH_ACK` por la misma ruta fija el
   camino directo; `KEEPALIVE` cada 5 s.
4. Sin directo en ~2,5 s: `PUNCH` por relay WebSocket (`wss://.../v1/relay`,
   token en query). Si el directo aparece en los primeros 8 s desde relay, se
   sube a directo. Reconexion del WebSocket con backoff 0,5..5 s; al reconectar
   se reenvian `BIND`/`PUNCH`.
5. `DATA` lleva los datagramas de `ReliableEndpoint` (16 bytes de cabecera
   fiable + payload) en el payload RN.

## Capa fiable sobre DATA

Cabecera fiable (16 bytes, big-endian):

| Offset | Tamano | Campo |
|---|---|---|
| 0 | 1 | version = 1 |
| 1 | 1 | type: 1 = DATA, 2 = ACK |
| 2 | 1 | flags DATA: bit0 FIRST, bit1 LAST |
| 3 | 1 | reservado |
| 4 | 4 | seq del fragmento |
| 8 | 4 | ackSeq (mayor seq contiguo recibido) |
| 12 | 4 | ackBits (bit i = seq ackSeq+1+i recibido) |

- Fragmentos de `mtu - 16` bytes; mensajes mayores se trocean y se reensamblan
  en orden por `seq`.
- Todas las tramas (DATA y ACK) llevan `ackSeq`/`ackBits`; los DATA hacen de
  ACK piggyback. ACK-only se emite cuando hay datos recibidos sin respuesta.
- Reenvio por temporizador (`rtoMs << min(reintentos,4)` limitado a
  `maxRtoMs`), ventana de 32 fragmentos en vuelo, deteccion de duplicados y
  fuera de ventana.

## Compilacion y pruebas

- **Host (MSVC, Windows):** bloque RetroNet de `native/tests/run-host-tests.cmd`
  (compila `retronet_client_test.cpp` + fuentes `native/src/retronet/*.cpp` y
  ejecuta `native/build/retronet-client-test.exe`).
- **Wii U (devkitPPC/WUT):**

  ```sh
  cmake --build native/build --target retronet_client -j4
  # genera native/build/libretronet_client.a con -DRETRONET_ENABLE_CURL=1
  # enlaza curl mbedtls mbedx509 mbedcrypto
  ```

## Verificacion realizada

- `native/build/retronet-client-test.exe`: **OK**.
  - Protocolo RN: roundtrip, rechazo de magic/version/tipo/longitud invalidos,
    payload maximo, hex/sesion/IDs.
  - STUN: codec request/response y consulta real por UDP loopback a un
    servidor STUN simulado (mismo puerto del cliente).
  - Capa fiable: mensajes pequenos, 1000 bytes troceados con MTU 300, mensaje
    vacio, limites de tamano/cola; simulacion con perdida de primeros intentos
    (seq 2 y 5), reordenacion, duplicado y reenvio (1500 bytes entregados
    exactos, `retransmits > 0`, `duplicates > 0`, `outOfOrder > 0`, ACK en
    ambos sentidos).
  - Rendezvous: parseo de config/lista/union/sondeo, construccion de cuerpos
    y cabeceras, errores HTTP (`invalid_password`), error de red y JSON malo.
  - E2E con UDP real loopback + STUN simulado + lobby HTTP simulado + hub
    WebSocket simulado (misma logica que `RelayRoom`):
    - guest `forceRelay`: camino `relay`, eco fiable de 1000 bytes guest->host
      y 700 bytes host->guest, segundo mensaje, cierre ordenado.
    - guest normal: prefiere `direct` aunque el relay este configurado, eco
      fiable correcto.
- `libretronet_client.a`: compilado con el toolchain WUT y libcurl 8.7.1 +
  mbedTLS 2.28.8 de devkitPro.

## Integracion NES/SNES (NET-15, 2026-12-29)

- `native/src/netplay_retronet.{hpp,cpp}`: `Bridge` arranca un hilo propio que
  ejecuta `HostSession` o `GuestSession` (HTTP/STUN/WebSocket bloqueantes fuera
  del hilo de juego) y expone colas de mensajes fiables (`send/recv/hasIncoming`,
  `roomCode/pathKind/lastError/status`). `probeRoom()` consulta
  `GET /v1/rooms/:id` para el preflight del invitado.
- `native/src/netplay.cpp` (+ `netplay.hpp`): cuando `netplay_config.retronet`
  esta activo (builds NES/SNES con `RETROU_RETRONET=1`), `netplay_init` crea el
  `Bridge` en lugar de abrir TCP/UPnP; `netplay_send/recv/has_data/peer_is_connected/
  get_peer_count` delegan en el Bridge. El modo TCP+UPnP clasico sigue intacto
  (clave `retronet=0` o `transport=tcp` en `netplay.conf`, o desde Avanzadas).
- `native/CMakeLists.txt`: `retrou_nes_gx2` y `retrou_snes_gx2` reciben
  `netplay_retronet.cpp`, `RETROU_RETRONET=1` y enlazan `retronet_client`.
- UI (`gx2_core_test_main.cpp`): `netplay.conf` admite `retronet=0/1`,
  `lobby=URL`, `room_code=CODIGO` y `retronet_force_relay=0/1`; Crear sala en
  modo RetroNet pide usuario/contrasena y el codigo aparece en Invitar al
  iniciar la partida; Unirse a sala pide codigo + contrasena; el preflight del
  guest consulta el lobby (sala inexistente/llena/requiere contrasena) sin
  abrir sesion; Invitar y Diagnostico muestran codigo, ruta (directa/relay),
  estado y error. Lobby por defecto:
  `https://retronet.xolodev.dev`.
- Partida rapida / salas abiertas y personalizadas (2026-12-29, mismo NET-15):
  - El lobby Cloudflare (v0.2.1, migracion D1 `0003_listed.sql`) admite
    `listed` en `POST /v1/rooms`: `true` = partida abierta (visible en
    `GET /v1/rooms`), `false` = partida personalizada (oculta del listado pero
    accesible por codigo en `GET /v1/rooms/:id` y al unirse). `GET /v1/rooms`
    filtra por `system` y `fingerprint` (y solo devuelve `listed=1`).
  - El host elige en «Crear sala» Abierta (sin contrasena, aparece en Partida
    rapida) o Personalizada (privada, contrasena opcional). Se guarda como
    `retronet_listed=0/1` en `netplay.conf`.
  - La sala expone `fingerprint` = SHA-256 del contenido de la ROM (hash de
    `netplay-hash-cache.conf`) y `system` (`nes`/`snes`; para el futuro FBNeo
    se usara su plataforma `neogeo`/`pocket`/`cps`).
  - «Partida rapida» consulta el lobby con `system=<RETROU_CORE_SYSTEM>` y
    `fingerprint=<hash de la ROM seleccionada>`; el cliente vuelve a filtrar
    por sistema, hash, `listed=true`, sin contrasena y con hueco libre. La
    consulta HTTP/TLS se ejecuta en un hilo propio (`netplay_retronet_search_*`)
    para no bloquear el hilo de UI ni usar curl/TLS en el. Al elegir una sala
    se arma el guest y se lanza automaticamente la ROM seleccionada (cotejando
    hash, aunque el nombre del archivo difiera).
  - Lobby por defecto en la app: `https://retronet.xolodev.dev` (DNS proxied
    `AAAA 100::` + Worker Route `retronet.xolodev.dev/*` en la zona
    `xolodev.dev`, que sirve el certificado Universal SSL de la zona con
    NotBefore 19/12/2026; el relay es `wss://retronet.xolodev.dev/v1/relay`;
    fallback sin usuario: `https://retronet-lobby.xolodev.workers.dev`).
    `loadNetplayConfig` migra automaticamente un `lobby=` antiguo con el
    subdominio `workers.dev` personal al nuevo dominio.
  - Fix relay WebSocket en Cemu: `curl_ws_send` puede devolver `CURLE_AGAIN`
    con `sent > 0` (bytes ya bufferizados por libcurl). `flushTx()` avanza
    `txOffset_` por `sent` tambien en ese caso y marca `flushPending_` para
    forzar `ws_flush` con un frame vacio; antes se reenviaba el payload y se
    corrompian los paquetes RN sobre WSS.
  - Fix Cemu (TLS): el libcurl de WUT (8.7.1 + mbedTLS) compila
    `--with-ca-path=/vol/storage_mlc01/sys/title/0005001b/10054000/content/scerts`
    y su backend mbedTLS parsea tambien `CURLOPT_CAPATH` aunque se pase
    `CURLOPT_CAINFO_BLOB`; en Cemu esa ruta no existe y falla con «Problem with
    the SSL CA cert». `rn_curl.cpp` apunta `CURLOPT_CAPATH` a un directorio
    vacio de la SD (`/vol/external01/retrou/config/retronet-ca-empty`) y sigue
    usando el blob CA del actualizador para verificar.
  - El preflight de invitado (partida personalizada o rapida) rechaza salas de
    otro sistema, de otro hash de ROM, llenas o con contrasena no introducida.
  - Filtro por sistema: nunca se muestran salas de SNES en la app NES ni
    viceversa; la comparacion se hace en el Worker (`system`) y de nuevo en
    `netplay_retronet::listRooms`/preflight.
- Desconexion abrupta y tirones (2026-12-29): `HostSession` deja de sondear
  el lobby mientras hay un peer conectado; la sala pide TTL 45 s (heartbeat
  ~15 s) para que una sala con host muerto desaparezca del listado en <1 min,
  y el guest hace heartbeat del peer cada 40 s (TTL del lobby 60 s).
  Si no llegan paquetes del otro extremo en 10 s (keepalive cada ~2 s), el host
  elimina el peer y lo da de baja del lobby (`leaveRoom`) para liberar la
  plaza, y el guest cierra con `host_timeout`; `netplay_session` lo trata como
  `connection_lost` y vuelve a la biblioteca con aviso. Los calculos de
  timeout/fallback usan un `nowMs()` fresco posterior al procesado de paquetes
  y comprueban `now > sello` antes de restar (evita underflow uint64 cuando un
  paquete recibido en el mismo update tiene sello mas nuevo). Ademas, si un extremo
  recibe cualquier paquete por relay de un peer que figura como `direct`,
  cambia de inmediato a relay (`relay_switch_on_rx`) para no dejar las
  respuestas atrapadas en un directo roto. El corredor de puertos
  en el host (`Bridge`) se reinicia al recibir un invitado nuevo. El timeout
  es de 10 s (keepalive cada ~2 s). Si el camino directo deja de recibir
  paquetes DIRECTOS durante 4 s (p. ej. hairpin NAT inestable con dos
  instancias en el mismo PC), host y guest degradan automaticamente a relay
  WebSocket (`directFailed`, sin volver a intentar directo en esa sesion). El
  Bridge registra eventos con prefijo
  `netplay_retronet` (`host_start`, `host_room_created`, `host_peer_connected`,
  `host_peer_lost`, `host_session_ended`, `guest_connect`, `guest_connected`,
  `guest_path`, `guest_connect_failed`, `guest_session_ended`) para
  diagnosticar desconexiones. Las consultas HTTP de Preflight/Partida rapida
  usan `RetronetSocketGuard` para que `socket_lib_finish()` de
  `netplay_cleanup()` no rompa el siguiente intento ("Couldn't connect ...
  after 0 ms"). Queda un
  heartbeat HTTPS del guest cada ~40 s y del host cada ~100 s, que pueden
  causar un tirón breve si el lobby tarda; el relay WebSocket y los punches
  directos no dependen de esas peticiones.

## Pendiente (no cubierto por NET-14/NET-15)

Validado en Cemu (dos instancias WUHB) el 2026-12-29: Partida rapida y
personalizada en NES y SNES, expulsion, cierre normal de sala, desconexion
abrupta del host sin congelar, savestates y limpieza de sala huerfana por TTL.
Queda pendiente:

1. Prueba en Wii U fisica (NES/SNES) contra `https://retronet.xolodev.dev`:
   TLS/WSS con CA del actualizador, relay del Durable Object, red real/CGNAT y
   falsos cortes con timeout de 10 s en redes lentas.
2. Validar NAT real/CGNAT, latencia/estabilidad del hilo de red con HTTP
   bloqueante, y limites del plan Free de Cloudflare.
3. Al integrar RetroNet en FBNeo, usar `system` = plataforma (`neogeo`,
   `pocket`, `cps`) tanto al crear la sala como en el filtro de Partida rapida;
   hoy FBNeo sigue con su online multi-peer TCP y no usa RetroNet.
4. Reconexion automatica del guest tras corte y mostrar RTT/retardo RetroNet en
   el HUD.
