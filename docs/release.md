# Paquete experimental Atari 2600 — v0.3.0-atari.1

Este paquete local añade RetroU Atari 2600 a las seis apps de v0.2.2 e incluye siete pares WUHB/RPX, fuentes correspondientes, C-BIOS libre MSX, avisos y hashes. No es un release publicado; la validación física Atari y la regresión de las siete apps están pendientes. No contiene juegos ni BIOS originales.

Descomprimir directamente en la raíz de la SD, combinando `wiiu/` y `retrou/` y conservando juegos, ajustes y partidas. ROMs Atari sin comprimir: `sd:/retrou/roms/atari2600/`, extensiones `.a26`, `.bin`, `.mvc`. Cartuchos habituales sin BIOS externa. WUHB/Aroma o RPX/Tiramisu en `wiiu/apps/RetroAtari2600U/`; detalles en `docs/atari2600-usage.md` y pruebas ATARI-1..8/REG-ATARI en `docs/atari2600-validation.md`.

Reconstrucción: `bash native/cores/build-static-cores.sh atari2600`, configurar CMake WUT y `cmake --build native/build --target stage_apps -j4`; empaquetar desde commit limpio con `python tools/package_release.py --version v0.3.0-atari.1 --local-build`. El historial inferior corresponde a v0.2.2 y no acredita Atari.

---

# RetroU v0.2.2 — instalación y reconstrucción

Distribución oficial: https://github.com/xoloDev-games/RetroU/releases/tag/v0.2.2, publicada por xoloDev-games. Incluye seis apps independientes: NES, SNES, GBA, N64, MSX y FBNeo. Desarrollado con asistencia de IA (OpenAI Codex); autores y condiciones de los motores en CREDITS.md y LICENSES.md.

## Archivos

- `RetroU-v0.2.2.zip`: seis WUHB y seis RPX, iconos/metadatos, C-BIOS 0.23 libre integrada, licencias y guías.
- `RetroU-v0.2.2-sources.zip`: fuentes correspondientes de RetroU, los seis motores y dependencias/avisos necesarios para reconstruir.
- `SHA256SUMS.txt`: integridad de ambos ZIP; `build-manifest.json`: revisión, hashes, herramientas y componentes.

No se incluyen juegos ni BIOS originales de fabricantes. C-BIOS es de sus autores originales y no una BIOS creada por RetroU. Su inclusión no exige un ZIP adicional.

## Instalar o actualizar

1. Descomprimir `RetroU-v0.2.2.zip` y copiar su contenido directamente a la raíz de la SD. Deben quedar `wiiu/` y `retrou/`, sin otra carpeta contenedora.
2. Combinar carpetas conservando las ROMs, configuración y partidas existentes. Al actualizar, respetar las BIOS propias instaladas y los avisos de reemplazo del sistema de archivos.
3. Con Aroma, ejecutar los WUHB desde el menú Wii U. Con Tiramisu/Homebrew Launcher, ejecutar los RPX; ambos formatos están juntos en `wiiu/apps/<app>/`.
4. Copiar juegos propios a las rutas siguientes; la app crea configuración y guardados bajo `sd:/retrou/`.

| App | ROMs bajo `sd:/retrou/roms/` | Formatos |
|---|---|---|
| NES/FDS | `nes/` | `.nes`, `.unf`, `.fds` (FDS requiere BIOS) |
| SNES | `snes/` | `.sfc`, `.smc`, `.fig` |
| GBA/GB/Color | `gba/` | `.gba`, `.gb`, `.gbc` |
| N64 | `n64/` | `.z64`, `.n64`, `.v64` |
| MSX1/2/2+/turboR | `msx/` | `.rom`, `.ri`, `.mx1`, `.mx2`, `.dsk`, `.cas`, `.m3u` |
| Neo Geo AES/MVS | `neogeo/` o `neogeo/aes-mvs/` | `.zip`, `.7z` |
| Neo Geo CD/CDZ | `neogeo/` o `neogeo/cd/` | `.cue`, `.ccd`, `.chd`, `.m3u` y pistas necesarias |
| Pocket/Color | `pocket/`, opcionalmente `mono/` o `color/` | `.zip`, `.7z` compatibles con el romset FBNeo |
| CPS-1/2/3 | `cps/`, opcionalmente `cps1/`, `cps2/`, `cps3/` | `.zip`, `.7z` compatibles con el romset FBNeo |

