# Siete apps — v0.10.1

v0.10.1: el actualizador omite la aplicación desde la que se ejecuta (Aroma
mantiene en uso su archivo) y actualiza el resto; la UI la marca «en uso, se
omite» y avisa. Así se actualiza lo demás desde una app y esa desde otra.

### Trucos Libretro (2026-12-21)

`libretro_cheat_panel.hpp` y `libretro_cheat_catalog.hpp` añaden el panel de
trucos a NES/SNES/GBA/MSX (también GB/GBC en la app GBA): descarga `.cht` de
libretro-database en una revisión fijada, selección, activación en caliente y
modo automático por ROM. FBNeo y Atari indican que su core no implementa
`retro_cheat_set`. Guía: `../docs/libretro-cheats.md`.

### v0.10.0

v0.10.0: volumen del juego hasta 180 % (satura a int16 y avisa del recorte),
versión visible abajo a la derecha en Ajustes, búsqueda sin mayúsculas/tildes/
signos en todas las apps, alias de metadata y preferencia regional ampliada
para portadas, X confirma el orden de mandos y B lo cancela, e ilustraciones
por tipo de mando en Controles. El actualizador corrige el falso «ZIP
corrupto» y el timeout de descarga, y ofrece actualizar todo (ZIP o archivo
por archivo) o elegir aplicaciones, incluidas las no instaladas. Los releases
publican los 14 WUHB/RPX individuales. Guías: `../docs/updater.md`,
`../docs/hardware-release-v0.10.0.md` y `../docs/v0.8.x-validation.md`.

# Siete apps — v0.9.0 (histórico)

v0.9.0: el menú rápido ofrece «Reiniciar» antes de «Salir del juego» en las
siete apps (libretro recarga la ROM; N64 detiene y relanza el motor). Ajustes →
SISTEMA comprueba, descarga e instala releases estables con SHA-256 e
instalación transaccional reparada al arrancar. RetroU GBA ejecuta `.gb` y
`.gbc` con portadas y datos propios. La SRAM de GBA fija su carpeta en cada
carga. El rendimiento se mide en RAM y `mgba_idle_optimization` arranca en
«Detect and Remove». Guías: `../docs/updater.md`, `../docs/gba-gb.md` y
`../docs/v0.8.x-validation.md`.

# Siete apps — v0.5.2 (histórico)

v0.5.2: Pocket `.ngp`/`.ngc` solo en `roms/pocket/` identifica
tamaño/CRC completo contra el catálogo. El adaptador prepara un ZIP almacenado
para FBNeo en pocket-cache, manteniendo ruta original y limpieza existente.
Sin cambios al core ni dependencias nuevas. [Suite pendiente Wii U](../docs/pocket-raw-validation.md).
Trece suites host verifican también el ZIP mediante zipfile de Python, su CRC
y la igualdad de los bytes. El usuario confirmó la carga de Sonic en Cemu y Wii U WUHB/Aroma el 2026-12-06.
No se infieren pruebas de guardados/BIOS/temporales ni regresión de ejecución.

Rama `codex/unicode-rom-paths`: `rom_paths.cpp` recupera nombres FAT16/32 para
el escáner, usa alias SFN/rutas comprobadas y operaciones SDK para normalizar.
`rom_name_policy.hpp` separa la política de colisiones; no sobrescribe ROMs ni
añade sufijos. Diario previo y reconciliación al reiniciar, compatibilidad de
referencias y migración conservadora de datos. N64 valida antes de ceder GX2.
En Wii U WUHB/Aroma se confirmó el rechazo con aviso de Conker con tilde y
la ejecución de la misma ROM con nombre ASCII (N64-21). No se ha confirmado
la normalización automática general ni la migración/colisiones en hardware.
Doce suites host incluyen FAT16/FAT32, MBR, LFN/SFN, metadatos corruptos,
colisiones reales, reinicio y persistencia. No equivale a Wii U; suite en
[rom-name-normalization.md](../docs/rom-name-normalization.md).

Ronda FBNeo y vídeo N64 confirmada por el usuario el 2026-12-05 en Wii U
WUHB/Aroma. Integración para v0.5.0; se conservan los catorce ejecutables
aprobados y las fuentes correspondientes de nueve motores. RPX/Tiramisu se
distribuye sin afirmar validación física, descartada como REL-4.
[Registro vigente](../docs/hardware-release-v0.5.0.md).

## Rama FBNeo arcade/input/audio — 2026-12-05

Catálogo y registro desde el core fijado: placas arcade y Pocket, excluyendo
otras consolas domésticas. `roms/neogeo/` acepta Arcade con identidad y assets
propios. Toast de omisiones durante siete segundos al mostrar la biblioteca,
sin bloquear navegación. El log por app incluye cada ruta/motivo, aunque haya
más de 32 omisiones (ese límite solo afecta al resumen en memoria); sugerencia por firma única de
todo el conjunto tamaño/CRC, sin extracción ni renombrado automático.

