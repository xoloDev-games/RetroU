# RetroU MSX, FBNeo y ajustes por juego

v0.5.1 gestiona tildes y ñ en nombres de juegos
y carpetas. Si dos candidatos convergen o existe el destino, conserva los
archivos, omite los conflictivos y pide corrección manual mediante un toast;
no añade sufijos ni sobrescribe juegos. [Reglas, datos y pruebas](rom-name-normalization.md). En Wii U se confirmó
que Conker con tilde se rechaza con aviso y que la misma ROM funciona con
nombre ASCII. Se recomienda evitar caracteres especiales; la normalización
automática general, colisiones y migración siguen pendientes de hardware.

Guía de instalación y configuración. Las rondas publicadas están registradas
en PENDIENTES.md; la ampliación FBNeo del 2026-12-05 requiere validación nueva.
Las apps contienen su motor: no instalar RPX de RetroArch ni una carpeta de cores.

## Instalación y juegos

Extraer el ZIP de distribución en la raíz de la SD: las carpetas `wiiu/` y `retrou/` quedan al primer nivel. Se suministran WUHB para Aroma, RPX para Homebrew Launcher/Tiramisu y **C-BIOS libre instalada de fábrica para MSX**. No hay una descarga separada de C-BIOS. Al actualizar, combinar carpetas y conservar configuraciones, partidas, estados y juegos existentes.

### Extensiones por carpeta

Esta tabla cruza el filtro de biblioteca de RetroU con los formatos de los motores compilados; no es la lista general de todo lo que soporta Libretro. Los juegos deben pertenecer al sistema indicado. Se aceptan mayúsculas/minúsculas en las extensiones. Una extensión reconocida no garantiza que un dump, romset o BIOS sea correcto; FBNeo aún requiere pruebas de juegos.

| Sistema / app | Carpeta en la SD | Extensiones de juegos |
|---|---|---|
| NES / Famicom | `sd:/retrou/roms/nes/` | `.nes`, `.unf` |
| Famicom Disk System, en RetroU NES | `sd:/retrou/roms/nes/` | `.fds`; requiere `disksys.rom` |
| SNES | `sd:/retrou/roms/snes/` | `.sfc`, `.smc`, `.fig` |
| GBA | `sd:/retrou/roms/gba/` | `.gba` |
| Game Boy / Game Boy Color, con mGBA | `sd:/retrou/roms/gba/` | `.gb`, `.gbc`; no hay una app GB independiente |
| N64 | `sd:/retrou/roms/n64/` | `.z64`, `.n64`, `.v64` |
| MSX1 / MSX2 / MSX2+ / turboR | `sd:/retrou/roms/msx/` | Cartuchos `.rom`, `.ri`, `.mx1`, `.mx2`; discos `.dsk`; cintas `.cas`; listas `.m3u` |
| FBNeo: Neo Geo AES/MVS | `sd:/retrou/roms/neogeo/aes-mvs/` | `.zip`, `.7z` de la revisión FBNeo |
| FBNeo: Neo Geo CD/CDZ | `sd:/retrou/roms/neogeo/cd/` | `.cue` con pistas, `.ccd` con archivos asociados, `.chd`; `.m3u` para conjuntos de discos |
| FBNeo: Neo Geo Pocket monocromo | `sd:/retrou/roms/pocket/mono/` | `.zip`, `.7z` del romset FBNeo; `.ngp`/`.ngc` compatibles |
| FBNeo: Neo Geo Pocket Color | `sd:/retrou/roms/pocket/color/` | `.zip`, `.7z` del romset FBNeo; `.ngp`/`.ngc` compatibles |
| FBNeo: CPS-1 | `sd:/retrou/roms/cps/cps1/` | `.zip`, `.7z` del romset FBNeo |
| FBNeo: CPS-2 | `sd:/retrou/roms/cps/cps2/` | `.zip`, `.7z` del romset FBNeo |
| FBNeo: CPS-3 | `sd:/retrou/roms/cps/cps3/` | `.zip`, `.7z` del romset FBNeo |

