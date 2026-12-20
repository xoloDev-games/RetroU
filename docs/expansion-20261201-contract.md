# Contrato MSX / FBNeo — 2026-12-01

Implementación autorizada por el usuario el 2026-12-01. Seis aplicaciones nativas: NES, SNES, GBA, N64, MSX y FBNeo. MSX enlaza blueMSX; FBNeo reúne Neo Geo AES/MVS/CD, Pocket/Color y CPS-1/2/3. No se añaden Geolith, RACE, MAME, RetroArch ni un loader de motores dinámicos.

## Contenido e identidad

MSX lee `sd:/retrou/roms/msx/`. FBNeo fusiona `neogeo/`, `pocket/` y `cps/` bajo `sd:/retrou/roms/`, incluyendo subcarpetas. El archivo conserva su nombre real: títulos visibles, driver y catálogo son metadatos separados. El motor valida su romset; Pocket necesita archivos empaquetados según su DAT. BIOS y pistas referenciadas por CUE/M3U no son juegos independientes.

`RomEntry` conserva path/title/favorite y añade platform/driver. La selección explícita de subsistema `ngp` o `neocd` evita cambiar los nombres de las carpetas. La detección por DAT distingue CPS1/2/3 y Pocket/Color cuando el driver lo permite. Un nombre desconocido no se adivina como compatible.

## Configuración

`RomSettings` es un almacén versionado de pares clave/valor, independiente de SDL/GX2, con `load(path)`, `save(path)`, `get(key, fallback)`, `set(key,value)` y `reset()`. Escribe solo excepciones. `romOptionsPath(root, app, romPath)` usa FNV-1a de la ruta canónica, app y motor estático; la plataforma pertenece a la ruta real. Datos en `sd:/retrou/config/<app>/rom-options/`. Nunca borra `rom-maps/`, SRAM o estados.

Resolución: valores generales -> preset de máquina de la ROM -> excepciones explícitas. CoreOptions mantiene definiciones y defaults del core separados de los valores generales y las excepciones. Admite registro Libretro v0/v1/v2, validación, valores de cadena estables y notificación de cambios. No inventa opciones ausentes. Opciones de máquina/mapper y demás opciones que exijan reinicio se aplican al siguiente arranque o mediante Reiniciar y aplicar.

Este juego existe en las seis apps. Plus desde biblioteca conserva ajustes generales y añade esta sección con el título seleccionado. HOME durante partida abre el menú rápido; su acceso de configuración está limitado a la ROM activa. Tema, vista, salida TV/GamePad y frecuencia/búfer de audio son de la aplicación. Al cerrar la ROM se restaura la base. El editor de mapas existente conserva su formato y sus datos.

## Runtime

RplCore conserva la API existente y agrega acceso a CoreOptions, sistema/BIOS configurable, subsistemas, cambio de discos y teclado. `loadGame` respeta need_fullpath; la carga especial utiliza la información de subsistemas del motor, sin CLI RetroArch. Un motor activo. Los fallos de carga liberan buffers/contexto y vuelven a biblioteca. El input se bloquea en menú/teclado y se liberan teclas al cerrar. El audio usa la información AV del core y el remuestreo existente.

Hasta cuatro puertos físicos: uno GBA/Pocket, dos NES/SNES/MSX y según juego FBNeo hasta cuatro; N64 conserva sus cuatro puertos. Start y moneda son acciones del juego; HOME pertenece al frontend. Usar las descripciones de entrada del motor, sin suponer seis botones en todos los juegos CPS.

## Sistemas y medios

Categorías FBNeo: Todos/Neo Geo/Pocket/CPS, circulares. ZL/ZR cambia sistema en las tres vistas y L/R también en Cards; Lista/Carrusel conserva L/R para letras. La barra permite D-pad/touch. Cambiar sistema reinicia selección y letra a All, conservando vista. No confundir L/ZL o R/ZR en mandos externos.

BIOS: `retrou/config/msx/system/{Machines,Databases}` y `retrou/config/fbneo/system/fbneo/`. El padre `system/` se entrega al core. CUE/M3U conserva rutas relativas al archivo. CHD solo se anuncia si la biblioteca compilada lo expone. Teclado MSX: usar el OSK del core cuando cubra el flujo, con atajo visible y sin dos teclados simultáneos; perfiles adicionales solo con códigos RETROK compatibles.

## Rumble, validación y publicación

N64 conserva su sesión/hilos y propiedad de GX2. Preferencia de vibración por puerto con herencia por ROM, independiente de la orden del juego y compatible con el accesorio emulado. Detener motores al pausar, desconectar, reasignar o cerrar. No destruir Mem Pak ni sus datos.

Pruebas locales: compilación de seis WUHB/RPX, persistencia/herencia, fixtures de medios y manifiesto de hashes. Pruebas de consola solo las realiza el usuario con la suite de docs/hardware-validation.md. No operar Cemu. No publicar el release nuevo antes de hardware y de resolver LIC-1. No modificar perfiles personales ni contactar autores.