`gameplayStickSources` permite ambos ejes; captura UI sigue siendo de una fuente.
FBNeo recibe ejes nativos respetando direcciones desasignadas. `FrameClock`
usa FPS del core, repite presentación y limita catch-up a tres frames con vídeo
omitido en los intermedios. Pausa reinicia reloj; no cambia CPU ni count_per_op N64.
Se implementan AUDIO_BUFFER_STATUS y MINIMUM_AUDIO_LATENCY. La cola FBNeo no
se vacía periódicamente. Runtime logs acotados, volcados al pausar/salir; se mide
también frame completo/presentación. Implementación propia, RetroArch solo como
referencia, sin importar su frontend. [Suite Wii U](../docs/fbneo-arcade-validation.md).

MSX/FBNeo y las mejoras compartidas, incluidos los estados, están confirmados por el usuario en Wii U WUHB/Aroma. La validación RPX/Tiramisu fue descartada por el usuario (REL-4, 2026-12-03). Registro vigente: [v0.2.2](../docs/hardware-release-v0.2.2.md). Véanse [uso y datos](../docs/expansion-usage.md), [suite](../docs/hardware-validation.md) y [licencias](../docs/expansion-licenses.md).

```sh
# Python 3 y Pillow en el host; en MSYS usar rutas POSIX
export PYTHON=/c/Users/Lenovo/AppData/Local/Programs/Python/Python311/python.exe
bash native/cores/build-static-cores.sh msx fbneo
# Construir primero los cores Libretro; RetroU64 se compila desde sus fuentes versionadas
/opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release -DPython3_EXECUTABLE="$PYTHON"
cmake --build native/build --target stage_apps -j4
python tools/package_release.py --version v0.2.2 --stable  # requiere commit limpio
```

`stage_apps` genera/stagea los seis pares WUHB/RPX. Nuevos targets: `retrou_msx_gx2`, `retrou_fbneo_gx2`. CMake genera assets y catálogo de 1.854 títulos en `native/build/`. FBNeo enlaza `burn.cpp` original con un registro filtrado de 1.850 drivers de Neo Geo/CD/Pocket/CPS (incluidos BIOS/sistemas); conserva guardas y orden upstream y no incorpora los drivers de consolas ajenas. El archivo estático completo aporta las implementaciones; una sola instancia del motor. CHD sigue habilitado. El ejecutable ELF pasó de unos 114 a 19 MB; el arranque requiere validación del usuario. `SPLIT_UP_LINK` upstream no resuelve el límite Windows: el script usa response file para `ar`, sin modificar el motor. Los logs/hashes quedan en `native/build/logs/`.

`assets/generated/` contiene las ilustraciones transparentes de MSX/FBNeo y los splash TV centrados, con prompts/procedencia en `prompts.json`; `generate_console_assets.py` exporta las dimensiones Wii U y el mismo dibujo del editor. La UI solicita solo arte visible a `image::AsyncLoader`; su hilo lee/decodifica/reduce a 512×640 como máximo, cola de dos resultados, y el hilo principal sube una textura por frame. Se cancela al cambiar biblioteca y se detiene antes de ceder GX2 a N64. Medidas de texto en caché y recorte lineal evitan consultas repetidas a FreeType.

Los hitos de arranque y mensajes del core también se guardan en `retrou/retrou_<app>.log` con tres rotaciones, sin perder la evidencia al abrir otra app. El escaneo usa los metadatos de `readdir` de WUT en vez de repetir `stat`, registra directorios/progreso cada 64 entradas, y el audio permanece pausado hasta terminar el arranque. Son correcciones candidatas para BOOT-5, no una confirmación de su causa. `package_release.py` incorpora las tres máquinas C-BIOS libres y Databases directamente en el ZIP de distribución; `package_msx_cbios.py` prepara internamente esos archivos, sin otro ZIP. El ZIP se extrae en la raíz de la SD con `wiiu/` y `retrou/`.

Test.3: `makeDataDirectory` busca primero el ancestro existente, sin intentar mkdir de padres virtuales del montaje Wii U. `RomSettings::save` conserva el formato y añade detalle opcional de etapa/ruta/errno. Descargas usan árbol JSON GitHub y PNG raw para N64/MSX/MSX2/GBA/SNES; un índice vacío/truncado no deriva en un URL por juego y un lote sin portadas reemplazadas no incrementa la generación de caché. Lectura de índices en bloque, `CURLOPT_NOSIGNAL` en el trabajador HTTP. `UiWatchdog` observa las apps Libretro con atómicos, sin GPU/input ni recuperación; registra cada 10 s (máximo 360) o espera de frames cada 5 s (máximo 64), en archivo separado y OSReport. N64 conserva sus hilos/diagnóstico existentes. Esto localiza la etapa de una espera; no prueba por sí solo su causa.

