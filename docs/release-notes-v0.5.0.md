# RetroU v0.5.0 — FBNeo arcade y vídeo N64

RetroU FBNeo incorpora otras placas arcade del motor, además de Neo Geo,
Pocket/Color y CPS-1/2/3. Los juegos arcade adicionales van en
`sd:/retrou/roms/neogeo/`; Pocket conserva `roms/pocket/` y CPS `roms/cps/`.
La categoría aparece como «Neo Geo / Arcade», con la identidad de cada juego.

- Stick L con diagonales y entrada analógica FBNeo que respeta los mapas.
- Cadencia de ejecución según el core, información de ocupación/latencia de
  audio y mejoras para evitar desfase y cortes periódicos. Medición de frames
  completos y presentación; registros de partida volcados al pausar/salir.
- Toast de siete segundos para los juegos omitidos. Cada omisión deja ruta y
  motivo en `sd:/retrou/retrou_fbneo.log`; puede sugerir un nombre canónico
  cuando el conjunto tamaño/CRC coincide de forma única, sin renombrar archivos.
- Prioridad correcta de Pocket cuando el nombre también existe en arcade.
- Documentación de hacks registrados, paquetes, ROMsets y patched/IPS/RomData.
- N64 aplica los ajustes Original/4:3/16:9 y Ajustar/Entero/Estirar al vídeo
  real, con presentación centrada independiente para TV y GamePad.

El usuario confirmó todas las pruebas pendientes el 2026-12-05 en continuidad
con Wii U y WUHB/Aroma. Se conserva la validación anterior de las siete apps y
Atari multicore 2600/5200/7800. RPX se incluye para Homebrew Launcher/Tiramisu;
sus pruebas físicas fueron descartadas y no se declaran aprobadas. La
confirmación general no establece juegos, duraciones ni FPS individuales.

Descomprimir `RetroU-v0.5.0.zip` en la raíz de la SD, combinando `wiiu/` y
`retrou/` y conservando datos y BIOS propias. Incluye siete WUHB, siete RPX,
C-BIOS libre de MSX, avisos, guías, fuentes correspondientes de nueve motores,
manifiesto y SHA-256. Altirra 5200 OS libre sigue integrada en su core. No
incluye juegos ni BIOS originales de fabricantes.

Publicado bajo xoloDev-games, con asistencia de IA (OpenAI Codex). Las
aportaciones propias usan MIT y se conservan las licencias de terceros,
incluidas las condiciones no comerciales de Snes9x y FBNeo. No incorpora
RetroArch como frontend ni añade netplay o emuladores SEGA.
