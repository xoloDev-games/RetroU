# Notas de impacto y acoplamientos

- `native/src/gx2/gx2_core_test_main.cpp` es compartido por las siete apps.
  Los macros `RETROU_NETPLAY`, `RETROU_N64_ENGINE`, `RETROU_CORE_SYSTEM`,
  `RETROU_FBNEO`, `RETROU_MSX`, `RETROU_ATARI_MULTI` cambian el código activo:
  un cambio sin guardas puede romper otra app o N64.
- `rpl_core.cpp` enlaza símbolos Libretro directos (`retro_*`) en apps no
  Atari; en Atari multicore usa `atari_core_api.hpp` con símbolos aislados por
  prefijo (`atari2600_`, `atari5200_`, `atari7800_`). Añadir una función de core
  exige tocar `rpl_core.hpp`, `rpl_core.cpp`, `atari_core_api.hpp` y CMake.
- `netplay_format.hpp`/`.cpp` define el protocolo v4. Un cambio de campos,
  payloads o versión rompe la compatibilidad entre pares y requiere actualizar
  `netplay_session.cpp` y las pruebas de formato/sesión.
- `native/src/netplay.cpp` no debe usar `getsockopt(SO_ERROR)` en `__WUT__`:
  Cemu aborta si el valor es distinto de cero. El guest se detecta con
  `getpeername`; la sesión cierra con timeout de 5 s (`connection_timeout`).
- `netplay_session` arranca al host en `PLAYING` (juego solo) y al guest en
  `CONNECTING`; al conectar un guest el host pasa por handshake/sync en caliente.
  Cualquier cambio en estados, timeline o callbacks afecta a 11 escenarios host.
- La SRAM online sustituye temporalmente el directorio de guardado del core
  (`core.setSaveDirectory`); toda salida debe pasar por `stopNetplay` para
  vaciar el escritor asíncrono, restaurar la SRAM local y cerrar la sesión.
- `netplay-user.conf` es la fuente compartida de username entre apps; el
  `username=` de `netplay.conf` por app es respaldo/migración. El username
  efectivo se normaliza (máx. 24, vacío = `Invitado`).
- Los menús de opciones y rápidos usan `CoreMenuItem` dinámico: no volver a
  asumir índices fijos (`Guardar=1`, `Reiniciar=4`, etc.).
- `libretro_cheat_panel.hpp` llama a `retro_cheat_reset/set` mediante
  `RplCore`; FBNeo/Atari son no-op en el core Libretro. El catálogo está fijado
  a `libretro-database` `2e90a30e...`; MSX convierte `address/value` a MFC.
- El actualizador omite la app en uso (Aroma mantiene su WUHB abierto); no
  cambiar `applyApps`/UI sin conservar esa omisión.
- Los datos de usuario viven siempre en `sd:/retrou/`; no usar `retroarch/`.
  Los cambios de código/scripts requieren autorización explícita previa salvo
  investigación de solo lectura (regla general de `AGENTS.md`).