Las pruebas nativas adicionales simulan un montaje cuyos padres no permiten mkdir y respuestas HTTP (catálogo válido, no disponible/truncado y reemplazo fallido). Los shims de curl/FS están solo en `native/tests/support`; no entran en los targets Wii U. Verificación real de API/PNG de MSX/GBA/SNES registrada en `native/build/test3-upstream/`. Esta evidencia no valida ejecución Cemu/Wii U.

Pruebas locales Windows (Visual Studio C++): `native\tests\run-host-tests.cmd`. Los headers de `native/tests/windows` y `support` son shims exclusivamente de tests, no se enlazan en Wii U. Verifican persistencia/opciones/teclado y escáner con fixtures sin ROMs. No son una prueba de rendimiento o ejecución del emulador.

`rom-options/<FNV64>.conf` usa pares quoted `v1`. Los mapas antiguos se leen hasta guardar diferencias, sin borrarlos. MSX/FBNeo separan SRAM en `saves/<app>/save/<plataforma>/<hash>/` y estados en `snap/<app>/<plataforma>-<hash>-n.state`. N64 mantiene su formato de motor y sus rutas anteriores. `core-options.conf` contiene la base opcional `core.<clave>`; las definiciones y defaults se obtienen por Libretro v0/v1/v2. Opciones específicas de un juego se retiran al descargarlo. Las nuevas configuraciones no incluyen tema, vista, frecuencia/búfer ni salida de pantalla.

FB-COLOR-1: `frame_pixel.hpp` decodifica XRGB8888 como entero nativo con memcpy, ignorando X y extrayendo los canales por desplazamiento. Renderer y miniaturas comparten esta conversión. Las ramas RGB565 no cambian. `frame_pixel_test.cpp` cubre 4.096 colores, alpha opaco, acceso desalineado y pitch con relleno; se integra en `run-host-tests.cmd`. La compilación no sustituye la prueba de colores en Cemu/Wii U.

AS-10: FBNeo consulta árboles GitHub por carpeta (`master%3ANamed_Boxarts` / `master%3ANamed_Snaps`), sin el árbol recursivo completo. Un contexto por lote comparte catálogos CPS y su DAT de años. La metadata Pocket usa los tres orígenes existentes; CD y campos arcade inexistentes se registran como no disponibles, sin peticiones 404 a ciegas. El lector acepta game/name y comment; los alias normalizados no resuelven conflictos de valores ni mezclan arcade/CD. Tests de transporte verifican las siete familias, deduplicación de fuentes, preservación de PNG/DAT y límites cuando no hay índice. Diagnóstico real: `native/build/fbneo-assets-diagnostic/`; no se ejecutó Cemu.

## Referencia de las cuatro apps originales

# App nativa Wii U — WUHB por consola

NES/SNES/GBA usan **WUT + SDL2 + SDL2_ttf** y un core Libretro estático por
WUHB. N64 es otra WUHB independiente: Not64 + GLideN64 + audio AX.
La interfaz del proyecto es nativa; su navegación se describe en
[Interfaz RetroU](../docs/ui.md).

## Apps generadas

| App | Core | Sistema |
|---|---|---|
| `RetroNESU.wuhb` | fceumm | NES |
| `RetroSNESU.wuhb` | snes9x | SNES |
| `RetroGBAU.wuhb` | mgba | GBA |
| `RetroN64U.wuhb` | Not64 + GLideN64 + AX | N64 |
| `RetroMSXU.wuhb` | blueMSX | MSX/MSX2/MSX2+/turboR |
| `RetroFBNeoU.wuhb` | FBNeo | Neo Geo/CD/Pocket/CPS |

N64 usa RetroU64 desde `cores/retrou64`. El comando
`bash native/build-retrou-n64.sh` configura solo N64 y prepara WUHB y RPX.
La compilación multicore conserva el target `stage_apps`.
Consulta [la integración](../docs/retrou64-integration.md).

Los nombres visibles de las WUHB son `RetroU NES`, `RetroU SNES`,
`RetroU GBA` y `RetroU N64`, con autor xoloDev. El release incluye además los
RPX de esos mismos targets para Tiramisu/Homebrew Launcher, confirmados por
el usuario en Wii U el 2026-11-23 (REL-2). Véanse [instalación y fuentes](../docs/release.md),
[créditos](../CREDITS.md) y [licencias](../LICENSES.md).

Distribución:

```text
dist/wiiu/apps/RetroNESU/RetroNESU.wuhb
dist/wiiu/apps/RetroSNESU/RetroSNESU.wuhb
dist/wiiu/apps/RetroGBAU/RetroGBAU.wuhb
dist/wiiu/apps/RetroN64U/RetroN64U.wuhb
```

No hay launcher, `RetroU.wuhb`, `retrou/cores` ni RPX sueltos.

## Datos

