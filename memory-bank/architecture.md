# Arquitectura de RetroU

## Stack
- Frontend Wii U en C++17 con GX2 (`native/src/gx2/`) y CMake/devkitPro (WUT).
- Siete apps WUHB/RPX con un core Libretro estático por app:
  NES (FCEUmm), SNES (Snes9x), GBA/GB/GBC (mGBA), MSX (blueMSX),
  FBNeo, Atari 2600/5200/7800 (Stella/a5200/ProSystem) y N64 (RetroU64).
- Dependencias de sistema: SDL2, FreeType, libpng, curl, mbedtls, zlib/bz2/brotli.
- Pruebas host en Windows con MSVC y Python (`native/tests/run-host-tests.cmd`).

## Estructura
- `native/src/gx2/gx2_core_test_main.cpp`: bucle principal, biblioteca, menús,
  ajustes, controles, estados, netplay, trucos, actualizador y presentación GX2.
- `native/src/rpl_core.*`: adaptador de cores Libretro estáticos; entrada,
  audio, vídeo, SRAM, estados, opciones y API de trucos.
- `native/src/retronet/`: cliente C++/WUT RetroNet (NET-14): codec RN, STUN,
  rendezvous HTTP/JSON, capa fiable, sesiones Host/Guest y relay WebSocket con
  libcurl/mbedTLS (`libretronet_client.a`). Enlazado en NES/SNES via
  `netplay_retronet.{hpp,cpp}` (NET-15: Bridge con hilo de red, `probeRoom` y
  `listRooms` filtrado por sistema + hash de ROM; salas `listed` abiertas o
  personalizadas ocultas; NET-16: `MultiBridge` multi-peer para FBNeo via
  `MultiTransport`/`netplay_multi_session` con `startHostRetronet`/
  `startGuestRetronet`).
- `native/src/netplay*`: transporte TCP/RetroNet (`netplay.cpp`), formato/protocolo v6,
  sesión rollback, identidad/huella, perfil online, persistencia SRAM online y
  Fase 5 NAT (`netplay_nat.{hpp,cpp}`: UPnP IGD/NAT-PMP en hilo propio).
  Netplay multi-peer de FBNeo aislado en `netplay_room.{hpp,cpp}`,
  `netplay_multi_transport.{hpp,cpp}` y `netplay_multi_session.{hpp,cpp}`.
- `native/src/libretro_cheat_panel.hpp` y `libretro_cheat_catalog.hpp`: panel de
  trucos Libretro y catálogo fijado de libretro-database.
- `native/src/retrou_data.*`, `retrou_assets.*`, `retrou_bios.*`,
  `rom_paths.*`, `rom_settings.*`: escaneo de ROMs, datos SD, assets, BIOS,
  opciones por app/ROM y actualizador.
- `native/src/core_options.*`, `wpad_input.*`, `msx_keyboard.*`: opciones de
  core, mandos GamePad/WPAD y teclado virtual MSX.
- `native/src/n64/`: integración N64 (motor, vídeo, input, estados, trucos,
  perfiles gráficos, migración).
- `native/src/gx2/`: renderer, texto, imágenes, datos de biblioteca y diagnósticos.
- `native/cores/retrou64/`: fuentes versionadas del motor N64 y GLideN64.
- `native/tests/`: pruebas host; `tools/`: generadores/empaquetado;
  `assets/`: iconos/splash/controles; `docs/`: documentación y validaciones.
- Ignorados/reconstruibles: `native/build/`, `.cores/`, `dist/`, `.context/`.

## Construcción
- Configurar/compilar: `cmake --build native/build --target stage_apps -j4`
  desde MSYS2/devkitPro.
- Pruebas host: `native\tests\run-host-tests.cmd`.
- Datos de usuario siempre bajo `sd:/retrou/` (nunca `retroarch/`).
