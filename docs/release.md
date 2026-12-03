# Paquete local FB-CAT-1 — v0.2.1-pocket.1

Compilación para probar en hardware la clasificación de Neo Geo/Pocket/CPS por su carpeta raíz. ZIP: `dist/releases/v0.2.1-pocket.1/RetroU-v0.2.1-pocket.1.zip`, acompañado de fuentes, manifiesto y SHA256SUMS. No es un release publicado ni sustituye v0.2.0 en GitHub. Contiene seis pares WUHB/RPX y la misma C-BIOS libre de MSX; no incluye juegos ni BIOS originales.

Para comprobar solo la corrección, actualizar `wiiu/apps/RetroFBNeoU/RetroFBNeoU.wuhb` (Aroma) o `RetroFBNeoU.rpx` (Tiramisu). Conservar ROMs/configuración/partidas. Rutas: `retrou/roms/neogeo/`, `pocket/`, `cps/`; no hacen falta subcarpetas ni renombrar romsets. Archivo incompatible/desconocido se omite con motivo en `retrou/retrou_fbneo.log`. El contenido de ZIP/BIOS sigue verificándose por el core al cargar; esta corrección no suministra el firmware Pocket faltante.

Pruebas pendientes inmediatas: FB-CAT-1 y NEO-3. Seguir la sección FB-CAT-1 de `docs/hardware-validation.md` y registrar Wii U/WUHB o Wii U/RPX por separado. Los OK previos de Cemu no acreditan este binario en hardware. La siguiente sección conserva las instrucciones y el historial del release base.

---

# RetroU v0.2.0 — pre-release

Salida local: `dist/releases/v0.2.0/RetroU-v0.2.0.zip`, acompañada de fuentes, manifiesto y SHA256SUMS. Contiene seis WUHB para Aroma, seis RPX para Homebrew Launcher/Tiramisu y **C-BIOS 0.23 libre integrada de fábrica** con Machines/Databases y avisos. No se suministra una descarga separada de C-BIOS. No contiene juegos ni BIOS originales de fabricantes.

## Instalar en la SD

1. Extraer el ZIP directamente en la raíz de la SD: deben quedar `wiiu/` y `retrou/`, sin carpetas contenedoras Aroma/Tiramisu ni un nivel adicional RetroU.
2. Los WUHB y RPX quedan juntos en `wiiu/apps/<app>/`; usar WUHB con Aroma y RPX con Homebrew Launcher/Tiramisu. Iconos y meta.xml acompañan los RPX.
3. C-BIOS queda instalada en `retrou/config/msx/system/Machines/` y `Databases/`. En MSX usar Automático para cartuchos compatibles.
4. Copiar juegos y BIOS propias siguiendo la [tabla de extensiones y rutas](expansion-usage.md). El ZIP crea carpetas de ROMs vacías, separando las familias FBNeo. Se recomienda instalar las BIOS MSX propias compatibles para juegos que necesiten funciones que C-BIOS no proporciona.
5. Al actualizar, combinar carpetas y conservar configuración, juegos, saves y estados anteriores.

El usuario autorizó rama, merge y tag de liberación bajo **xoloDev-games** el 2026-12-01. La distribución se prepara como **pre-release** en `https://github.com/xoloDev-games/RetroU/releases/tag/v0.2.0`, conservando v0.1.0 como versión estable anterior. Los resultados son Cemu/WUHB de las apps probadas y color FBNeo; siguen pendientes las pruebas FBNeo restantes, descargas AS-10 e instalación/Wii U/RPX de [la suite](hardware-validation.md). LIC-1 documenta avisos/fuentes y ausencia de solicitudes de apoyo en el proyecto. Un tag no acredita validación física.

## Reconstruir el paquete

`python tools/package_release.py --version v0.2.0 --prerelease` (desde el commit limpio del tag; `--local-build` conserva el modo de snapshot sin publicar).

El modo pre-release exige fuentes comiteadas y registra la revisión exacta; el modo local permite una instantánea modificada. Ninguno publica por sí solo ni afirma hardware validado. WUHB/RPX deben coincidir con staging. Se verifican ZIP/CRC y SHA-256. C-BIOS se toma exclusivamente de las tres máquinas libres de la revisión blueMSX fijada, con lista permitida de archivos y avisos completos; también se conserva en el ZIP de fuentes para reconstruir el paquete. Las otras BIOS upstream permanecen excluidas. La herramienta interna `package_msx_cbios.py` prepara archivos, sin generar otro ZIP de instalación.

## Historial: release inicial

# Distribución y reconstrucción

El release inicial es `v0.1.0`. Lo publica xoloDev; sus archivos incluyen:

- `RetroU-v0.1.0.zip`: cuatro WUHB, cuatro RPX, metadatos de Homebrew Launcher,
  guía de instalación, créditos y licencias.
- `RetroU-v0.1.0-sources.zip`: fuentes de RetroU y de los cuatro motores
  utilizados, sus modificaciones, parches y bibliotecas cubiertas por copyleft.