```text
sd:/retrou/roms/nes/
sd:/retrou/roms/snes/
sd:/retrou/roms/gba/
sd:/retrou/roms/n64/
sd:/retrou/config/n64/
sd:/retrou/thumbnails/n64/
sd:/retrou/backdrops/n64/
sd:/retrou/saves/n64/save/
sd:/retrou/snap/n64/
sd:/retrou/logs/n64/retrou_rpx.log

sd:/retrou/config/theme.conf
sd:/retrou/config/nes/nes.conf
sd:/retrou/config/nes/control-map.conf
sd:/retrou/config/nes/video.conf
sd:/retrou/config/nes/audio.conf
sd:/retrou/config/nes/view.conf
sd:/retrou/config/nes/profiles/
sd:/retrou/config/nes/rom-maps/
...
sd:/retrou/saves/<consola>/save/
sd:/retrou/snap/<consola>/
```

Cada app crea sus carpetas y archivos de configuración si no existen.
`control-map.conf` usa `v2`: `p1`/`p2` indican el slot asignado a cada puerto
(`p2` no se usa en GBA) y las secciones `[gamepad]`/`[pro]` guardan por acción
una o varias máscaras físicas en hexadecimal, o `none`. Los formatos `v1` y
anterior se leen y migran al guardar. Los tres perfiles por dispositivo se
guardan en `profiles/`; los mapas por ROM, en `rom-maps/`.

Cada app NES/SNES/GBA lee su propio `audio.conf` con formato `v1 <frecuencia>
<búfer>`: frecuencia `0` = Auto (GBA 48 000 Hz, NES/SNES 32 000 Hz), `1` =
32 000 Hz, `2` = 48 000 Hz; búfer `0` = 512, `1` = 1024, `2` = 2048 muestras.
Los cambios de Sonido se guardan enseguida y se aplican al próximo inicio,
porque el dispositivo SDL permanece abierto durante la sesión. Si falla la
frecuencia elegida, se prueba la otra; `retrou_rpx.log` registra la selección,
la frecuencia real y los fallos de apertura. N64 usa audio AX en otra WUHB y
no lee este `audio.conf`.
Vídeo añade salida TV + GamePad, solo TV o solo GamePad como cuarto valor
de `video.conf` en NES/SNES/GBA. Los archivos de tres valores siguen cargando
con ambas pantallas; la selección de salida aún requiere prueba en Wii U.

## Qué hace

- Escanea `sd:/retrou/roms/<consola>/`.
- Muestra la biblioteca en cards, lista o carrusel, sin barra de consolas.
- **A** carga la ROM con el core integrado.
- **Plus** abre Ajustes en dos paneles (secciones a la izquierda, opciones a
  la derecha); **Minus** abre el sidebar de filtros en cards.
- En lista y carrusel, **Minus** abre el buscador y **L/R** recorre «All»,
  la estrella de Favoritos, «#» y A–Z. La vista y el fondo dinámico se guardan por consola
  en `view.conf`, junto con la espera del backdrop (0, 1, 3, 5 o 10 s;
  3 s iniciales). **Y** cambia entre cards, lista y carrusel;
  **X** marca la ROM y su estrella se muestra en lista y carrusel.
- El carrusel NES muestra las portadas verticales; SNES y N64 ajustan las imágenes
  completas en el centro y en los laterales, sin recortarlas. N64 requiere
  comprobar el cambio visual en la WUHB de desarrollo.
- El touch del GamePad selecciona juegos y opciones en la UI.
- En Lista, izquierda/derecha del D-pad o stick L desplaza cinco juegos y
  conserva la fila seleccionada, con límites al inicio/final del catálogo.
  Arriba/abajo mueve un juego (NAV-11, pendiente de verificar en Wii U).
- HOME abre el menú RetroU mientras se ejecuta una ROM y el menú HOME de Wii U
  desde la biblioteca o Ajustes. El menú RetroU permite «Salir del juego» o
  «Cerrar aplicación». Ya no se configura una combinación de apertura.
- Las portadas de la biblioteca se recargan al completar una descarga, sin
  reiniciar la app.
- En «Solo faltantes», la barra cuenta solo imágenes aún ausentes en la SD;
  muestra intentos procesados y fallos por separado, sin sumar metadata.
- Las solicitudes manuales hechas mientras se actualiza metadata quedan en
  cola y comienzan al terminar el trabajo actual; Assets indica «En cola».
- Al salir hacia el menú de Wii U, la app cancela las descargas pendientes,
  espera al hilo de red y registra `asset_shutdown_begin` y
  `asset_shutdown_complete` antes de `main_exit_clean`.
- Cards conserva un máximo de 16 texturas de portada y una sola portada de
  respaldo. GBA registra cada selección, memoria libre y render completado
  para localizar un posible cierre al recorrer la biblioteca.
- Los títulos recibidos en Latin-1 se muestran como UTF-8; portadas y fondos
  usan el mismo nombre de archivo ASCII seguro al guardar y al cargar.
- «Controles» en ese menú edita el mapa de botones de la ROM; la asignación
  de Mando 1/Mando 2 sigue siendo la global de Ajustes → Controles, incluso
  si un archivo por ROM contiene `p1`/`p2` antiguos. Al salir se restablece
  el mapa general. El archivo de la ROM se identifica con un hash estable de
  su ruta y se guarda en `rom-maps/`.
