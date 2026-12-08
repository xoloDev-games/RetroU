# RetroU64 · Compatibilidad gráfica, vídeo y trucos

Base: RetroU v0.6.0. Mantener cada bloque en un commit y una prueba de Wii U/Aroma identificables.

## Compatibilidad gráfica

- Incluir los perfiles de GLideN64 de una revisión fijada. Conservar las excepciones locales y evaluar ajustes de Wii U por juego.
- Usar la cola de Assets para actualizar perfiles en biblioteca. Validar tamaño, formato y revisión antes de reemplazar la caché. Conservar el último archivo válido y los ajustes propios si falla la descarga.
- Probar en Banjo-Kazooie la transición con piezas visibles y en Mario Kart 64 las pantallas con uniones de texturas. Comparar calidad y fluidez con v0.6.0 antes de extender los cambios a más juegos.

Fuente: [perfiles de GLideN64](https://github.com/gonetz/GLideN64/blob/master/ini/GLideN64.custom.ini).

## Vídeo

- Exponer resolución interna hasta 1080p, filtro de escalado y antialiasing en Ajustes → Vídeo de la biblioteca. Conservar el comportamiento actual como referencia.
- Validar TV y GamePad, aspecto, texto y 2D, transiciones de HOME y consumo de memoria. Comparar fluidez de GoldenEye y efectos de Banjo y Mario Kart al subir resolución o activar un filtro.

## Trucos

- Indexar los archivos `.cht` de N64 de Libretro Database por título canónico, región y revisión confirmada por checksum de la ROM. Mantener atribución y licencia CC BY-SA 4.0 de los datos, revisar excepciones y rechazar coincidencias ambiguas.
- Descargar en biblioteca mediante la cola de Assets y guardar los archivos en caché. Conservar la importación local desde SD.
- Implementar códigos compatibles GameShark en el hilo de emulación y exponer HOME → Trucos. La descarga prepara los códigos. La activación será manual o al inicio por selección explícita guardada por ROM. Comprobar desactivación, salida y reapertura, revisión incorrecta y estados.
- Evaluar Project64 como segunda fuente para revisiones que falten, verificando su formato, procedencia y licencia.

Fuentes: [Libretro Database](https://github.com/libretro/libretro-database), [formatos de trucos de RetroArch](https://docs.libretro.com/guides/cheat-codes/) y [catálogo de Project64](https://github.com/project64/project64/tree/develop/Config/Cheats).