- `SHA256SUMS.txt`: sumas de integridad de ambos ZIP.

## Instalación

Extraer **solo la carpeta del entorno elegido**, copiando su carpeta `wiiu`
a la raíz de una SD FAT32. No copiar `Aroma` o `Tiramisu` literalmente a la SD.

- **Aroma:** usar `Aroma/wiiu/apps/`. Iniciar las WUHB desde el menú Wii U.
- **Tiramisu:** usar `Tiramisu/wiiu/apps/`. Iniciar los RPX desde Homebrew
  Launcher; cada app acompaña `meta.xml` e `icon.png`.

Los RPX se generan de los mismos targets que las WUHB y contienen sus motores
enlazados; no son cores para cargar desde otra app. Aroma ha sido probado por
el mantenedor. **Los cuatro RPX en Tiramisu también fueron confirmados por
el usuario en Wii U el 2026-11-23 (REL-2)**: arranque, ROM, controles, audio,
HOME, guardados y cierre. La ronda final de las cuatro WUHB está confirmada
en la misma fecha (DOC-2).

Crear estas rutas y copiar allí los juegos propios:

```text
sd:/retrou/roms/nes/     .nes
sd:/retrou/roms/snes/    .sfc / .smc
sd:/retrou/roms/gba/     .gba
sd:/retrou/roms/n64/     .z64 / .n64 / .v64
```

La app crea las carpetas de configuración y guardados bajo `sd:/retrou/`.
Al actualizar, conservar esa carpeta. No se incluyen juegos ni BIOS.
HOME durante una partida abre RetroU; en biblioteca/Ajustes abre HOME de Wii U.

## Reconstrucción

Instalar devkitPro/devkitPPC, WUT y los portlibs Wii U/PowerPC indicados en
`build-manifest.json` dentro del paquete. Con MSYS2/bash:

```sh
bash native/cores/build-static-cores.sh
bash native/cores/build-n64-engine.sh
/opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --target stage_wuhb stage_n64 -j4
python tools/package_release.py --version v0.1.0
```

El ZIP completo de fuentes incluye `.cores/` sin los motores compilados.
Incluye aparte el SDK precompilado de CafeGLSL que se enlazó, con sus cabeceras
y licencias, para conservar exactamente esa dependencia de shaders.
Our64 se incluye con marcador de su revisión adaptada. Al clonar RetroU de
GitHub, el script obtiene la revisión pública `2670a4c` de Our64 y aplica
`native/cores/our64-retrou.patch`, que reproduce el snapshot local `d3c56db`.
Los parches gráficos y AX adicionales se aplican durante el build del motor.
Los cores Libretro se fijan a las revisiones del manifiesto. CafeGLSL se obtiene
con el descargador y la verificación SHA-256 heredados de Our64.

`tools/package_release.py` verifica los ocho ejecutables, crea los dos ZIP,
registra revisiones, hashes y versiones de portlibs y comprueba su contenido.
El empaquetado de fuentes parte de un commit limpio de RetroU y conserva los
archivos cubiertos por licencias ajenas. Los binarios nunca se comitean.
El empaquetador utiliza Python 3 y Pillow (también usado por las herramientas
gráficas del proyecto); genera iconos de Homebrew Launcher de 128×48 píxeles.

Las fuentes auxiliares de Mbed TLS y FreeType se guardan en
`native/build/release-dependencies/` antes de empaquetar. El manifiesto registra
su procedencia y hash. Las licencias completas acompañan ambos formatos.
Para reutilizar código o redistribuir binarios consultar [LICENSES.md](../LICENSES.md).
El paquete de fuentes conserva también libmocha `50fefdf` por el prototipo
histórico, aunque no se enlace en ninguna de las apps del release.

## Correcciones locales v0.2.1-fbneo.1

Seis WUHB y seis RPX con C-BIOS MSX de fábrica en el mismo ZIP. No incluye juegos ni BIOS originales. Pocket reconoce ZIP descriptivos por tamaño/CRC y conserva rutas de ajustes/guardados; los faltantes vuelven a la biblioteca con diagnóstico. FBNeo pasa a 48 kHz automático y remuestreo de deriva de reloj; reiniciar la app para aplicarlo. Ver `docs/fbneo-romsets.md` para las BIOS Pocket exactas, romsets CPS-2 y placas arcade no incluidas. Compilación local y pruebas host; no constituye validación de hardware ni nueva publicación GitHub.

## Paquete local v0.2.1-bios.1

Incluye seis WUHB/RPX, C-BIOS MSX y docs/hardware-suite-v0.2.1.md con la suite completa actual (45 pruebas físicas y LIC-1 documental). FBNeo añade comprobación/descarga BIOS al arrancar y desde Assets; ver docs/fbneo-romsets.md. Las descargas se validan por SHA-256 y CRC de contenido y se instalan en la SD del usuario; no se incluyen BIOS originales en este ZIP ni en fuentes. Pruebas host/build no sustituyen resultados Wii U. PS1/Dreamcast siguen fuera de esta compilación.
