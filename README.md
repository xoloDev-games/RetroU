# RetroU

**RetroU v0.13.0** añade **RetroNet**, el juego online con **descubrimiento
de salas** (lobby HTTPS, partida rápida y personalizada, hole punching UDP y
relay WebSocket de respaldo) en **NES, SNES y FBNeo**. Crear sala abierta
(visible en Partida rápida) o personalizada (oculta, código y contraseña
opcional), filtro por sistema y hash de contenido de la ROM, preflight,
diagnóstico de ruta y expulsión desde el menú rápido; el TCP/UPnP clásico de
NES/SNES y el TCP multi-peer de FBNeo siguen disponibles en Avanzadas. En
FBNeo hay multi-peer RetroNet (hasta 6 slots según driver), autoasignación de
puertos/slots, unión en caliente con sincronización de estado, expulsión con
remap y detección de desync. Validado por el usuario en Cemu con dos
instancias WUHB (NES/SNES y FBNeo con Partida rápida, 2 y 4 jugadores y sin
tirones); la prueba en Wii U física queda pendiente. Incluye todo lo de
v0.12.0/v0.11.0/v0.10.1: actualizador por ZIP o archivo por archivo omitiendo
la app en uso, volumen hasta 180 %, búsqueda sin tildes, orden de mandos e
ilustraciones por mando.
`bash native/build-retrou.sh` compila el conjunto.
[Novedades](docs/release-notes-v0.13.0.md) · [Validación online](docs/netplay-validation.md)
· [Registro](docs/hardware-release-v0.13.0.md).

El actualizador solo acepta releases estables, verifica el SHA-256 publicado y
reemplaza los archivos con un diario que se repara al arrancar. Cada release
publica también los WUHB/RPX individuales.[Uso](docs/updater.md).

RetroU GBA ejecuta `.gb` y `.gbc` con portadas y datos propios, sin compartir
guardados con las ROMs `.gba`. Incluye medición de rendimiento en RAM.
[Uso y límites](docs/gba-gb.md).

N64 conserva sus trucos, perfiles gráficos y opciones de vídeo de v0.7.0.
[Formatos, uso y pruebas](docs/n64-graphics-video-cheats.md).

NES, SNES, GBA/GB/GBC y MSX incluyen «Trucos» en `X` → Opciones de la ROM y en
el menú rápido (`HOME`), con descarga desde libretro-database, selección y
activación automática por ROM. FBNeo y Atari muestran «Trucos no disponibles»
porque sus cores no implementan `retro_cheat_set`.
[Detalle y límites](docs/libretro-cheats.md).

v0.5.2: entrada Pocket `.ngp`/`.ngc` identificada por tamaño/CRC y
empaquetada temporalmente para FBNeo, conservando el original. Sonic `.ngc`
cargó correctamente en Cemu y Wii U WUHB/Aroma. [Resultado y pruebas restantes](docs/pocket-raw-validation.md).

v0.5.1: los errores de nombre se gestionan como excepciones con aviso y log.
El usuario confirmó en Wii U que Conker latino se rechaza con tilde y funciona
con el mismo contenido bajo un nombre sin caracteres especiales. Se recomienda
usar nombres ASCII. La normalización automática solo actúa cuando hay una ruta
segura; sus pruebas generales, colisiones y migración de datos siguen pendientes.
[Comportamiento y suite Wii U](docs/rom-name-normalization.md).