Las subcarpetas `aes-mvs`, `cd`, `mono`, `color`, `cps1`, `cps2` y `cps3` organizan los juegos; también se pueden dejar directamente en `neogeo/`, `pocket/` y `cps/`, respectivamente. RetroU recorre subcarpetas, pero cada raíz limita la familia admitida: `neogeo/` acepta AES/MVS y CD/CDZ, `pocket/` solo Pocket/Color y `cps/` solo CPS-1/2/3. No es obligatorio crear subcarpetas. La búsqueda abreviada `ngp_` se permite únicamente en `pocket/`; ZIP/7z sin coincidencia exacta en el catálogo de esta revisión, o de otra familia, se omiten del listado y del contador. Se registra el motivo en `retrou/retrou_fbneo.log` (`unknown_driver`, `wrong_family` o `wrong_media`), sin mover ni renombrar archivos. Dentro de la raíz correcta, el driver determina la plataforma concreta, no el nombre de la subcarpeta. El nombre de romset validado no garantiza el contenido del ZIP: el core comprueba archivos, CRC y BIOS al cargarlo. Los descriptores CD se aceptan solo en `neogeo/`; esta corrección no inspecciona sectores de discos para identificar otras consolas. No usar carpetas nuevas `roms/fbneo/`, `roms/cps1/` o `roms/ngp/`: no son las raíces que escanea esta app.

