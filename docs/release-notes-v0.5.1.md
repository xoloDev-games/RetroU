# RetroU v0.5.1 — errores de nombres de ROMs

Los nombres que no pueden abrirse de forma segura se gestionan como
excepciones con aviso y detalle en el log. N64 comprueba el archivo antes de
ceder los gráficos de biblioteca.

El usuario confirmó en Wii U WUHB/Aroma que Conker latino con tilde se
rechaza con aviso y que la misma ROM con nombre sin caracteres especiales
funciona. Se recomienda usar nombres ASCII, sin tildes, ñ ni emojis,
conservando la extensión. En FBNeo se respetan los nombres oficiales del set.
El issue #1 queda resuelto por esta prueba y el tratamiento de la excepción.

La normalización automática actúa únicamente cuando puede identificar una
ruta segura. Los archivos conflictivos se conservan y se omiten con aviso:
no se sobrescriben juegos ni se añaden sufijos. Sus pruebas generales de
normalización (ROM-3), datos anteriores (ROM-4) y colisiones (ROM-5) siguen
pendientes de hardware; no se declaran aprobadas por la prueba de Conker.

Descomprimir `RetroU-v0.5.1.zip` en la raíz de la SD, combinando `wiiu/` y
`retrou/` y conservando los datos. Incluye siete WUHB, siete RPX, C-BIOS libre
MSX, fuentes correspondientes de nueve motores, licencias y SHA-256. No
incluye juegos ni BIOS originales. RPX se genera, pero REL-4 sigue descartado.

Doce suites locales y la compilación de las siete apps completadas.
[Comportamiento y pruebas pendientes](https://github.com/xoloDev-games/RetroU/blob/main/docs/rom-name-normalization.md).

Hecho con asistencia de IA (OpenAI Codex). Aportaciones propias MIT;
licencias ajenas conservadas, incluidas las condiciones no comerciales de
Snes9x y FBNeo. Se conserva el motor N64 y count_per_op=2.