- La UI se dibuja en el bucle principal mientras la app está en primer plano.

No hay selector de cores: cada app es un sistema.

RetroU64 se compila desde `cores/retrou64` con el set completo.

## Controles y verificación

- Mapeo de controles estilo r64, con varias asignaciones por acción,
  `Y Add`, `X Unmap`, `- Reset`, captura con cuenta atrás y persistencia de
  acciones desasignadas en `control-map.conf`. NES y SNES muestran su imagen
  completa en el editor, GBA usa un solo puerto y las fuentes distinguen
  `Stick L` de `Stick R`.
- En Controles, los puertos aparecen como tarjetas: uno en GBA y dos en
  NES/SNES. Cada tarjeta muestra el dispositivo conectado o «Pulsa A para
  conectar». A sobre una tarjeta abre la captura de ese puerto; debajo están
  «Mapear botones» y «Cambiar orden».
  El touch del GamePad también permite seleccionar estas opciones.
  «Cambiar orden» recorre todos los puertos.
  La asignación se registra como `controller_connect_prompt` y
  `controller_order_saved`; aún requiere verificación en Wii U. Desde el editor,
  Plus abre tres perfiles por dispositivo: A carga el seleccionado, Y guarda el
  mapa actual.
- N64 Dev muestra cuatro tarjetas, asigna un mando nuevo al pulsar A sin abrir
  otra pantalla y mantiene el borde blanco del jugador al navegar sus acciones.
  Sus 18 acciones se guardan en `control-map.conf` y los cuatro puertos en
  `n64-ports.conf`; los mapas de GamePad y Pro/Classic se aplican al motor al
  iniciar una ROM. El usuario confirmó las tarjetas y el mapeo en Wii U el
  2026-11-20. «Cambiar orden» ahora cuenta los mandos conectados e ignora un
  segundo A del mismo mando; el usuario confirmó la corrección en Wii U.
- La asignación externa conserva un slot lógico cuando el Pro/Classic se
  desconecta; al reconectar en otro canal se intenta restaurar ese slot sin
  cambiar el mapa. El log registra `controller_disconnected`,
  `controller_rebound` y `controller_restored`.

El usuario confirmó en hardware las funciones de biblioteca, navegación,
guardados, mapeo y descargas de NES/SNES/GBA anteriores a AS-6, CTRL-8 y UI-2.
AS-6, CTRL-8, UI-2 y CTRL-9 se confirmaron en Wii U el 2026-11-13. La
conversión lineal de audio de GBA (AUD-1) se probó y no eliminó el ruido.
AUD-2 cambia la salida solicitada a 48 000 Hz y aplica un filtro sinc al
audio de mGBA de 65 536 Hz; el usuario confirmó el resultado en Wii U el
2026-11-20. El log
`retrou_rpx.log` registra `audio_opened`, `Audio sinc resampler` y los
reinicios de cola por atraso.

El input básico del core ya está conectado: A/B/X/Y/L/R, Start/Select y D-Pad/stick.

## Build

Los cores se compilan fuera del árbol y se enlazan como `.a`:

```sh
native/cores/build-static-cores.sh
cd native
/opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
```

Para compilar las variantes GX2 y copiarlas automáticamente a `dist/wiiu/apps/`:

```sh
./native/build-retrou-gx2.sh
```

El script acepta `BUILD_TYPE`, `JOBS`, `DEVKITPRO` y `CMAKE_WIIU` como
variables de entorno. Cada ejecución conserva un log en `native/build/logs/`.

Salidas:

```text
native/build/retrou_nes_gx2.wuhb
native/build/retrou_snes_gx2.wuhb
native/build/retrou_gba_gx2.wuhb
```

### Compilar RetroU N64

Desde MSYS2/devkitPro:

```sh
bash native/build-retrou-n64.sh
```

El script reconstruye el motor fijado, compila el frontend RetroU y copia
`native/build/retrou_n64_gx2.wuhb` a
`dist/wiiu/apps/RetroN64U/RetroN64U.wuhb`. Guarda logs en
`native/build/logs/` y registra el SHA-256 del binario copiado. La app lleva
el nombre `RetroU N64`. Los estados y su miniatura se probaron en Wii U;
faltan corregir el input del juego desde el arranque y verificar el nuevo flujo de HOME.
Al probar la compilación normal, conservar
`sd:/retrou/logs/n64/retrou_rpx.log`.

## SD

```text
sd:/retrou/roms/nes/...
sd:/retrou/roms/snes/...
sd:/retrou/roms/gba/...
sd:/retrou/config/<consola>/
sd:/retrou/saves/<consola>/save/
sd:/retrou/snap/<consola>/
```

## Logs

- `sd:/retrou/logs/<app>/retrou_rpx.log`: arranque, carga y ejecución del core estático;
  las tres ejecuciones anteriores quedan en `.1`, `.2` y `.3`.