Fuera de FBNeo, extraer ZIP/7z antes de copiar. Pocket necesita contenido compatible con el DAT FBNeo. Desde v0.5.2, RetroU identifica `.ngp`/`.ngc` por tamaño/CRC dentro de pocket/ y crea el ZIP temporal requerido por el core; el cartucho original permanece intacto. ZIP descriptivos compatibles se identifican por metadatos; 7z necesita nombre de driver válido. Véanse [comportamiento](fbneo-romsets.md#cartuchos-pocket-sin-comprimir--v052) y [pruebas pendientes](pocket-raw-validation.md). La carga de Sonic se confirmó en Cemu y Wii U WUHB/Aroma; las otras comprobaciones de la suite conservan su estado. No renombrar ZIP/7z arcade; los clones pueden necesitar también su set padre. La extensión `.bin` de una pista CD, o `.img`/`.sub` asociados a un CCD, no es una entrada de juego independiente: conservar esos archivos junto al CUE/CCD y seleccionar el descriptor. Una ISO suelta no se lista; `.unif`, `.swc`, `.bs`, `.st` y `.sgb` tampoco están expuestas por el filtro actual aunque algún motor las anuncie. No cambiar extensiones para simular conversiones.

RetroU MSX utiliza blueMSX para **MSX1, MSX2, MSX2+ y turboR**, con la máquina y firmware adecuados. Todos sus juegos van en `retrou/roms/msx/`, incluidos los de MSX2. Los cartuchos admitidos son `.rom`, `.ri`, `.mx1` y `.mx2`; disquetes `.dsk`, cintas `.cas` y listas de discos `.m3u`. Una extensión `.rom` puede corresponder a varias generaciones: renombrar el archivo no convierte el juego.

**RetroU MSX no abre ZIP ni 7z directamente en esta versión.** Extraer primero el contenido y conservar nombres/rutas de los medios que referencie un M3U. Si el archivo comprimido contiene varios discos, conservarlos juntos y usar un M3U para el conjunto. La compatibilidad de un cartucho depende de su contenido y de la máquina elegida, no del contenedor comprimido. La apertura directa de ZIP y la selección entre varios archivos internos quedan como posible ampliación; no están implementadas. Esta limitación es específica de MSX: FBNeo sí utiliza los contenedores ZIP/7z de sus romsets.

Subcarpetas permitidas hasta ocho niveles. Un juego multidisco puede tener su carpeta con M3U y medios relativos, uno por línea; comentarios comienzan con `#`. CUE debe referenciar pistas existentes mediante `FILE "pista.bin" BINARY`. La biblioteca oculta pistas y discos subordinados a CUE/M3U. RetroU comprueba referencias directas antes de cargar; el core valida el formato y contenido real. Evitar rutas absolutas y ciclos de playlists. Para CDZ seleccionar la BIOS/modelo que exponga el core; no es otra aplicación.

## Datos de MSX

Preparar **Machines** y **Databases** completos y compatibles con blueMSX dentro de:

```text
sd:/retrou/config/msx/system/Machines/
sd:/retrou/config/msx/system/Databases/
```

No basta con colocar una BIOS suelta ni solo crear directorios vacíos. Cada definición de máquina necesita sus ROMs de firmware correctas. No incluimos BIOS originales ni juegos. Véase la [documentación de blueMSX](https://docs.libretro.com/library/bluemsx/).

### C-BIOS incluida de fábrica

El ZIP de distribución incluye **C-BIOS 0.23**, de los autores del proyecto C-BIOS, obtenida de la revisión fijada de blueMSX. Al copiar `retrou/` quedan instaladas estas máquinas y las bases de datos:

```text
sd:/retrou/config/msx/system/
├─ Machines/
│  ├─ MSX - C-BIOS/      config.ini, cbios_*.rom, cbios.txt
│  ├─ MSX2 - C-BIOS/     config.ini, cbios_*.rom, cbios.txt
│  └─ MSX2+ - C-BIOS/    config.ini, cbios_*.rom, cbios.txt
└─ Databases/            msxromdb.xml, msxsysromdb.xml, msxcaswavdb.xml
```

Usar preset **Automático** para cartuchos. C-BIOS es firmware libre independiente; no es una BIOS original de fabricante ni una BIOS creada por RetroU. Esta versión sirve para cartuchos compatibles: no incluye BASIC ni firmware de discos/cintas/turboR. Sus avisos se conservan en cada `cbios.txt` y en `licenses/C-BIOS.txt`. La herramienta interna `tools/package_msx_cbios.py` prepara solo estos archivos libres; `tools/package_release.py` los integra directamente en el ZIP, con hashes en el manifiesto.

**Se recomienda añadir las BIOS propias compatibles con blueMSX** para mayor compatibilidad con los juegos que las requieran, especialmente BASIC, disco, cinta y turboR. Mantener C-BIOS instalada permite conservar la alternativa libre.

### BIOS originales aportadas por el usuario

El core también admite las máquinas y BIOS originales compatibles con blueMSX. El usuario puede aportar firmware que tenga derecho a utilizar; El ZIP público no incorpora BIOS originales de fabricantes. En la consola, MSX comprueba y descarga los archivos faltantes al iniciar (opción desactivable) y desde Ajustes → Assets → Descargar BIOS faltantes; X cancela. También se pueden instalar manualmente. Redistribuir un archivo requiere verificar la autorización correspondiente: que figure en una descarga de Internet o junto a un emulador no acredita por sí solo ese permiso. C-BIOS se conserva como alternativa libre para cartuchos.

Instalar el árbol de máquinas blueMSX conservando exactamente las rutas de sus `config.ini`. Ejemplo de ubicación para la definición estándar MSX2:

```text
sd:/retrou/config/msx/system/Machines/MSX2/config.ini
sd:/retrou/config/msx/system/Machines/Shared Roms/MSX2.rom
sd:/retrou/config/msx/system/Machines/Shared Roms/MSX2EXT.rom
sd:/retrou/config/msx/system/Databases/
```

Estos son ejemplos de rutas, no una lista completa de firmware: cada máquina puede referenciar también ROM de disco, música u otros componentes. Copiar todos los archivos que exige su definición compatible. Para MSX, MSX2+ o turboR, conservar sus correspondientes directorios de máquina y archivos compartidos. No colocar una BIOS suelta en `system/` ni en la carpeta de juegos; no sustituye `Machines/<máquina>/config.ini`. Combinar las carpetas sin eliminar las máquinas C-BIOS.

En la ROM seleccionada, abrir **+ → Este juego → Preset de máquina** y elegir MSX, MSX2, MSX2+ o turboR según el juego y la máquina instalada; iniciar la ROM o usar **Reiniciar y aplicar** si ya estaba abierta. **Automático** deja elegir al core y puede recurrir a C-BIOS si falta la máquina original. Discos, cintas y programas BASIC requieren la máquina y el firmware que les correspondan; no basta con el paquete C-BIOS de cartuchos. Probar una BIOS original puede ayudar a comparar compatibilidad, pero no constituye una corrección demostrada de los bloqueos reportados.

No se exige un archivo manual por juego. Seleccionar la ROM → **+ → Este juego** → preset Automático/MSX/MSX2/MSX2+/turboR. Automático deja decidir al motor; si un juego requiere otra máquina, guardar la excepción. Las demás opciones que publica blueMSX aparecen debajo. Durante la partida: HOME → Ajustes → **Abrir teclado virtual**. El teclado propio de blueMSX usa el mando y Select alterna su visibilidad. X/Y/R pueden enviar Espacio, Enter, F1..F5 o Escape por ROM; soltar el botón suelta la tecla. HOME queda reservado para RetroU. Para M3U con varios discos, **Disco n / total** cambia el medio con expulsión e inserción.

## Datos y navegación FBNeo

### ROM hacks y otras placas arcade — rama del 2026-12-05

Esta ampliación y las correcciones de input/audio requieren pruebas nuevas
en Wii U; no modifican el release estable v0.4.0. Los juegos con driver
compilado se instalan así, tanto originales como hacks:

| Familia | Carpeta de la SD |
|---|---|
| Neo Geo AES/MVS y otras placas arcade (Sega arcade, Konami, Irem, Taito, etc.) | `sd:/retrou/roms/neogeo/` |
| Neo Geo Pocket y Color | `sd:/retrou/roms/pocket/` |
| CPS-1, CPS-2 y CPS-3 | `sd:/retrou/roms/cps/` |

Las subcarpetas son opcionales; no se exige una carpeta `hacks`. La ubicación
`neogeo` se comparte con otros arcade, pero la app conserva su identificación
**Arcade**, sus datos y su número de mandos; no los trata como hardware Neo Geo.
La barra pasa a **Todos / Neo Geo–Arcade / Pocket / CPS**. No se incorporan las
otras consolas domésticas que también emula FBNeo. Hasta cuatro puertos
físicos, aunque un driver anuncie más jugadores. Un driver compilado no
garantiza velocidad completa ni que sus variantes experimentales sean jugables.

**Conservar el nombre de romset del driver y su contenido compatible.** Los
clones pueden necesitar el ZIP padre y BIOS. No eliminarlos como duplicados.
Un hack no necesita una BIOS distinta solo por ser hack. Los metadatos de
portada no validan el contenido del juego.

Algunos ZIP descargados son paquetes con versiones para FBNeo, MAME y MiSTer.
Extraer del paquete los ZIP de **FBNeo/roms/** y copiar esos ZIP a la carpeta
correspondiente; mantener comprimidos los romsets finales. No copiar el ZIP
exterior como si fuera un juego, ni ejecutar scripts del paquete para usar RetroU.

Ejemplos auditados: `mshex.zip` (Marvel Super Heroes EX USA), `mshexj.zip`
(Japón), `sfa3max.zip` y `sfz3dup.zip` van en `roms/cps/`. El paquete examinado
llamaba `mshexu.zip` al set USA: sus 21 miembros requeridos coinciden por tamaño
y CRC con `mshex`; solo en ese caso se ajustó el nombre de la copia. Renombrar
no convierte un set incompatible: el `usf2t.zip` examinado usa otra revisión y
organización que el driver `usf2u` RC8.

Pocket admite ZIP descriptivos cuando identifica el cartucho de forma única
por tamaño/CRC; arcade y CPS usan nombres de driver. Si la biblioteca omite
archivos, muestra un toast durante siete segundos con el número de juegos
omitidos y la ruta del log. `sd:/retrou/retrou_fbneo.log` registra cada archivo
omitido con su ruta y motivo, sin el límite de 32 resúmenes en memoria.
Solo sugiere otro nombre si todo el conjunto de
metadatos coincide inequívocamente. No renombra ni ejecuta archivos por esa
sugerencia; FBNeo valida los datos reales al abrir.

Para parches de un juego soportado sin driver propio, activar **Allow patched
romsets** en sus opciones. El core ofrece estos métodos:

* ZIP modificado en `sd:/retrou/config/fbneo/system/fbneo/patched/`. Mantener
  el nombre del romset base y los nombres/tamaños internos requeridos; permite
  CRC diferentes. Iniciar el romset base original desde `roms/`.
* IPS y su `.dat` en `sd:/retrou/config/fbneo/system/fbneo/ips/`, conservando
  los subdirectorios del autor. Elegir **IPS Patch** en Ajustes del juego y
  volver a iniciar o usar Reiniciar y aplicar.
* RomData y su `.dat` en `sd:/retrou/config/fbneo/system/fbneo/romdata/`,
  conservando su estructura. Elegir **RomData** y volver a iniciar o usar
  Reiniciar y aplicar.

En los tres casos se inicia el set base y el core aplica la sustitución.
Copiar un ZIP desconocido a `patched` no resuelve cambios de placa o formatos
que necesitan otro driver. Algunas opciones aparecen después de cargar.
Ver [documentación oficial](https://docs.libretro.com/library/fbneo/#how-can-i-run-that-romhack-i-found).

Las otras placas pueden requerir BIOS/sets auxiliares propios compatibles:
instalarlos con sus nombres de driver en
`sd:/retrou/config/fbneo/system/fbneo/`. El mensaje de ROMset incompleto y el
log indican qué falta. La descarga integrada sigue cubriendo las BIOS SNK
documentadas abajo; no descarga automáticamente todas las BIOS arcade.

```text
sd:/retrou/config/fbneo/system/fbneo/neogeo.zip    BIOS Neo Geo AES/MVS
sd:/retrou/config/fbneo/system/fbneo/neocdz.zip    BIOS Neo Geo CD/CDZ
sd:/retrou/config/fbneo/system/fbneo/ngp.zip       BIOS Pocket/Color
```

El directorio padre `system/` se entrega al core. Instalar los archivos BIOS propios como los ZIP anteriores, con el contenido que exige el DAT de la revisión. `ngp.zip` contiene las BIOS Pocket monocroma/Color; no es un juego. No extraer ni renombrar estos ZIP ni colocarlos en `roms/`. Las BIOS originales SNK no están incluidas; C-BIOS de MSX no las sustituye. Los archivos de programa, sonido, gráficos y claves CPS que exija un driver pertenecen a su romset, en `roms/cps/`, no a un ZIP BIOS genérico adicional. Consultar el DAT de la revisión fijada y la [guía FBNeo](https://docs.libretro.com/library/fbneo/).

La barra **Todos / Neo Geo / Pocket / CPS** es circular. ZL/ZR cambia categoría en Cards, Lista y Carrusel; L/R también la cambia en Cards. En Lista/Carrusel L/R conserva las letras. D-pad arriba desde el primer juego entra en la barra; izquierda/derecha cambia categoría, abajo/A vuelve al catálogo. Touch actúa al soltar. Al cambiar de sistema la letra vuelve a All y se selecciona el primer juego, conservando vista. Cada entrada muestra su plataforma; CPS se identifica por el driver, no por carpetas adicionales.

Mandos: Pocket un puerto, MSX dos; FBNeo utiliza el número del driver (hasta cuatro). Las asignaciones de puertos se guardan en `config/fbneo/ports.conf`. Start y moneda pertenecen al juego. En el editor durante la partida se usan las descripciones reales del core; antes de cargar son nombres Retropad genéricos. La configuración Neo Geo (AES/MVS, BIOS, DIP, etc.) solo muestra lo que ofrece el core; las opciones DIP de un juego pueden aparecer después de cargarlo.

## Otras BIOS propias

- Famicom Disk System: `sd:/retrou/config/nes/system/disksys.rom`.
- mGBA, opcional según el modelo y sus opciones: `sd:/retrou/config/gba/system/gba_bios.bin`, `gb_bios.bin`, `gbc_bios.bin` o `sgb_bios.bin`.

Los archivos deben contener el firmware esperado; renombrar una BIOS distinta no la convierte. NES por cartucho, SNES y N64 no requieren una BIOS externa para el uso habitual descrito aquí. Solo C-BIOS libre se suministra en el paquete.

## Carátulas, fondos e información de FBNeo

Las descargas usan los repositorios oficiales de Libretro por familia: Neo Geo, Neo Geo CD, Pocket y Pocket Color; CPS-1/2/3 comparten el catálogo FBNeo Arcade. Se consultan índices separados de portadas y capturas, con caché compartida por fuente durante cada lote. No cambiar los nombres de los ZIP para buscar una imagen: RetroU utiliza el título reconocido del driver.

Puede faltar una imagen o información individual, especialmente de homebrew, prototipos o variantes. El [DAT arcade de Libretro](https://github.com/libretro/libretro-database/blob/master/metadat/fbneo-split/FBNeo%20-%20Arcade%20Games.dat) proporciona años; en las fuentes verificadas no hay DAT arcade individual de desarrollador/género. Pocket y Color sí publican sus DATs de desarrollador, género y año. Neo Geo CD no dispone de esos campos en las rutas consultadas. No se rellenan campos inventados ni se confunde editor con desarrollador.

La información se guarda bajo `sd:/retrou/metadata/`; el año arcade usa `fbneo-releaseyear.dat`. Una descarga fallida conserva el archivo previo. Los nombres equivalentes por puntuación pueden compartir información, pero no se asignan datos de variantes con valores contradictorios ni se transfieren datos arcade a CD. La disponibilidad de assets es independiente de tener instalada la BIOS para ejecutar el juego.

## Este juego en las seis apps

Desde biblioteca, + abre los ajustes generales existentes y **Este juego** identifica la ROM seleccionada. Desde HOME durante partida solo se accede a la configuración del juego activo. Se guardan excepciones automáticamente en:

`sd:/retrou/config/<app>/rom-options/<hash>.conf`

La base es `core-options.conf` (opciones `core.<clave>`, si existe), los defaults del core y los ajustes generales de imagen/mandos. Se aplica preset y después excepciones. «General» elimina la excepción. Los mapas antiguos `rom-maps/` se leen hasta la primera modificación de esa ROM: desde entonces se guardan diferencias respecto al mapa general. No se borran archivos históricos, favoritos, SRAM ni estados. **Restablecer ajustes de este juego** elimina excepciones y devuelve la herencia; no borra partidas. El flujo actual de opciones del core en las apps Libretro aplica los cambios guardados al iniciar de nuevo o con **Reiniciar y aplicar**. N64 aplica vibración y mandos al momento y no ofrece esa acción redundante. Al salir se restaura la configuración general.

Tema, biblioteca, salida TV/GamePad y frecuencia/búfer de audio son generales. Los cuatro slots siguen disponibles cuando el motor permite serializar. MSX/FBNeo separan guardados por plataforma e identidad de ruta para evitar colisiones de títulos; los guardados de las cuatro apps originales conservan sus rutas.

## Vibración N64

Ajustes → Controles → seleccionar Mando 1..4 → **Vibración mando n** cambia la preferencia general. + → Este juego o HOME → Ajustes permite General/Sí/No por puerto. Se usa el Rumble Pak del motor con su comportamiento original de Controller Pak; no se inventa vibración en juegos sin soporte. Se detiene al pausar, desconectar, reasignar y cerrar. Los estados antiguos se conservan.

Todas estas funciones deben pasar la [suite de hardware](hardware-validation.md) antes de declararse estables.

## Descargas y diagnóstico de test.3

MSX/MSX2/GBA/SNES consultan el catálogo y los PNG del repositorio oficial `libretro-thumbnails` de GitHub; N64 conserva esa ruta. Si no se dispone de un catálogo válido o cacheado, la app informa del fallo sin probar miles de nombres a ciegas. Un título sin coincidencia puede necesitar un nombre canónico o carecer de carátula: no todos los fallos son de conexión. Un reemplazo fallido conserva la imagen anterior y un lote sin portadas nuevas no provoca un refresco de caché. La metadata sigue actualizándose al inicio incluso con auto-descarga de imágenes desactivada.

Si la UI deja de responder, conservar `sd:/retrou/retrou_ui_<app>.log`, el log por app y el compartido, además del log de Cemu si se usó. El observador independiente registra etapas/frame/input/descarga de manera acotada y no fuerza reinicios ni cambia el control del juego. En Cemu no se usa el menú del sistema Wii U como comprobación. El guardado por ROM crea solo los directorios ausentes a partir del ancestro existente más cercano; un fallo deja ruta, etapa y errno en el log. Mantener backups y datos anteriores al actualizar.

## Diagnóstico de ROMsets FBNeo

Ver [ROMsets FBNeo](fbneo-romsets.md) para nombres largos Pocket, BIOS exactas, claves CPS-2, otras placas arcade y audio CPS-3. La identificación Pocket ZIP no depende de metadata descargada. Un título visible no demuestra que estén presentes todas sus dependencias.

## Descarga de BIOS FBNeo — v0.2.1-bios.1

FBNeo comprueba al iniciar las BIOS de las familias con juegos reconocidos: Neo Geo AES/MVS, CD y Pocket/Color. Las ausentes, corruptas o incompletas se descargan en segundo plano antes de las imágenes, usando la misma cola. Las BIOS válidas ya instaladas se conservan sin solicitudes de red. Solo CPS o biblioteca vacía no necesitan estas BIOS.

Ajustes → Assets añade **Descargar BIOS faltantes (A)** y **BIOS al iniciar: Sí/No**. La segunda viene activada, es independiente de la auto-descarga de imágenes y se guarda en `retrou/config/fbneo/bios.conf`. La descarga manual funciona con la automática desactivada. X cancela las descargas y la cola; esperar a que termine la cancelación antes de reintentar. La biblioteca sigue accesible; si intentas abrir un juego antes de tener su BIOS, puede informar todavía de un archivo faltante.

Origen: [Abdess/retrobios](https://github.com/Abdess/retrobios), revisión fijada `f51802ab31570675f8a5fd1d846b79d869538075`. Cada descarga tiene límite de tamaño y SHA-256 esperado; se descomprimen entradas en memoria con límites y se comprueban sus CRC reales. No se ejecutan instaladores del repositorio. Los ZIP válidos recomprimidos o con nombres internos diferentes se aceptan por contenido, no por el hash del archivo comprimido.

Instalación: `retrou/config/fbneo/system/fbneo/ngp.zip`, `neogeo.zip`, `neocdz.zip`. Antes se comprueban también `system/` y los directorios de juegos, incluidos subdirectorios. No se mezclan archivos de dos ZIP incompletos. Si se reemplaza una copia inválida, queda `.bak.n` sin sobrescribir respaldos anteriores. Un fallo de red/hash/CRC/cancelación conserva el archivo previo; no instala archivos parciales. Las imágenes y BIOS no se descargan simultáneamente. Tras un fallo se reintenta manualmente o en el siguiente arranque, sin bucle de reintentos durante la sesión.

Esta comprobación cubre las BIOS estándar requeridas; si eliges una variante opcional de BIOS desde el core, su imagen también debe estar en tu romset. Las claves y datos CPS-2 forman parte de cada juego: este gestor no los descarga como BIOS. C-BIOS MSX sigue incluida de fábrica; no se descargan automáticamente BIOS MSX originales.

Las BIOS originales **no están incluidas en los ZIP de distribución ni en las fuentes**. La [licencia del repositorio](https://github.com/Abdess/retrobios/blob/main/LICENSE) excluye esos archivos de sus términos MIT; su descarga no concede derechos nuevos. PS1 y Dreamcast quedan para sus ramas/alcances futuros, sin motores ni descargas de esos sistemas activados en esta tanda. [Suite completa de hardware](hardware-suite-v0.2.1.md).

### Actualización de BIOS MSX y controles

El catálogo fijado de RetroBIOS instala las referencias completas de los perfiles **MSX, MSX2, MSX2+ y MSXturboR** de nuestra revisión de blueMSX, incluidas ROMs de disco/música cuando el perfil las requiere. Destino: `sd:/retrou/config/msx/system/Machines/Shared Roms/`; las configuraciones se sitúan en `Machines/<perfil>/config.ini` y las bases en `Databases/`. Se verifican SHA-256 y límites antes de instalar. Un archivo reemplazado conserva su copia `.bak.n`; las configuraciones de máquina existentes no se reemplazan. C-BIOS permanece intacta y sigue incluida en el ZIP. Si faltan componentes o falla la red, reintentar desde Assets; un perfil explícito incompleto se rechaza antes de iniciar el motor, indicando la referencia faltante. La compilación/distribución no descarga ni empaqueta ese firmware.

Durante una ROM, **HOME → Ajustes → Controles** permite asignar puertos, cambiar orden y mapear con el flujo de Ajustes principales. Guarda excepciones para esa ROM; al cerrar se restauran generales. En FBNeo se añaden **Puño ×3** y **Patada ×3**, inicialmente sin asignar. A/Y/X operan igual que en otras acciones; se iluminan los tres botones del combo seleccionado. El efecto depende de que el driver FBNeo ofrezca esa macro de lucha. No son secuencias ni autofire.
