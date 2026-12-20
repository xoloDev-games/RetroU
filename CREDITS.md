# Créditos

## RetroU

Proyecto dirigido y publicado por **xoloDev**. RetroU aporta el frontend Wii U,
la biblioteca, navegación, configuración de mandos, integración de motores,
guardados, descargas y herramientas de empaquetado. El historial conserva las
aportaciones anteriores bajo Joguel96; el diseño visual inicial tomó como referencia
[Joguel96/retroui](https://github.com/Joguel96/retroui).

**Hecho con asistencia de inteligencia artificial:** se utilizó OpenAI Codex
para generar y modificar código, investigar integraciones, diagnosticar fallos,
preparar documentación y ayudar con recursos gráficos. La dirección del proyecto,
las decisiones y las pruebas en una Wii U física corresponden al mantenedor.
La IA no es autora de los motores de terceros ni sustituye sus atribuciones.

## Motores y API

| Proyecto | Autores y contribución |
|---|---|
| [Libretro](https://www.libretro.com/) | Libretro/RetroArch team y colaboradores: API, ports de cores, utilidades libretro-common e infraestructura |
| [FCEUmm](https://github.com/libretro/libretro-fceumm) | CaH4e3, Xodnizel, BERO y demás autores de FCE/FCE Ultra/FCEUmm; port Libretro y colaboradores: motor NES |
| [Snes9x](https://github.com/libretro/snes9x) | Gary Henderson, Jerremy Koot, Snes9x team y autores enumerados en su licencia; Hans-Kristian Arntzen, Daniel De Matteis y colaboradores del port Libretro: motor SNES |
| [blueMSX](https://github.com/libretro/blueMSX-libretro) | Daniel Vik, blueMSX team, autores de componentes openMSX y colaboradores Libretro: MSX, máquinas, medios y teclado virtual; inventario íntegro en license.txt |
| [FBNeo](https://github.com/libretro/FBNeo) | Team FB Neo, Dave/Final Burn, MAMEdev y autores de CPU, sonido y utilidades de src/license.txt: Neo Geo/CD/Pocket y CPS; catálogo de drivers derivado de esa revisión |
| [mGBA](https://github.com/libretro/mgba) | endrift y colaboradores de mGBA/Libretro: motor GBA |
| [Our64](https://github.com/Ch0nbo/Our64) | Ch0nbo y colaboradores: adaptación nativa de N64 a Wii U, integración de CPU, gráficos y AX; fuente del motor extraído y referencia del ciclo de pausa/cierre y controles |
| [Not64](https://github.com/extremscorner/not64) | Extrems y colaboradores, sobre Wii64/Mupen64: CPU y recompilador PowerPC |
| [Wii64](https://github.com/emukidid/Wii64) / [Mupen64](https://github.com/mupen64plus) | Sus equipos y Hacktarux: bases de emulación y componentes heredados; mupen64plus aporta también datos por juego y decodificador JPEG usados por Our64 |
| [GLideN64](https://github.com/gonetz/GLideN64) | Sergey Lipskiy (Gonetz) y colaboradores; Orkin, autores de Glide64, z64, GLideHQ/GLideNHQ y demás créditos de su LICENSE: gráficos N64; backend GX2 de Our64 |
| [CafeGLSL](https://github.com/Exzap/CafeGLSL) | Exzap y colaboradores: compilación de shaders en Wii U, con sus avisos de dependencias |
| [cxd4 RSP](https://github.com/cxd4/rsp) | cxd4 y colaboradores: intérprete RSP |
| [miniLZO](https://www.oberhumer.com/opensource/lzo/) | Markus F. X. J. Oberhumer: compresión |

RetroU N64 enlaza RetroCore64 como su motor nativo. Las fuentes incorporadas
incluyen las adaptaciones procedentes de Our64 y conservan los créditos,
licencias y revisiones de origen.

Los cores NES/SNES/GBA/MSX/FBNeo se compilan desde sus repositorios de fuentes como
bibliotecas estáticas. No se extraen de los RPX del buildbot: esos RPX contienen
RetroArch más un core completo. RetroArch se consultó como referencia técnica;
la interfaz de RetroU es propia. Las utilidades libretro-common y `libretro.h`
realmente incorporadas conservan sus avisos MIT.

## Firmware libre incluido

[C-BIOS](https://cbios.sourceforge.net/) 0.23, de BouKiCHi, Reikan y los demás autores enumerados en `cbios.txt`: reimplementación libre de BIOS MSX, suministrada sin modificar desde la revisión fijada de blueMSX. Se conservan sus avisos completos; no es firmware original de RetroU. El paquete incorpora únicamente las máquinas MSX/MSX2/MSX2+ C-BIOS y sus bases de datos, sin BIOS originales de fabricantes.

## Plataforma, bibliotecas y datos

- [devkitPro](https://devkitpro.org/), [WUT](https://github.com/devkitPro/wut)
  y sus colaboradores: toolchain y API Wii U.
- [SDL](https://www.libsdl.org/) y port Wii U de devkitPro; SDL_image,
  SDL_ttf, FreeType y HarfBuzz: audio, imágenes y texto.
- curl, Mbed TLS, libpng, zlib, bzip2, Brotli, libwebp y libjpeg-turbo:
  red, TLS y formatos de datos. Este software se basa parcialmente en el
  trabajo del Independent JPEG Group y utiliza FreeType Project.
  Portions of this software are copyright © 2025 The FreeType Project
  (https://freetype.org/). All rights reserved.
  This software is based in part on the work of the Independent JPEG Group.
- Łukasz Dziedzic y autores de Lato: tipografía, bajo SIL OFL.
- [libretro-thumbnails](https://github.com/libretro-thumbnails/libretro-thumbnails)
  y [libretro-database](https://github.com/libretro/libretro-database): índices,
  nombres y recursos consultados para portadas y metadata. Las ilustraciones
  originales de los juegos pertenecen a sus respectivos titulares.
- Equipos de [Aroma](https://aroma.foryour.cafe/),
  [Tiramisu](https://tiramisu.foryour.cafe/) y Homebrew Launcher: entornos y carga.

Los autores adicionales y las dependencias vendorizadas se detallan en sus
fuentes y en `licenses/`. Esta lista no reemplaza ni borra esos avisos.

La ampliación 2026-12-01 conserva los avisos de blueMSX, FBNeo y componentes en `licenses/` y las fuentes fijadas en su paquete. La compilación no implica validación hardware; véase [licencias nuevas](docs/expansion-licenses.md). Las ilustraciones MSX/FBNeo se generaron con IA a partir de fotografías aportadas por el usuario de un ordenador Yamaha MSX y un arcade stick F700. Los nombres y marcas representados pertenecen a sus titulares; la composición RetroU y sus exportaciones se generan localmente. Prompts en `assets/generated/prompts.json`.

El paquete libre opcional de máquinas MSX utiliza C-BIOS 0.23, obra de BouKiCHi, Reikan, Maarten ter Huurne, Albert Beevendorp, Patrick van Arkel, Manuel Bilderbeek, Joost Yervante Damad, Jussi Pitkänen y Eric Boon; cada máquina conserva `cbios.txt` con sus avisos y licencia de redistribución. No incluye firmware original de fabricantes.

El catálogo de descargas BIOS consulta [RetroBIOS de Abdess y colaboradores](https://github.com/Abdess/retrobios), con revisión y hashes fijados. Su software/metadata tiene licencia MIT; las BIOS de fabricantes están excluidas de ella y conservan sus derechos originales. Ninguna BIOS original se integra en los paquetes de RetroU.


Atari 2600: motor Stella 2014 (`libretro/stella2014-libretro`, 7d1361e407e63f29e52892655069e5fb4096e691), basado en Stella de Bradford W. Mott, Stephen Anthony y los demás autores indicados en sus fuentes/avisos. Port Libretro y contribuciones de sus mantenedores. Joystick CX40 aportado por el usuario como referencia; ilustración generada con image_gen y procedencia en assets/generated/atari2600-prompts.json. La integración y la interfaz son RetroU; no se atribuye el motor ni el diseño original del mando a RetroU.

Atari multicore: a5200 (alekmaul y colaboradores libretro), basado en Atari800 y su equipo; Altirra 5200 OS de Avery Lee; ProSystem de Greg Stanton, Brian Berlin, Leonis, Greg DeMent y colaboradores libretro. Se conservan créditos y licencias upstream completos. MD5 de Alexander Peslyak (Solar Designer) y utilidades libretro-common. Integración, selector y diagramas nativos de controles de RetroU realizados con asistencia de IA bajo dirección de xoloDev.


Trucos N64: índice de cabeceras, nombres y hashes del catálogo de Project64 y sus colaboradores, revisión `1e78614f1621b683e39633068897a8f65b6473d8` (https://github.com/project64/project64/tree/1e78614f1621b683e39633068897a8f65b6473d8/Config/Cheats). Los archivos se solicitan al usar la descarga; se conservan sus autores y procedencia. Perfiles gráficos de GLideN64 de gonetz y colaboradores, revisión `a04081ad6a966a9413bea63a55f502e0dc98bb18`. Shader CRT e integración de filtros propios de RetroU con asistencia de IA.