- N64 lee `picture.conf` para resolución interna y filtros de presentación.
- N64 usa 720p fijo. `picture.conf` conserva filtro, intensidad FXAA,
  nitidez y anisotropía. El backend GX2 admite 2×/4× y limita el máximo
  publicado a GLideN64 a 4×. Pendiente comprobar rendimiento en Wii U.
  Las opciones se publican antes de RomOpen y los buffers retenidos se
  reconstruyen al cambiar de tamaño. Validación física pendiente.
- Los perfiles gráficos N64 se descargan con revisión y SHA-256 fijados en
  `src/n64/graphics_profiles.hpp`, por la cola de Assets. El cargador combina
  catálogo descargado, excepciones de fábrica y ajustes manuales.
- La rama de trucos de N64 compila su índice fijado desde
  `src/n64/cheat_catalog.hpp` y verifica el SHA-256 de cada descarga.
  [Uso y validación](../docs/n64-graphics-video-cheats.md).
- N64 normal conserva el log de la interfaz. Las WUHB de diagnóstico
  habilitan los registros del motor y GX2 según el perfil compilado.
- El log registra carga/restauración/guardado de mapas y perfiles, y un
  resumen de entrada por ROM. Los logs de compilación quedan en `native/build/logs/`.
- El log registra `menu_shortcut_loaded`, `menu_shortcut_saved`, fallos de
  lectura/escritura y `core_menu_shortcut_opened`; también `covers_refreshed`.
- `Audio reusing external device: <origen> Hz -> <salida> Hz` permite
  verificar la conversión de mGBA de 65 536 Hz a la frecuencia real del
  dispositivo compartido.
- Al cargar una ROM, `core_ports_global p1=... p2=...` permite comprobar qué
  asignación de mandos se aplica al core tras leer el mapa de esa ROM.
- La salida durante descargas registra `asset_shutdown_begin` y
  `asset_shutdown_complete` (y `GX2 asset: cancelado` si el trabajo ya
  comenzó). Un mando reconectado
  registra su slot y canal en `controller_rebound`/`controller_restored`.
- Si una máscara de `control-map.conf` no se puede leer, se usan los controles
  predeterminados y el log registra `control_map_parse_failed`.
- Las descargas consultan los índices de nombres de Libretro y escriben líneas
  `GX2 asset` de inicio, coincidencia, errores HTTP/red y fin en el mismo log.
  La comparación omite las etiquetas de región del título y prefiere la
  edición regional correspondiente cuando existe.
  N64 obtiene el índice de la API del repositorio oficial
  `libretro-thumbnails/Nintendo_-_Nintendo_64` y las imágenes de GitHub raw;
  conserva el índice en `sd:/retrou/metadata/n64-libretro-tree.json`. Algunas
  variantes `.png` del repositorio contienen texto; se prioriza el título
  canónico y se prueban alternativas hasta hallar un PNG válido (AS-8).
  Usan el método directo si no hay índice y conservan el archivo anterior
  cuando falla un reemplazo forzado.
- `main_exit_clean` distingue el cierre normal de una interrupción; en GBA,
  `gba_cards_focus`, `gba_cover_load`/`gba_cover_ready` y
  `gba_cards_rendered` acotan la última selección al recorrer Cards.
- El RPL queda en la rama `experiment/rpl-loader`; no se compila en `main`.

## Input

| Mando | Acción |
|---|---|
| D-Pad / Stick L | mover selección |
| A | abrir juego u opción |
| B | volver un nivel; borrar en buscador |
| X | favorito en biblioteca; aceptar en buscador |
| Y en biblioteca | cambiar entre cards, lista y carrusel |
| Minus | filtros en cards; buscador en lista/carrusel |
| L/R | All, Favoritos, # y letras en lista/carrusel |
| Plus | Ajustes |
| Combinación configurada o Minus+Plus durante partida | menú de juego |

El menú durante el juego se abre con la combinación elegida para ese tipo de
mando o con Minus+Plus en el mismo mando. El touch del GamePad permite
seleccionar elementos visibles. Ver `PENDIENTES.md` para lo que falta validar.

## Verificación

El mantenedor confirmó las funciones de las cuatro apps en Wii U con Aroma,
incluidos HOME, reapertura N64, audio GBA y navegación por páginas (NAV-11).
El usuario confirmó la ronda final de las cuatro WUHB (DOC-2) y los cuatro
RPX en Tiramisu (REL-2) el 2026-11-23; véase [PENDIENTES.md](../PENDIENTES.md).

FB-CAT-1 (2026-12-02): el escáner GX2 usa coincidencia exacta del catálogo FBNeo, limita el fallback `ngp_` a la raíz Pocket y exige la familia de la raíz de origen (también en subdirectorios y raíces mayúsculas). Solo Neo Geo acepta descriptores CD. Las omisiones escriben `rom_scan skipped reason=unknown_driver|wrong_family|wrong_media` en `retrou_fbneo.log`; no se toca el archivo. `library_test.cpp` cubre mezclas, aliases, archivos desconocidos, BIOS excluidas y reescaneos. Esta verificación de nombres/driver no valida CRC del contenido del ZIP.

