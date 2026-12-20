# ROMsets y diagnóstico de RetroU FBNeo

Actualización de rama 2026-12-05: otras placas arcade se admiten en
`retrou/roms/neogeo/` con etiqueta Arcade, conservando las raíces Pocket/CPS.
No se añaden las otras consolas domésticas FBNeo. Véase la [instalación de
hacks, paquetes, patched, IPS y RomData](expansion-usage.md#rom-hacks-y-otras-placas-arcade--rama-del-2026-12-05).
La tabla y auditorías anteriores se conservan como historial de v0.4.0 y anteriores.

## Sistemas y formatos

| Carpeta de la SD | Contenido de esta compilación |
|---|---|
| `retrou/roms/neogeo/` | Neo Geo AES/MVS; también CD/CDZ en formatos documentados |
| `retrou/roms/pocket/` | Neo Geo Pocket y Pocket Color |
| `retrou/roms/cps/` | Capcom CPS-1, CPS-2 y CPS-3 |

Los subdirectorios organizativos son opcionales. Los ZIP arcade permanecen comprimidos y necesitan el nombre de driver de **esta revisión** de FBNeo. Un romset MAME/FB Alpha de otra versión puede compartir nombre y seguir siendo incompatible. La metadata descargada no valida el contenido ni sustituye los CRC del motor.

Pocket añade identificación por tamaño y CRC del cartucho en el directorio central ZIP. Reconoce nombres descriptivos sin cambiarlos, solo con coincidencia única del catálogo compilado. El escáner no descomprime ni verifica los bytes completos: FBNeo conserva esa validación al cargar. ZIP multidisco, cifrados, ZIP64, truncados o desconocidos no reciben identificación automática. Los 7z necesitan nombre de driver válido.

Pocket con nombre largo o prefijo `ngp_` utiliza un alias temporal abreviado en `retrou/config/fbneo/system/fbneo/pocket-cache/`; el subsistema ya añade `ngp_`. La ruta original sigue identificando favoritos, ajustes y partidas. El alias se elimina al cerrar o fallar la carga. Si existe `ngp.zip` junto al juego original también se prepara temporalmente; se recomienda la instalación siguiente.

### Cartuchos Pocket sin comprimir — v0.5.2

RetroU también acepta `.ngp` y `.ngc` (incluidas mayúsculas) dentro de
`sd:/retrou/roms/pocket/` y sus subcarpetas. Identifica el driver mediante
el tamaño y CRC32 completos, sin fiarse del nombre ni de la extensión para
distinguir Pocket de Pocket Color. Solo admite revisiones del catálogo
compilado. Un cartucho desconocido, ilegible o ambiguo se omite con toast y
detalle en `retrou/retrou_fbneo.log`; fuera de Pocket se omite por familia.

**FBNeo sigue requiriendo un archivo empaquetado.** Al abrir el cartucho,
RetroU genera un ZIP temporal sin compresión bajo `pocket-cache/`, con alias
del driver y contenido idéntico al original. El core vuelve a validar el
contenido y la BIOS. No modifica el core, renombra el cartucho ni requiere
otro motor. El ZIP y la copia temporal de BIOS adyacente se eliminan al cerrar
la ROM o fallar su carga. Los fallos de escritura no sustituyen el original.

La ruta del `.ngp`/`.ngc` permanece como identidad de favoritos, opciones,
mapas y partidas; no se utiliza el alias temporal como juego nuevo. Cambiar
manualmente el nombre, ruta o formato de una biblioteca anterior no implica
migrar automáticamente sus datos. La BIOS `ngp.zip` sigue siendo necesaria
en la ruta siguiente y conserva su comprobación/descarga habitual.

El Sonic revisado de Descargas mide 2.097.152 bytes y tiene CRC32 `356f0849`,
coincidente con `ngp_sonic`. El usuario confirmó que carga correctamente en
Cemu y Wii U WUHB/Aroma el 2026-12-06. [Pruebas restantes](pocket-raw-validation.md).

## BIOS Pocket y archivos requeridos

Instalar **las propias BIOS compatibles** en `sd:/retrou/config/fbneo/system/fbneo/ngp.zip`:

| Miembro del ZIP | Tamaño | CRC32 |
|---|---:|---|
| `SNK Neo-Geo Pocket BIOS (1998)(SNK)(en-ja).bin` | 65536 | `6232df8d` |
| `SNK Neo-Geo Pocket Color BIOS (1999)(SNK)(en-ja).bin` | 65536 | `6eeb6f40` |

No se suministran esas BIOS originales. C-BIOS incluida en el paquete es para MSX y no sirve para Pocket, Neo Geo arcade ni CPS.

Si faltan archivos exigidos, RetroU vuelve a la biblioteca con «ROMset incompleto», sin dejar activo el diagnóstico de FBNeo como si fuera un juego. `retrou/retrou_fbneo.log` enumera todos los nombres y CRC. No se desactivan comprobaciones ni se fabrican claves. En CPS-2 las claves `.key` son parte del romset; los antiguos archivos XOR no las sustituyen. Los clones pueden necesitar su ZIP padre y BIOS: no eliminarlos como copias repetidas.

Los ZIP CPS-3 con `.ccd/.img/.sub`, arte o imágenes del disco no son romsets arcade FBNeo; no se convierten cambiando la extensión.

## Colección de prueba auditada el 2026-12-02

El escáner local identifica **120 juegos: 63 Neo Geo, 10 Pocket y 47 CPS**. No equivale a 120 juegos ejecutados. Pocket Tennis tiene CRC `89410850`, distinto del esperado `4b1eed05`; queda omitido. Las BIOS Pocket y varias claves CPS-2 no están en la colección examinada.

Cuatro gráficos de `avsp.zip` y `avspu.zip` contenían dos mitades idénticas de 1 MiB: una mitad coincide con el tamaño/CRC exigido. Se corrigieron sin descargar datos, con respaldo de ambos originales en `retrou/rom-repair-backup-20261202/`. La variante USA todavía requiere `avspu.key` (`4e68e346`); Mega Man 2 requiere `megaman2.key` (`6828ed6d`). SFA2 europeo completo queda activo y su variante USA antigua e incompleta está respaldada fuera de biblioteca. Puzzle Bobble se verificó por sus trece miembros y se renombró `pbobblen.zip`.

No se encontraron ZIP con payload de ROM idéntico, incluso ignorando nombres de miembros y arte adicional. No se borraron variantes ni dependencias. Los manifiestos SHA-256 y CSV por juego están en la auditoría local `native/build/fbneo-rom-audit-20261202/`; no se distribuyen juegos.

Los 45 juegos de `roms/arcade/` son de **otras placas**, fuera del registro reducido: Konami, Data East, Sega arcade, Capcom anterior a CPS, SNK anterior a Neo Geo, Irem M92, Midway/Williams, Atari, Namco, TAD, Technos, Video System, Toaplan, Gazelle/Cave e Incredible Technologies. Ikari Warriors/Guerrilla War son de SNK pero no Neo Geo; Golden Axe/Shinobi son arcade Sega, no ROMs Mega Drive. La carpeta no modifica el sistema de una ROM.

## Audio CPS-3

La salida automática FBNeo pasa a 48 kHz (reiniciar app). La pequeña diferencia entre 48030 Hz del core y 48000 Hz se ajusta con interpolación continua de fase racional, evitando 64 taps para una deriva mínima. Ratios mayores y GBA conservan sinc; también FBNeo con salida manual 32 kHz. No se cambia la velocidad de emulación ni se salta vídeo por defecto.

Cada 300 frames se registra `FBNeo timing`: media/máximo de `retro_run`, espera de audio y cola. `retro_run` incluye la espera indicada, no es coste puro de CPU. El rendimiento final requiere medir en Wii U. Suite completa y pruebas FB-ZIP-1, FB-LOAD-1, FB-AUD-1 en [validación](hardware-validation.md).

## Descarga de BIOS FBNeo — v0.2.1-bios.1

FBNeo comprueba al iniciar las BIOS de las familias con juegos reconocidos: Neo Geo AES/MVS, CD y Pocket/Color. Las ausentes, corruptas o incompletas se descargan en segundo plano antes de las imágenes, usando la misma cola. Las BIOS válidas ya instaladas se conservan sin solicitudes de red. Solo CPS o biblioteca vacía no necesitan estas BIOS.

Ajustes → Assets añade **Descargar BIOS faltantes (A)** y **BIOS al iniciar: Sí/No**. La segunda viene activada, es independiente de la auto-descarga de imágenes y se guarda en `retrou/config/fbneo/bios.conf`. La descarga manual funciona con la automática desactivada. X cancela las descargas y la cola; esperar a que termine la cancelación antes de reintentar. La biblioteca sigue accesible; si intentas abrir un juego antes de tener su BIOS, puede informar todavía de un archivo faltante.

Origen: [Abdess/retrobios](https://github.com/Abdess/retrobios), revisión fijada `f51802ab31570675f8a5fd1d846b79d869538075`. Cada descarga tiene límite de tamaño y SHA-256 esperado; se descomprimen entradas en memoria con límites y se comprueban sus CRC reales. No se ejecutan instaladores del repositorio. Los ZIP válidos recomprimidos o con nombres internos diferentes se aceptan por contenido, no por el hash del archivo comprimido.

Instalación: `retrou/config/fbneo/system/fbneo/ngp.zip`, `neogeo.zip`, `neocdz.zip`. Antes se comprueban también `system/` y los directorios de juegos, incluidos subdirectorios. No se mezclan archivos de dos ZIP incompletos. Si se reemplaza una copia inválida, queda `.bak.n` sin sobrescribir respaldos anteriores. Un fallo de red/hash/CRC/cancelación conserva el archivo previo; no instala archivos parciales. Las imágenes y BIOS no se descargan simultáneamente. Tras un fallo se reintenta manualmente o en el siguiente arranque, sin bucle de reintentos durante la sesión.

Esta comprobación cubre las BIOS estándar requeridas; si eliges una variante opcional de BIOS desde el core, su imagen también debe estar en tu romset. Las claves y datos CPS-2 forman parte de cada juego: este gestor no los descarga como BIOS. C-BIOS MSX sigue incluida de fábrica; no se descargan automáticamente BIOS MSX originales.

Las BIOS originales **no están incluidas en los ZIP de distribución ni en las fuentes**. La [licencia del repositorio](https://github.com/Abdess/retrobios/blob/main/LICENSE) excluye esos archivos de sus términos MIT; su descarga no concede derechos nuevos. PS1 y Dreamcast quedan para sus ramas/alcances futuros, sin motores ni descargas de esos sistemas activados en esta tanda. [Suite completa de hardware](hardware-suite-v0.2.1.md).
