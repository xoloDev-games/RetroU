# RetroU v0.5.1-rc.1 — nombres de ROMs y diagnóstico N64

Pre-release de prueba bajo xoloDev-games. La versión estable sigue siendo
v0.5.0; esta ronda requiere validación en Wii U con WUHB/Aroma.

- Normalización automática de nombres con tildes y ñ en las siete apps.
- Si el destino ya existe, conserva el canónico y omite el candidato. Si dos
  candidatos convergen, deja ambos intactos y los omite. Un toast pide corregir
  los nombres manualmente y el log detalla cada caso. Sin sufijos ni sobrescrituras.
- Registro de cambios, conservación de favoritos y recuperación conservadora
  de mapas, opciones, SRAM, estados, miniaturas, portadas y fondos anteriores.
- N64 valida el archivo antes de liberar los gráficos de biblioteca y registra
  errores de ruta con errno.

Los logs del Conker latino muestran tres intentos con `mal d_a` aunque el
archivo se llama `mal día`. Los intentos terminan en validación del archivo,
antes de iniciar la emulación. Se recomienda evitar caracteres especiales en
los nombres. Este diagnóstico no garantiza que el romhack sea compatible una
vez que llegue a ejecutarse: esa prueba permanece abierta como N64-21.

Descomprimir `RetroU-v0.5.1-rc.1.zip` en la raíz de la SD, combinando `wiiu/`
y `retrou/` y conservando los datos. Incluye siete WUHB y siete RPX, C-BIOS
libre de MSX, fuentes correspondientes de nueve motores, licencias y hashes.
RPX se genera sin afirmar validación física; no hay juegos ni BIOS originales.

Pruebas pendientes: **ROM-3, ROM-4, ROM-5 y N64-21**. Detalle en
[la suite](https://github.com/xoloDev-games/RetroU/blob/codex/unicode-rom-paths/docs/rom-name-normalization.md).

Desarrollado con asistencia de IA (OpenAI Codex). Aportaciones propias MIT;
licencias ajenas conservadas, incluidas las condiciones no comerciales de
Snes9x y FBNeo. No cambia count_per_op ni sustituye el motor N64.