FB-ZIP-1 genera fingerprints Pocket desde el RomInfo del driver compilado; fbneo_content.hpp lee el directorio central ZIP con límites y sin extracción. RomEntry.content_driver separa driver y ruta física; RplCore prepara alias abreviado temporal cuando hace falta, sin cambiar identidad de guardados/opciones. FB-LOAD-1 detecta los archivos requeridos durante load: la GUI de error de FBNeo no se considera ROM ejecutándose. FB-AUD-1 usa salida automática 48 kHz y fase racional continua para deriva ±0,5 %, manteniendo sinc para ratios mayores y GBA. Métricas de ejecución/espera/cola cada 300 frames. Siete suites host; [ROMsets y límites](../docs/fbneo-romsets.md).

BIOS-1/2/3: retrou_bios.cpp separa catálogo, transporte y validación. FBNeo y MSX lo enlazan; reutiliza zlib/Mbed TLS ya presentes. Catálogo de tres ZIP de revisión RetroBIOS fijada, SHA-256 de descarga y CRC real de miembros con límites. Trabaja en la cola de assets, deduplica solicitudes BIOS y conserva datos válidos/respaldos. Las otras cuatro apps no muestran opciones BIOS. MSX tiene 27 entradas (firmware, cuatro configuraciones de máquina y bases), con rutas/catálogo en msx-bios-catalog.json y generador reproducible; no se embebe firmware original. Tests host usan SHA-256 Mbed TLS del archivo de fuentes ya fijado y zlib vendorizada existente, más ZIP sintéticos sin firmware. No hay nuevas dependencias ni comandos remotos ejecutados.

Ronda v0.2.2-fixes.1: uploadFrameTexture compara ancho/alto antes de actualizar y espera a GX2 antes de retirar una textura; reutiliza slots libres. Las macros FBNeo usan las acciones nativas L2/R2 del layout Classic, claves persistentes Punch3/Kick3 y sus tres puntos correspondientes. Los perfiles previos de 12 acciones se admiten sin macros asignadas. Los controles por-ROM guardan deltas de mapas y puertos; N64 conserva GX2 en su hilo gráfico y publica entrada/dispositivos mediante atómicos y cambios de mapas/puertos bajo la cola mutex existente. Su motor conserva pulsos de 25 ms sin esperas y permite parada inmediata de ciclo de vida; no es una frecuencia de autofire. Nueve suites host y seis pares WUHB/RPX son la verificación local; no equivalen a Wii U. Ver docs/hardware-suite-v0.2.2.md.

N64-17: solicitudes de estado serializadas con indicador de operación pendiente, publicación de resultados solo tras consumir la solicitud y feedback UI de 3 segundos. Carga solicita stop al dynarec; el bucle del motor restaura en el límite seguro y vuelve al callback de pausa antes de ejecutar instrucciones restauradas. Las cargas consecutivas se procesan sin entrar en go entre ellas. Un mutex del puente gráfico serializa las llamadas UI con gfx_reset/restore; no se accede a GX2 desde un hilo nuevo. Actualización de texturas de miniaturas por generación sin acumular asignaciones. Tests host cubren pendiente/éxito/error, operación consecutiva y wrap del reloj; el renderizado y la restauración real requieren Wii U. No se implementa ni planifica netplay en esta tanda.

SAVE-3: gx2_core_test_main.cpp reutiliza N64StateFeedback para las cinco apps Libretro, dibuja el mismo toast y lo limpia al cerrar el menú/cambiar de ROM. Se conservan el flujo del selector y las rutas/formato de estados. RplCore::saveState usa state_file.hpp para validar write/flush/close y registrar ok=0/1. Tests host simulan escritura parcial y flush fallido, además de archivo correcto y destino no escribible. No cambia la sincronización/pausa de los cores ni añade netplay.


## Atari 2600 — 2026-12-03

Target `retrou_atari2600_gx2`, sistema/datos `atari2600`, aplicación `RetroAtari2600U`. Stella 2014 está fijado a 7d1361e407e63f29e52892655069e5fb4096e691, sin modificaciones upstream, compilado como `.cores/stella2014/stella2014_libretro_wiiu.a` con `make platform=wiiu`. Ejecutar `bash native/cores/build-static-cores.sh atari2600` (en Windows/MSYS especificar PYTHON como en la guía), configurar CMake WUT y construir `stage_apps`; ahora genera siete pares WUHB/RPX. El target Atari define RETROU_ATARI2600, preservando las rutas de las otras apps.

La entrada digital conserva los 16 bits Libretro, incluidos dificultad L2/R2 y Color/B/N L3/R3. El eje analógico Atari lee muestras VPAD/WPAD/SDL ya existentes; se neutraliza por pausa/desconexión y no cambia el input de los otros seis targets. Opciones visibles Atari en español, tokens de mapas estables. El arte se exporta desde assets/generated/atari2600-controller.png, con prompt/hashes; la referencia original se conserva en assets/references. No se añaden adaptadores USB ni cuatro jugadores.

