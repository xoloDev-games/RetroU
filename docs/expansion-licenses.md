# Procedencia y licencias de la ampliación MSX/FBNeo

Revisión local: 2026-12-01. No cambia las licencias de los motores ni concede derechos sobre juegos, BIOS o imágenes. El código nuevo propio conserva MIT. Las fuentes completas y avisos de las revisiones siguientes acompañan el paquete de distribución y su pre-release.

| Motor | Fuente exacta | Licencias y avisos |
|---|---|---|
| blueMSX Libretro | `libretro/blueMSX-libretro@75de53a3c851e1e951f09add6b59314cdf06b46b` | `license.txt` detalla archivos blueMSX bajo licencia permisiva y componentes openMSX GPL; conservar cada cabecera. La distribución combinada se trata conforme a GPL v2, con fuente correspondiente. |
| FBNeo Libretro | `libretro/FBNeo@20acf9f515c7e3f6efa48c10b5dd5b180db709af` | `src/license.txt`: condiciones FBNeo y Final Burn, avisos de MAME y componentes. No es MIT ni una licencia comercial irrestricta. |
| Not64/Our64 | Revisión y parches existentes, sin sustituir motor | Rumble usa la API original de Paks y el puente de mandos RetroU; los adaptadores mantienen GPL v2 o posterior según sus cabeceras. |

## FBNeo y apoyo económico (LIC-1)

Su licencia prohíbe solicitar donaciones para apoyar trabajo en cualquier proyecto que use su fuente, además de prohibir vender, alquilar u obtener beneficio monetario del motor. Exige publicar cambios y reproducir el texto completo. Se conserva literalmente en `licenses/FBNeo.txt`; no se relaja al enlazarlo con el frontend MIT.

Por instrucción del usuario se retira `.github/FUNDING.yml` del proyecto. El perfil personal no se modifica. RetroU no incorpora la frase de apoyo al perfil ni otra solicitud de donaciones, enlaces de patrocinio o una excepción a las condiciones de FBNeo. La revisión documental LIC-1 comprueba la ausencia de estas solicitudes en README/interfaz, los avisos completos, las revisiones fijadas y las fuentes correspondientes. La publicación autorizada se prepara como pre-release bajo `xoloDev-games/RetroU`, con las pruebas pendientes visibles; no se afirma que los motores sean MIT ni que exista permiso comercial. No se contactó a terceros ni se solicitó una excepción.

## Componentes transitivos revisados

- blueMSX: inventario original completo en `licenses/blueMSX-components.txt`; conservar source headers de openMSX, emu2413, emu2149, emu8950, emu76489, SN76489, Z80, unzip/minizip/zlib y otros componentes enumerados allí. No se relicencian como frontend.
- FBNeo: CPU/sonido heredados de MAME, Musashi, Final Burn, SMS Plus, LZMA/7-Zip, zlib, dr_libs, libchdr, ugui, filtros y demás autores enumerados en `src/license.txt`. Los avisos adicionales localizados se copian en `licenses/FBNeo-components/` y `licenses/FBNeo-libretro/`; todos los demás avisos por archivo permanecen en el ZIP de fuentes.
- Se reutilizan Libretro API/common, SDL2, WUT, curl y portlibs existentes. Para MSX se eligen las variantes GPL v2 de FreeType/Mbed TLS; para FBNeo se conservan FreeType License/Apache-2.0 y sus avisos. El manifiesto registra las versiones instaladas; fuentes adicionales de FreeType/Mbed TLS y SDK CafeGLSL siguen acompañando el paquete correspondiente.
- Las bibliotecas estáticas nuevas se compilan sin editar fuentes upstream. La regla de archivado por response file para Windows y la extracción de títulos son herramientas RetroU. El catálogo se deriva de drivers FBNeo y se distribuye con la misma atribución y restricciones que esos datos; no contiene ROMs.

El archivo de fuentes excluye binarios compilados, juegos y BIOS originales de fabricantes, incluso los presentes en upstream. La única excepción de firmware es C-BIOS 0.23 libre: se incluyen las nueve ROM de sus tres máquinas, sus definiciones y Databases en el ZIP de instalación, junto con los avisos de C-BIOS/blueMSX; las ROM C-BIOS se conservan también en fuentes para reproducir el paquete. La lista permitida impide incorporar otras máquinas originales. Los archivos de código/configuración conservan sus avisos; no se descarga firmware durante la compilación.

Referencias primarias: [blueMSX](https://github.com/libretro/blueMSX-libretro/tree/75de53a3c851e1e951f09add6b59314cdf06b46b), [FBNeo](https://github.com/libretro/FBNeo/tree/20acf9f515c7e3f6efa48c10b5dd5b180db709af), [licencia completa FBNeo](https://github.com/libretro/FBNeo/blob/20acf9f515c7e3f6efa48c10b5dd5b180db709af/src/license.txt), [guía MSX](https://docs.libretro.com/library/bluemsx/), [guía FBNeo](https://docs.libretro.com/library/fbneo/).

BIOS-4, v0.2.2-fixes.1: el catálogo MSX de RetroBIOS está fijado a f51802ab31570675f8a5fd1d846b79d869538075. Contiene URLs, hashes y las cuatro configuraciones de máquina procedentes de `libretro/blueMSX-libretro` 75de53a3 (`system/bluemsx/Machines`), que conservan la licencia de ese componente; no son una cesión de derechos sobre las BIOS. Se reutilizan las bases del mismo blueMSX. Los bytes de firmware original solo se solicitan desde la app a la SD del usuario, nunca se incluyen en binarios/ZIP/fuentes. La licencia MIT del repositorio RetroBIOS cubre sus scripts/metadatos, no convierte firmware de terceros en MIT. C-BIOS libre continúa como única excepción de firmware redistribuida por RetroU.
