# RetroU v0.5.2 — Pocket sin comprimir

RetroU FBNeo acepta cartuchos `.ngp` y `.ngc` directamente en
`sd:/retrou/roms/pocket/`, incluidas sus subcarpetas. Identifica el juego por
tamaño y CRC32 del catálogo de la revisión integrada, incluso con nombre
descriptivo. La extensión no decide si es Pocket monocromo o Color.

FBNeo mantiene su requisito de archivo empaquetado: RetroU crea el ZIP
temporal necesario, sin modificar el cartucho original ni el core. La ruta
original sigue identificando favoritos, opciones y partidas. Los cartuchos
desconocidos o mal colocados se omiten con aviso y detalle en el log.

**Sonic Pocket Adventure .ngc carga correctamente en Cemu y Wii U WUHB/Aroma**,
confirmado por el usuario el 2026-12-06. Trece suites locales y la compilación
de las siete apps completadas. No se infiere una prueba prolongada de juego.

Pendientes de hardware: Pocket monocromo y variantes de ubicación (resto de
FB-NGP-01), guardados/BIOS/temporales (FB-NGP-02) y regresión de ejecución
ZIP/7z/Neo Geo/CPS (FB-NGP-03). ROM-3/4/5 conservan su estado separado.
[Suite y resultado](https://github.com/xoloDev-games/RetroU/blob/main/docs/pocket-raw-validation.md).

Descomprimir `RetroU-v0.5.2.zip` en la raíz de la SD, combinando `wiiu/` y
`retrou/` y conservando tus datos. Incluye siete WUHB y siete RPX, C-BIOS libre
de MSX, fuentes correspondientes de nueve motores, licencias y SHA-256.
Sin juegos ni BIOS originales. RPX se genera; REL-4 sigue descartado.

Hecho con asistencia de IA (OpenAI Codex). Aportaciones propias MIT;
componentes ajenos conservan sus licencias, incluidas las restricciones
no comerciales de Snes9x y FBNeo. No cambia el motor N64.