Package: `python tools/package_release.py --version v0.3.0-atari.1 --local-build`; incluye siete motores/fuentes y avisos, catorce ejecutables y C-BIOS libre previa. No publicar como estable mientras ATARI-1..8/REG-ATARI estén pendientes de Wii U. Ver docs/atari2600-validation.md. Kaillera es solo investigación; no se añade al enlace ni a dependencias.

N64-18/19 (2026-12-03): al completar el estado asíncrono o fallar su encolado, slotMode vuelve a cero sin reanudar el motor; se descartan los botones acumulados en el frame de finalización para no activar la raíz del menú. Miniaturas y toast se actualizan antes del cambio. Cada n64LaunchPending deshabilita HOME del sistema antes de ceder GX2, incluido el reinicio interno después de teardown. Se registra n64_restart_requested y n64_home_menu_disabled_for_launch. Ver docs/n64-menu-validation.md; falta verificar esta corrección en Wii U. El usuario confirmó ATARI-1..8/REG-ATARI con WUHB/Aroma el 2026-12-03.

NAV-14 (2026-12-03): autorización del usuario para retirar reinicios redundantes. N64 elimina @restart del generador común, la séptima fila del menú nativo, su handler y la recarga n64RestartRom; navegación y render pasan a seis filas en Ajustes. Se conserva la reserva de HOME en cada arranque. Las otras seis apps conservan la acción: su editor guarda deltas y prepareRomOptions los aplica al cargar, por lo que no se debe inferir que GET_VARIABLE_UPDATE hace inmediatos los cambios del editor. N64-19 queda sustituido por NAV-14 sin OK inventado; N64-18 sigue pendiente.

Release v0.3.0: ATARI-1..8/REG-ATARI y N64-18/NAV-14 confirmados por el usuario en WUHB/Aroma el 2026-12-03. Integración a main y publicación autorizadas; paquete estable de siete apps con fuentes, licencias y C-BIOS. La ampliación Atari 5200/7800 con selector de core será posterior en el mismo RetroU Atari, sin apps separadas.

Atari multicore: target e instalación atari2600/RetroAtari2600U conservados, nombre RetroU Atari, RETROU_ATARI_MULTI. Tres archivos estáticos derivados con símbolos fuertes prefijados; libc y símbolos débiles de runtime permanecen externos. La API activa se cambia sin ROM cargada, con unload/deinit y limpieza de callbacks/opciones/frame/input antes del nuevo init. a5200 usa MD5/rtime de su libretro-common fijado. Nuevos estados llevan tag de sistema/motor; datos 2600 sin migración. Construir cores con build-static-cores.sh atari; CMake genera aislamiento y una WUHB Atari. Guía/suite en docs/atari-multicore-usage.md y docs/atari-multicore-validation.md. Pendiente hardware.

N64-20, posterior a v0.4.0 (2026-12-04): `N64FrontendCore::setVideoOptions` publica aspecto/escala mediante un atómico de 32 bits. `ui_gfx_scan` calcula marcos separados TV/DRC con `n64/video_layout.hpp`, copia el frame completo sin recortes y deja al escalador de scanout presentar el resultado. GX2DrawDone precede la liberación de un marco cuyo tamaño cambia; todo trabajo GPU permanece en el hilo gráfico. Se conservan resolución/proyección GLideN64 y las rutas de menú/estados. `stage_pair_n64` genera la entrega separada; suite en [n64-video-validation.md](../docs/n64-video-validation.md). No modificar los archivos publicados de v0.4.0; pendiente Wii U WUHB/Aroma.


### Vídeo y CRT — 2026-12-08

N64 ofrece «Por defecto» en Ajustes → Vídeo. Restaura FXAA Medio, nitidez Media, bilineal desactivado, anisotropía 2× y CRT desactivado. Conserva aspecto, escala y salida de pantalla. Las instalaciones nuevas usan esa calidad; las configuraciones existentes se conservan hasta restaurarlas. CRT está disponible en las siete apps, solo sobre el juego, con líneas de barrido y viñeta ligera. Se guarda por app en `config/<sistema>/screen.conf`. No cambia partidas ni aparece en el menú rápido.

Compilación de siete pares WUHB/RPX, suite host y 16 variantes de shader CRT verificadas localmente; los nuevos valores, CRT y anisotropía requieren prueba visual en Wii U.


Rama `codex/libretro-video-filters`: NES/SNES/GBA/FBNeo incorporan Nítido/Bilineal, nitidez ajustable, FXAA opcional y «Por defecto» (Nítido y efectos desactivados), con persistencia por app. CRT sigue disponible en las siete apps. Solo afecta al juego; conserva aspecto/escala/salida y datos. Set de siete pares compilado y shader verificado; nueva tanda pendiente de Wii U. Uso y suite: `docs/video-filters.md`. No incluida en v0.7.0.