Novedades v0.5.0: otras placas arcade de FBNeo se ubican en
`sd:/retrou/roms/neogeo/`; Pocket/Color conserva `roms/pocket/` y CPS
`roms/cps/`. Los hacks registrados usan las mismas carpetas y el nombre de su
driver. La [guía de instalación y configuración](docs/expansion-usage.md#rom-hacks-y-otras-placas-arcade--rama-del-2026-12-05)
explica paquetes, diagnóstico con toast y log por juego, patched, IPS y RomData.
La ronda FBNeo y los ajustes de vídeo N64 están confirmados en Wii U WUHB/Aroma.

Frontend propio para Nintendo Wii U, dirigido y publicado por **xoloDev**.
Cada consola o familia tiene una aplicación independiente; Atari multicore conserva un solo motor activo. NES, SNES y GBA enlazan
FCEUmm, Snes9x y mGBA mediante Libretro; N64 integra RetroU64, que conserva Not64, GLideN64/GX2 y audio AX para Wii U.

**Hecho con asistencia de IA (OpenAI Codex)** para código, depuración,
documentación y recursos gráficos. El mantenedor dirige el proyecto y realiza
las pruebas en hardware. Los motores pertenecen a sus respectivos autores:
véanse [créditos](CREDITS.md) y [licencias](LICENSES.md).

El código original de RetroU es **MIT**. Los componentes ajenos conservan sus
condiciones; **Snes9x y FBNeo conservan restricciones no comerciales**. Se incluye C-BIOS libre para MSX; no se incluyen juegos ni BIOS originales de fabricantes.

## Descargar e instalar

El release [v0.13.0](https://github.com/xoloDev-games/RetroU/releases/tag/v0.13.0) incluye siete WUHB para Aroma y siete RPX para Homebrew Launcher/Tiramisu, también como archivos individuales, C-BIOS libre integrada, créditos, licencias y fuentes. Descomprime y copia `wiiu/` y `retrou/` directamente a la raíz de la SD, combinando carpetas y conservando tus datos, o actualiza desde la consola con Ajustes → SISTEMA.

**RetroU64 fue probado en Wii U con WUHB/Aroma.** La regresión física del resto de este conjunto sigue pendiente. Los RPX se incluyen para Tiramisu; la prueba física REL-4 quedó descartada. [Instalación y reconstrucción](docs/release.md).

Copia tus ROMs a estas rutas (los datos se conservan bajo `retrou`):

| App | Ruta en la SD | Formatos habituales |
|---|---|---|
| RetroU NES | `sd:/retrou/roms/nes/` | `.nes` |
| RetroU SNES | `sd:/retrou/roms/snes/` | `.sfc`, `.smc` |
| RetroU GBA | `sd:/retrou/roms/gba/` | `.gba` |
| RetroU64 | `sd:/retrou/roms/n64/` | `.z64`, `.n64`, `.v64` |

Los cores NES/SNES/GBA se obtienen de sus repositorios de código y se compilan
como bibliotecas estáticas; sus URL y revisiones están en
`native/cores/build-static-cores.sh`. Los RPX del buildbot Libretro contienen
RetroArch más un core y no se utilizan como bibliotecas de RetroU.

## MSX, FBNeo y opciones por juego — v0.2.2

Se añaden **RetroU MSX** (blueMSX) y **RetroU FBNeo** (Neo Geo AES/MVS/CD/CDZ, Pocket/Color y CPS-1/2/3), más ajustes por ROM en las seis apps y vibración N64 por jugador. Cada app enlaza un motor estático. No se añade Geolith, RACE ni RetroArch.

La ampliación y sus correcciones están integradas en v0.2.2. Véanse la [guía de uso](docs/expansion-usage.md), el [registro vigente de validación](docs/hardware-release-v0.2.2.md) y las [licencias](docs/expansion-licenses.md). Las suites de versiones anteriores conservan su contexto histórico; el registro vigente refleja los OK posteriores del usuario.

| App nueva | ROMs | Ejecutables locales |
|---|---|---|
| RetroU MSX | `sd:/retrou/roms/msx/` | `dist/wiiu/apps/RetroMSXU/RetroMSXU.wuhb` y `.rpx` |
| RetroU FBNeo | `sd:/retrou/roms/neogeo/`, `pocket/`, `cps/` | `dist/wiiu/apps/RetroFBNeoU/RetroFBNeoU.wuhb` y `.rpx` |

MSX necesita `config/msx/system/Machines/` y `Databases/` completos. Las BIOS de FBNeo se alojan en `config/fbneo/system/fbneo/`. C-BIOS libre de MSX viene incluida; MSX y FBNeo ofrecen comprobación/descarga de BIOS en la consola y permiten instalarlas manualmente. El ZIP no contiene BIOS originales. Pocket también requiere el romset FBNeo. Conservar nombres ZIP/7z. FBNeo ofrece Todos/Neo Geo/Pocket/CPS con ZL/ZR en todas las vistas. + → Este juego configura la ROM seleccionada; HOME → Ajustes se limita a la partida activa. Los cambios del core se aplican al iniciar o con Reiniciar y aplicar.

**C-BIOS viene incluida de fábrica en el ZIP**, sin paquete adicional: extraer `wiiu/` y `retrou/` directamente en la raíz de la SD, combinando carpetas y conservando los datos existentes. Se instalan las máquinas libres MSX/MSX2/MSX2+ y sus bases de datos en `sd:/retrou/config/msx/system/`. Usar Automático para cartuchos compatibles. No incluye BASIC ni firmware de disco/cinta/turboR. C-BIOS pertenece a sus autores originales; licencias y hashes acompañan el paquete.

Se recomienda añadir las BIOS propias compatibles con blueMSX para los juegos que las requieran: definiciones en `sd:/retrou/config/msx/system/Machines/<máquina>/config.ini` y firmware en las rutas que indiquen, normalmente `Machines/Shared Roms/`; bases de datos en `sd:/retrou/config/msx/system/Databases/`. No basta con una BIOS suelta. Para FBNeo, instalar `neogeo.zip`, `neocdz.zip` y `ngp.zip`, según los sistemas utilizados, en `sd:/retrou/config/fbneo/system/fbneo/`. La [guía de instalación](docs/expansion-usage.md) muestra rutas y ejemplos exactos.

| Sistema | Carpeta bajo `sd:/retrou/roms/` | Extensiones de esta compilación |
|---|---|---|
| NES / FDS | `nes/` | `.nes`, `.unf`, `.fds` (FDS requiere BIOS) |
| SNES | `snes/` | `.sfc`, `.smc`, `.fig` |
| GBA; GB/Color con mGBA | `gba/` | `.gba`, `.gb`, `.gbc` |
| N64 | `n64/` | `.z64`, `.n64`, `.v64` |
| MSX1/2/2+/turboR | `msx/` | `.rom`, `.ri`, `.mx1`, `.mx2`, `.dsk`, `.cas`, `.m3u` |
| FBNeo Neo Geo AES/MVS | `neogeo/aes-mvs/` | `.zip`, `.7z` |
| FBNeo Neo Geo CD/CDZ | `neogeo/cd/` | `.cue`, `.ccd`, `.chd`, `.m3u`, con sus pistas cuando proceda |
| FBNeo Pocket monocromo | `pocket/mono/` | `.zip`, `.7z` del romset FBNeo; `.ngp`/`.ngc` compatibles |
| FBNeo Pocket Color | `pocket/color/` | `.zip`, `.7z` del romset FBNeo; `.ngp`/`.ngc` compatibles |
| FBNeo CPS-1 / CPS-2 / CPS-3 | `cps/cps1/`, `cps/cps2/`, `cps/cps3/` | `.zip`, `.7z` del romset FBNeo |

Las subcarpetas FBNeo son organizativas: los juegos existentes directamente en `neogeo/`, `pocket/` y `cps/` siguen detectándose. Conservar nombres de los romsets y archivos de sus sets padre. Los NGP/NGC compatibles se adaptan a ZIP temporal; FBNeo sigue necesitando un archivo empaquetado y CRC compatible. Extraer ZIP/7z para las otras apps; no cambiar extensiones para convertir formatos.

MSX1/MSX2/MSX2+/turboR comparten `sd:/retrou/roms/msx/`. RetroU MSX admite cartuchos `.rom/.ri/.mx1/.mx2`, discos `.dsk`, cintas `.cas` y listas `.m3u`; **extraer ZIP/7z antes de copiar los juegos**. La apertura directa de comprimidos aún no está implementada en MSX. Véanse formatos, BIOS y multidisco en la [guía de uso](docs/expansion-usage.md).

MSX también acepta BIOS originales aportadas por el usuario con derecho a utilizarlas, dentro de las definiciones compatibles de `config/msx/system/Machines/`. No se redistribuyen BIOS originales en los paquetes públicos de RetroU; C-BIOS queda como alternativa libre para cartuchos. La guía explica instalación y selección por juego.

Test.3 corrige la creación de directorios para ajustes por ROM y registra ruta/etapa/errno si falla una escritura. MSX/MSX2/GBA/SNES usan el catálogo y las imágenes del repositorio oficial GitHub de thumbnails, como N64. Un lote de descargas completamente fallido conserva la caché; se evita solicitar un URL por juego cuando falta el catálogo. Las apps Libretro añaden un observador acotado en `retrou_ui_<app>.log` para localizar el bloqueo compartido durante descargas. El usuario confirmó AS-9/MSX-8 y el guardado por ROM en Cemu/WUHB después de eliminar la espera entre UI y cargador de imágenes; la ronda posterior está confirmada en WUHB/Aroma; La validación RPX/Tiramisu se descartó por decisión del usuario.

La corrección FB-COLOR-1 interpreta XRGB8888 como entero nativo, tanto en el juego como al generar miniaturas. Evita el desplazamiento de canales que producía tinte cian en FBNeo. Las ramas RGB565 se conservan. Los colores y las miniaturas se confirmaron en la ronda posterior WUHB/Aroma; los juegos Pocket necesitan además las BIOS propias indicadas en la guía. Las pruebas solicitadas se limitan a WUHB/Aroma.

La corrección AS-10 de descargas FBNeo usa índices GitHub por tipo y familia, compartiendo las consultas de CPS-1/2/3. Las imágenes y la información se obtienen de las fuentes disponibles, conservando archivos previos ante errores. La guía detalla qué campos publica cada catálogo; homebrew y variantes pueden carecer de recursos. Descargas confirmadas por el usuario en Wii U WUHB/Aroma; La validación RPX/Tiramisu se descartó.

## Estado

- **Apps nativas Wii U**: `native/` — NES (fceumm), SNES (snes9x) y GBA
  (mgba), compiladas como WUHB independientes con WUT/GX2.
- **Referencia RetroArch**: `docs/retroarch-reference.md` (historia técnica,
  sin usar RetroArch como base del frontend).
- **Branding**: `assets/icon.png`, `assets/tv-splash.png`, `assets/drc-splash.png`.
  Por consola: `assets/console/<consola>/` (generados con
  `tools/generate_console_assets.py`).
- **N64**: el frontend de RetroU enlaza la copia versionada de RetroU64.
  `bash native/build-retrou-n64.sh` prepara WUHB y RPX en
  `dist/wiiu/apps/RetroN64U/`. El log de la interfaz queda en
  `sd:/retrou/logs/n64/retrou_rpx.log`. Las compilaciones de diagnóstico
  generan sus propios archivos. [Integración y pruebas](docs/retrou64-integration.md).
- **Mapeo de controles GX2**: editor estilo r64 por acción del core, con varias
  asignaciones por acción, `Y Add`, `X Unmap`, `- Reset`, captura con cuenta atrás
  y persistencia explícita de acciones `none` en `control-map.conf` formato `v2`.
  El menú de
  partida permite ajustar cada ROM; hay tres perfiles por dispositivo y consola.
  HOME abre el menú rápido durante una ROM; desde la biblioteca y Ajustes
  abre el menú HOME de Wii U. El menú rápido ofrece «Cerrar aplicación».
- **Guardados y Assets**: cuatro slots de savestate con miniatura, SRAM al
  abrir/guardar/salir y descargas separadas de portadas y backdrops con
  progreso de imágenes realmente pendientes, conteo de fallos, búsqueda en el
  índice de nombres de Libretro, cola para solicitudes durante la actualización
  de metadata y actualización de portadas visibles al terminar.
  El usuario confirmó estas funciones y el cierre con descargas activas en
  hardware (AS-6).
- **Audio GBA**: mGBA genera muestras a 65 536 Hz. La conversión lineal a
  32 000 Hz de AUD-1 no eliminó el ruido en hardware. AUD-2 solicita una salida
  de 48 000 Hz y usa remuestreo sinc con paso bajo; el usuario confirmó que
  funciona en Wii U el 2026-11-20.
  El log registra la frecuencia y el formato obtenidos del dispositivo.
- **Salida de audio**: Sonido permite elegir frecuencia automática, 32 000 o
  48 000 Hz y búfer de 512, 1024 o 2048 muestras. Se guarda por consola en
  `sd:/retrou/config/<consola>/audio.conf` y se aplica al reiniciar esa app
  (AUD-3, confirmado en Wii U). La WUHB de N64 usa audio AX propio y no lee
  este archivo.
- **Salida de pantalla**: Vídeo permite elegir TV + GamePad, solo TV o solo
  GamePad en NES/SNES/GBA. Cada app guarda la elección en su `video.conf`;
  las configuraciones previas de tres valores conservan ambas pantallas.
  El usuario confirmó los tres modos en Wii U (UI-11).
- **Biblioteca GX2**: vistas cards, lista y carrusel; las dos últimas ofrecen
  filtro alfabético con Favoritos junto a «All», navegable con L/R. El carrusel NES presenta
  portadas verticales; SNES y N64 muestran las imágenes completas en el centro
  y los laterales. El usuario confirmó el carrusel N64 en Wii U.
  `Y` cambia de vista desde la biblioteca.
  En Lista, izquierda/derecha del D-pad o stick L avanza por páginas de cinco
  juegos conservando la fila seleccionada; arriba/abajo mueve un juego (NAV-11).
  Personalizar permite activar el fondo dinámico y elegir
  su espera (0, 1, 3, 5 o 10 s; 3 s iniciales). Las
  opciones de vista se guardan por consola en `view.conf`. Las vistas fueron
  confirmadas en hardware, incluida la nueva distribución de Ajustes (UI-2).

## Estructura

```text
RetroU/
├── assets/                  icono y splashes (128x128, 1280x720, 854x480)
├── docs/
│   ├── retroarch-reference.md
│   └── ui.md
├── native/                  apps Wii U: WUT + GX2 + cores estáticos
│   ├── content/             Lato OFL (ui.ttf, ui-bold.ttf, OFL.txt)
│   └── src/
└── README.md
```

## Compilar la app nativa

En MSYS2/devkitPro:

```sh
./native/build-retrou-gx2.sh
```

Salidas:

```text
dist/wiiu/apps/RetroNESU/RetroNESU.wuhb
dist/wiiu/apps/RetroSNESU/RetroSNESU.wuhb
dist/wiiu/apps/RetroGBAU/RetroGBAU.wuhb
dist/wiiu/apps/RetroN64U/RetroN64U.wuhb
```

## Layout de SD previsto

```text
sd:/wiiu/apps/RetroNESU/RetroNESU.wuhb
sd:/wiiu/apps/RetroSNESU/RetroSNESU.wuhb
sd:/wiiu/apps/RetroGBAU/RetroGBAU.wuhb
sd:/wiiu/apps/RetroN64U/RetroN64U.wuhb
sd:/retrou/roms/<consola>/
sd:/retrou/config/<consola>/
sd:/retrou/saves/<consola>/save/
sd:/retrou/snap/<consola>/
sd:/retrou/thumbnails/<consola>/
sd:/retrou/backdrops/<consola>/
sd:/retrou/roms/n64/
sd:/retrou/shaders/n64/         caché gráfica de N64
sd:/retrou/logs/<consola>/      logs por aplicación, actual y dos anteriores
sd:/retrou/trash/n64/           respaldo del directorio anterior de N64 tras migrar
```

## Hoja de ruta

La ampliación vigente contempla **Atari 2600, Genesis/Mega Drive, Saturn y Dreamcast**. PS1 se retira del alcance. El [inventario de cores](docs/libretro-wiiu-roadmap.md) queda como referencia histórica. Atari multicore es una propuesta futura; esta ronda utiliza un solo core. N64 mantiene su motor nativo procedente de r64.

La lista canónica de tareas y su estado de verificación está en
[PENDIENTES.md](PENDIENTES.md). Una compilación correcta no equivale a una
prueba en hardware.

## Documentación

- [Referencia RetroArch](docs/retroarch-reference.md)
- [Interfaz y mando](docs/ui.md)
- [Arquitectura y ajustes](docs/settings-roadmap.md)
- [App nativa](native/README.md)
- [Validación en Wii U](docs/hardware-validation.md)

## Guías externas

- [devkitPro Wii U examples](https://github.com/devkitPro/wiiu-examples)
- [WUT](https://github.com/devkitPro/wut)
- [SDL para devkitPro](https://github.com/devkitPro/sdl)

## Verificación

El mantenedor confirmó las funciones de las cuatro apps en Wii U con Aroma,
incluidos HOME, reapertura N64, audio GBA y navegación por páginas (NAV-11).
El usuario confirmó la ronda final de las cuatro WUHB (DOC-2) y los cuatro
RPX en Tiramisu (REL-2) el 2026-11-23; véase [PENDIENTES.md](PENDIENTES.md).

FB-CAT-1 limita la clasificación FBNeo a la carpeta raíz: `retrou/roms/neogeo/`, `pocket/` o `cps/`, sin subcarpetas obligatorias. El alias Pocket `ngp_` solo se busca en `pocket/`. Romsets de otra familia o desconocidos se omiten y se registran en el log; no se mueven ni renombran. El core conserva la comprobación del contenido y BIOS al cargar. Confirmado por el usuario en Wii U WUHB/Aroma; La validación RPX/Tiramisu se descartó.

Pocket también identifica ZIP descriptivos por tamaño/CRC del cartucho, conservando el archivo original. Ver [ROMsets FBNeo, BIOS Pocket y diagnóstico](docs/fbneo-romsets.md). Paquete local de correcciones: `v0.2.1-fbneo.1`, con C-BIOS MSX integrada; no incluye BIOS originales ni juegos. Carga Pocket y audio/rendimiento CPS-3 confirmados por el usuario en Wii U WUHB/Aroma.

FBNeo añade comprobación/descarga de BIOS al iniciar y la opción manual en Assets, con validación, respaldo y cancelación. Paquete local `v0.2.1-bios.1`; ver [uso y límites](docs/fbneo-romsets.md) y [suite completa para Wii U](docs/hardware-suite-v0.2.1.md). No incluye BIOS originales ni motores PS1/Dreamcast.

La ronda v0.2.2 corrige texturas al cambiar de sistema FBNeo, añade Puño ×3/Patada ×3 asignables con tres indicadores, alinea los controles del menú rápido y descarga perfiles/BIOS MSX verificados. El puente N64 conserva pulsos breves de vibración y los detiene al pausar o salir.

Guardar/cargar en N64 conserva el menú rápido y actualiza miniaturas. Las seis apps muestran confirmaciones de estado por ranura y errores reales; NES/SNES/GBA/MSX/FBNeo verifican escritura, flush y cierre. **N64-17 y SAVE-3 confirmados por el usuario el 2026-12-02**, junto con la ronda anterior. [REL-4 descartado por el usuario](docs/hardware-release-v0.2.2.md). Esta versión no implementa netplay.


## Ampliaciones previstas — 2026-12-03

Las ampliaciones previstas son **Atari 2600, Genesis/Mega Drive, Saturn y Dreamcast**. PS1 se retira del proyecto. Se conservan las seis apps anteriores; Genesis/Mega Drive, Saturn y Dreamcast siguen previstos. v0.3.0 incorpora Atari 2600 con un solo motor, aprobado por el usuario en Wii U WUHB/Aroma el 2026-12-03. Atari multicore está autorizado como siguiente ampliación; el inventario histórico de todos los cores no define el alcance vigente. Netplay continúa en evaluación técnica.


## Atari 2600 — v0.3.0

RetroU Atari 2600 integra Stella 2014 en `codex/atari-2600`, desde main v0.2.2. WUHB/RPX: `dist/wiiu/apps/RetroAtari2600U/`; ROMs `.a26`, `.bin` y `.mvc` sin comprimir en `sd:/retrou/roms/atari2600/`. Dos mandos, switches de consola, opciones por ROM, perfiles, estados con miniaturas y confirmaciones, assets asíncronos y arte CX40 generado desde la referencia del usuario. Los cartuchos habituales no necesitan BIOS externa.

El usuario confirmó ATARI-1..8/REG-ATARI en Wii U WUHB/Aroma el 2026-12-03: [guía](docs/atari2600-usage.md) y [suite ATARI-1..8/REG-ATARI](docs/atari2600-validation.md). El release `v0.3.0` incluye siete pares WUHB/RPX, fuentes, avisos y C-BIOS MSX de fábrica. [Kaillera](docs/netplay-kaillera-review.md) permanece como posibilidad futura, sin netplay implementado.

En la rama Atari, N64 vuelve al menú rápido principal al terminar de guardar/cargar, conservando la pausa, miniaturas y confirmación. N64 aplica vibración y mandos al momento y ya no muestra «Reiniciar y aplicar». Las seis apps Libretro conservan esa acción porque su flujo actual carga las opciones guardadas al iniciar/reiniciar la ROM. El usuario confirmó también N64-18/NAV-14 el 2026-12-03; [registro de pruebas](docs/n64-menu-validation.md).

v0.4.0 agrupa Atari 2600/5200/7800 en el mismo RetroU Atari con cambio de core y un motor activo; conserva los datos de 2600.

## Atari multicore — v0.4.0

Integrado en main desde codex/atari-multicore, el mismo RetroU Atari agrupa 2600/5200/7800 con Stella 2014, a5200 y ProSystem. Conserva la carpeta de instalación y datos 2600; el catálogo Todos/sistemas cambia de motor automáticamente al abrir una ROM, con un motor activo y datos nuevos por sistema/motor. AT-MC-1..8 confirmados por el usuario en Wii U WUHB/Aroma el 2026-12-03: [guía](docs/atari-multicore-usage.md) y [pruebas AT-MC-1..8](docs/atari-multicore-validation.md). v0.4.0 es el release estable. Se conserva como incidencia conocida N64-20: aspecto/escalado N64 no se aplican al motor; su corrección se trabaja después de publicar, sin incluirla en esta versión.

Corrección posterior N64-20 en `codex/n64-video-options`: conecta aspecto y escala a la presentación nativa, con marcos centrados independientes para TV y GamePad. Original conserva la proporción interna; Ajustar respeta el aspecto elegido, Entero conserva múltiplos de píxel y Estirar llena la pantalla. No cambia el campo de visión del juego. El release v0.4.0 permanece intacto; [pruebas nuevas de vídeo N64](docs/n64-video-validation.md) pendientes en Wii U.


### Vídeo y CRT — 2026-12-08

N64 ofrece «Por defecto» en Ajustes → Vídeo. Restaura FXAA Medio, nitidez Media, bilineal desactivado, anisotropía 2× y CRT desactivado. Conserva aspecto, escala y salida de pantalla. Las instalaciones nuevas usan esa calidad; las configuraciones existentes se conservan hasta restaurarlas. CRT está disponible en las siete apps, solo sobre el juego, con líneas de barrido y viñeta ligera. Se guarda por app en `config/<sistema>/screen.conf`. No cambia partidas ni aparece en el menú rápido.

Compilación de siete pares WUHB/RPX, suite host y 16 variantes de shader CRT verificadas localmente; los nuevos valores, CRT y anisotropía requieren prueba visual en Wii U.


Rama `codex/libretro-video-filters`: NES/SNES/GBA/FBNeo incorporan Nítido/Bilineal, nitidez ajustable, FXAA opcional y «Por defecto» (Nítido y efectos desactivados), con persistencia por app. CRT sigue disponible en las siete apps. Solo afecta al juego; conserva aspecto/escala/salida y datos. Set de siete pares compilado y shader verificado; nueva tanda pendiente de Wii U. Uso y suite: `docs/video-filters.md`. No incluida en v0.7.0.