Extraer ZIP/7z antes de copiar contenido de MSX y de las otras apps que no son FBNeo. En FBNeo conservar los nombres de los romsets y sus dependencias padre; una clave o ROM requerida ausente no se corrige cambiando de extensión. La detección se limita a las familias integradas.

## BIOS de MSX y FBNeo

C-BIOS libre viene instalada en `sd:/retrou/config/msx/system/Machines/` y `Databases/`: usar Automático para cartuchos compatibles. C-BIOS no proporciona BASIC ni firmware de disco/cinta/turboR.

Se recomiendan BIOS propias compatibles para esos casos: definiciones de máquina en `sd:/retrou/config/msx/system/Machines/<máquina>/config.ini`, firmware en sus rutas referenciadas, normalmente `Machines/Shared Roms/`, y bases de datos en `Databases/`. No basta con una BIOS suelta sin definición compatible.

FBNeo usa `sd:/retrou/config/fbneo/system/fbneo/`: `neogeo.zip`, `neocdz.zip` y `ngp.zip` según la familia utilizada. MSX/FBNeo ofrecen comprobación y descarga automática/manual desde Assets, verificación de integridad, cancelación y respaldos. Las BIOS originales se instalan en la SD del usuario; no están en los ZIP del release.

Detalle: [guía de uso](docs/expansion-usage.md) y [romsets FBNeo](docs/fbneo-romsets.md) dentro del ZIP; en el repositorio están en esta misma carpeta.

## Validación

El usuario confirmó las seis apps y las mejoras pendientes de estados en Wii U física con WUHB/Aroma el 2026-12-02. **REL-4: RPX/Tiramisu continúa pendiente de confirmación para esta ronda**, aunque se compila y se incluye. La validación de cuatro RPX de v0.1.0 no sustituye esa prueba. Registro vigente: `docs/hardware-release-v0.2.2.md`; las suites anteriores incluidas conservan los casos históricos.

Nueve suites host verificadas y seis pares WUHB/RPX compilados. No se incluyen netplay, PS1, SEGA, Saturn ni Dreamcast.

## Reconstrucción

Instalar devkitPro/devkitPPC, WUT y los portlibs indicados en `build-manifest.json`. Python 3 y Pillow se usan para empaquetado y recursos gráficos. Desde MSYS2/bash, en la raíz de las fuentes:

```sh
bash native/cores/build-static-cores.sh
bash native/cores/build-static-cores.sh msx fbneo
bash native/cores/build-n64-engine.sh
/opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --target stage_apps -j4
python tools/package_release.py --version v0.2.2 --stable
```

El empaquetador exige fuentes comiteadas y registra la revisión exacta; `--local-build` permite snapshots de desarrollo y `--prerelease` genera paquetes de prueba. Ningún modo publica por sí mismo. Se comprueba que los doce ejecutables coincidan con staging, las revisiones y fuentes de motores, los ZIP y SHA-256. Los binarios compilados no se comitean.

El ZIP de fuentes conserva los motores en `.cores/` sin juegos/BIOS originales ni archivos compilados; C-BIOS usa una lista permitida de nueve ROMs libres. Incluye las fuentes auxiliares de FreeType/Mbed TLS y el SDK CafeGLSL exacto con cabeceras/avisos para la dependencia de shaders. Revisiones y hashes se registran en el manifiesto. Our64 se reconstruye desde su revisión pública fijada y los parches RetroU, sin introducir su interfaz histórica.

Las aportaciones propias son MIT. Los motores y componentes ajenos mantienen sus licencias y restricciones, incluidas las de Snes9x y FBNeo; el conjunto no concede permiso comercial irrestricto. Consultar LICENSES.md y las licencias completas antes de redistribuir.
