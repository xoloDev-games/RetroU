# Licencias de RetroU y sus componentes

El código original del frontend, herramientas y documentación de RetroU se
publica bajo [MIT](LICENSE), por xoloDev y sus colaboradores. Se permite usarlo,
estudiarlo, modificarlo y redistribuirlo, también comercialmente, conservando
el aviso de licencia. Esto solo concede derechos sobre las aportaciones propias.

Los motores y archivos derivados o incorporados de terceros conservan sus
licencias, autores y avisos. La licencia MIT de la raíz no los sustituye.
Los adaptadores de `native/src/n64/` que integran estructuras y servicios de
Our64/Not64, y los parches de ese motor, se distribuyen bajo GPL-2.0-or-later;
se conservan las condiciones específicas de GLideN64 y demás archivos originales.

| Distribución | Componentes principales | Condiciones relevantes |
|---|---|---|
| RetroU Atari 2600 | Stella 2014 / Stella y port Libretro | GPL v2 o posterior; se conserva licenses/Stella2014.txt y fuente correspondiente. Para FreeType/Mbed TLS se eligen sus opciones GPL v2 compatibles, como NES/N64. |
| RetroU NES | FCEUmm/FCE Ultra | GPL v2 o posterior según los archivos; el binario combinado se distribuye conforme a GPL v2 |
| RetroU SNES | Snes9x y su port Libretro | Licencia Snes9x: distribución y uso no comercial; no se concede permiso comercial sobre el motor |
| RetroU GBA | mGBA | MPL 2.0; se entregan las fuentes de los archivos cubiertos y sus modificaciones |
| RetroU MSX | blueMSX / openMSX y port Libretro | Avisos por archivo y licencia GPL v2 para el conjunto; fuentes correspondientes |
| RetroU FBNeo | FinalBurn Neo/Final Burn/MAME y port Libretro | Licencia propia: no comercial, publicar cambios y no solicitar donaciones para trabajo en proyectos que usan su fuente |
| RetroU N64 | RetroCore64, con código derivado de Our64, Not64/Wii64/Mupen64, GLideN64 y miniLZO | GPL v2, conservando las opciones de versiones posteriores donde existan |

Las bibliotecas enlazadas mantienen sus licencias: Libretro API/libretro-common
(MIT según los archivos usados), SDL2/SDL2_image/SDL2_ttf (zlib), WUT (zlib),
CafeGLSL (MIT y avisos de sus dependencias), cxd4 (CC0), curl, zlib, libpng,
libjpeg-turbo, HarfBuzz, Brotli, bzip2 y libwebp (sus respectivas licencias).
FreeType se usa bajo GPL v2 en NES/N64 y bajo FreeType License en SNES/GBA.
Este producto utiliza FreeType, desarrollado por el FreeType Project
(https://freetype.org/). Para Mbed TLS 2.28.8 se elige GPL-2.0-or-later en
NES/N64 y Apache-2.0 en SNES/GBA, según su licencia dual original.
Las fuentes Lato conservan SIL Open Font License 1.1.
La libmocha histórica del prototipo experimental conserva LGPL v3; no se
enlaza en las apps actuales. Sus fuentes se incluyen en el paquete
correspondiente y su archivo compilado no forma parte del árbol actual.

`licenses/` contiene copias de los avisos y textos obtenidos de las versiones
utilizadas. El ZIP del release los acompaña; el ZIP de fuentes contiene el
frontend, las fuentes exactas de los motores usados, sus subcomponentes,
los parches y los scripts de construcción. El SDK precompilado CafeGLSL se
incluye con sus avisos y hash. Las fuentes adicionales de Mbed TLS
y FreeType acompañan ese ZIP. Las versiones del SDK y portlibs se registran
en el manifiesto de construcción; devkitPro/WUT se instala aparte.

Para reconstruir se necesita el ZIP de fuentes completo del mismo release,
no solo el archivo automático «Source code» de GitHub, que omite `.cores/`.
Véase [publicación y compilación](docs/release.md).

Los juegos, BIOS, portadas descargadas, marcas y material de referencia tienen
sus propios titulares. Se incluye exclusivamente C-BIOS 0.23 libre para MSX, con los avisos de sus autores y sus dos condiciones de redistribución en `licenses/C-BIOS.txt` y en cada `cbios.txt`. No se incluyen ROMs comerciales ni BIOS originales de fabricantes. Las portadas
se consultan en los servicios de Libretro y no se relicencian como RetroU.

La aplicación completa no debe describirse como íntegramente MIT ni como
libre de restricciones comerciales: en particular, el motor Snes9x conserva
su condición no comercial. Los avisos originales prevalecen en cada archivo.

La ampliación MSX/FBNeo se detalla en [el inventario de procedencia](docs/expansion-licenses.md). Para MSX se elige GPL v2 en FreeType/Mbed TLS; para FBNeo, FreeType License y Apache-2.0. El paquete local de prueba contiene los textos completos. El código propio MIT no anula las restricciones de FBNeo. LIC-1 registra la revisión documental: no se incorpora una solicitud de apoyo al perfil ni un botón de patrocinio en el repositorio; no se invoca ninguna excepción a la licencia de FBNeo.

## Atari multicore (rama de desarrollo)

a5200 (40c6f2f1) y ProSystem (8a880142), GPL v2; ver licenses/A5200.txt y licenses/ProSystem.txt y fuentes completas en el ZIP. Stella 2014 conserva su licencia existente. Altirra 5200 OS de Avery Lee está integrada por a5200 con permiso de copia/distribución conservando sus avisos, en licenses/Altirra-5200.txt; no es BIOS creada por RetroU ni firmware original Atari. Los helpers MD5 (Solar Designer, dominio público/licencia permisiva de respaldo) y rtime (equipo libretro, MIT) conservan los avisos íntegros en sus fuentes. El prefijado de símbolos modifica solo los archivos estáticos derivados; fuentes y herramienta de transformación se suministran para reproducirlo. Los binarios multicore se distribuyen bajo las condiciones combinadas GPL v2 de sus motores y dependencias compatibles; las aportaciones propias mantienen MIT. No se incorpora BIOS propietaria ni juegos.
