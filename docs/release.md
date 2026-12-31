# RetroU v0.13.0 — RetroNet: juego online con descubrimiento de salas

Release estable con **RetroNet** (retronet.xolodev.dev): lobby HTTPS con
descubrimiento de salas, Crear sala (abierta o personalizada con código y
contraseña opcional), Partida rápida por sistema + hash de ROM con
auto-lanzamiento, Partida personalizada, preflight, Diagnóstico e Invitar, y
relay WebSocket de respaldo. Disponible en **NES, SNES y FBNeo**; el TCP/UPnP
clásico (NES/SNES) y el TCP multi-peer (FBNeo) siguen en Avanzadas. En FBNeo,
multi-peer RetroNet con filtro `neogeo`/`pocket`/`cps`, autoasignación de
puertos/slots, unión en caliente, expulsión con remap y detección de desync.
Validado por el usuario en Cemu con dos instancias WUHB (NES/SNES y FBNeo:
Partida rápida, 2 y 4 jugadores, sin tirones); sin prueba física Wii U
todavía. Compilar con `bash native/build-retrou.sh` (más
`bash native/build-retrou-n64.sh` para N64) y empaquetar con
`python tools/package_release.py --version v0.13.0 --stable`.
[Validación](netplay-validation.md) · [Registro](hardware-release-v0.13.0.md) ·
[Notas](release-notes-v0.13.0.md).

# RetroU v0.12.0 — juego online NES/SNES/FBNeo (histórico)

Release estable con juego online para NES, SNES y FBNeo. Conserva el netplay v6
de NES/SNES de v0.11.0 (salas 2P, unión en caliente, savestates compartidos,
SRAM online, UPnP/NAT-PMP, diagnóstico de red y cancelación de sala con X 3 s)
y añade el multi-peer de FBNeo: hasta 6 jugadores según el driver, 4 puertos
locales estáticos, reparto dinámico de slots según puertos ocupados, unión en
caliente con sincronización de estado (mismo endianness), espectador único,
expulsión con remap en caliente sin desplazar slots, menú rápido online,
validación de handshake/ROM/contraseña, detección de desync y paso fijo de 1
frame por frame de red. FBNeo validado en Cemu multi-instancia (host+guests);
sin prueba física Wii U↔Wii U por falta de segunda consola. Compilar con
`bash native/build-retrou.sh` y empaquetar con
`python tools/package_release.py --version v0.12.0 --stable`.
[Validación](netplay-validation.md) · [Registro](hardware-release-v0.12.0.md) ·
[Notas](release-notes-v0.12.0.md).

# RetroU v0.11.0 — juego online NES/SNES (histórico)

Primer release estable con juego online para NES y SNES. Basado en v0.10.1 e
incluye netplay TCP (Cemu host + Wii U WUHB/Aroma guest), salas de hasta 2
jugadores, unión en caliente, sincronización, savestates compartidos, SRAM
online con checkpoints/respaldos, perfil/trucos online, retardo automático
(mínimo 3 frames y filtrado por menor RTT del handshake), SNES en modo
delay-only con reloj real y correcciones de estabilidad. Añade la Fase 5
(UPnP IGD/NAT-PMP, diagnóstico de red, IP pública/puerto externo en Invitar)
y la cancelación de sala armada manteniendo X 3 s (host/guest). NET-1..NET-8
confirmados por el usuario en Cemu/Wii U el 2026-12-23; NAT-PMP fallback e
invitado externo por IP pública quedan para validación en producción.
Compilar con `bash native/build-retrou.sh` y empaquetar con
`python tools/package_release.py --version v0.11.0 --stable`.
[Validación](netplay-validation.md) · [Registro](hardware-release-v0.11.0.md) ·
[Notas](release-notes-v0.11.0.md).

# RetroU v0.10.1 — corrección del actualizador

Descomprime `RetroU-v0.10.1.zip` en la raíz de la SD y combina `wiiu/` y
`retrou/` con tus datos. Incluye siete WUHB y siete RPX (también como archivos
individuales), C-BIOS libre para MSX, créditos, licencias y fuentes.

La aplicación en uso no puede reemplazar su archivo: desde v0.10.1 se omite al
actualizar (ZIP o archivo por archivo) y se avisa; se actualiza abriendo otra
app. Incluye todo lo de v0.10.0 (volumen hasta 180 %, versión visible, búsqueda
sin tildes, orden de mandos con X/B, ilustraciones por tipo de mando y
actualizador con assets individuales). Compilar con `bash native/build-retrou.sh`
y empaquetar con `python tools/package_release.py --version v0.10.1 --stable`.
[Novedades](release-notes-v0.10.1.md) · [Validación](hardware-release-v0.10.1.md)
· [Actualizador](updater.md) · [Migración N64](n64-data-migration-plan.md).

# RetroU v0.10.0 — volumen, títulos, mandos y actualizador (histórico)

Descomprime `RetroU-v0.10.0.zip` en la raíz de la SD y combina `wiiu/` y
`retrou/` con tus datos. Incluye siete WUHB y siete RPX (también publicados
como archivos individuales), C-BIOS libre para MSX, créditos, licencias y
fuentes.

Volumen del juego hasta 180 % con saturación y aviso, versión visible en
Ajustes, búsqueda sin tildes ni signos, alias de metadata y preferencia
regional para portadas, X/B en el orden de mandos e ilustraciones por tipo de
mando. El actualizador corrige el falso «ZIP corrupto» y el timeout de
descarga, y ofrece actualizar todo (ZIP o archivo por archivo) o elegir
aplicaciones, también no instaladas.

**Desde v0.9.0 la primera actualización se copia a la SD a mano**: el
actualizador de v0.9.0 es anterior a las correcciones. Compilar con
`bash native/build-retrou.sh` y empaquetar con
`python tools/package_release.py --version v0.10.0 --stable`.
[Novedades](release-notes-v0.10.0.md) · [Validación](hardware-release-v0.10.0.md)
· [Actualizador](updater.md) · [Vídeo/CRT](video-filters.md) · [Migración N64](n64-data-migration-plan.md).

# RetroU v0.9.0 — reinicio, actualizador y GB/GBC (histórico)

Descomprime `RetroU-v0.9.0.zip` en la raíz de la SD y combina `wiiu/` y
`retrou/` con tus datos, o actualiza desde la consola con Ajustes → SISTEMA.
Incluye siete WUHB, siete RPX, C-BIOS libre para MSX, créditos, licencias y
fuentes.

El menú rápido ofrece «Reiniciar» antes de «Salir del juego» en las siete
aplicaciones. RetroU GBA ejecuta `.gb` y `.gbc` con portadas y datos propios.
El actualizador solo acepta releases estables y repara una instalación
interrumpida al arrancar. Compilar con `bash native/build-retrou.sh` y
empaquetar con `python tools/package_release.py --version v0.9.0 --stable`.
[Novedades](release-notes-v0.9.0.md) · [Validación](hardware-release-v0.9.0.md)
· [Actualizador](updater.md) · [GB/GBC](gba-gb.md) · [Migración N64](n64-data-migration-plan.md).

# RetroU v0.8.0 — RetroU64 (histórico)

Descomprime `RetroU-v0.8.0.zip` en la raíz de la SD y combina las carpetas
`wiiu/` y `retrou/` con tus datos. Incluye siete WUHB, siete RPX,
C-BIOS libre para MSX, créditos y licencias.

RetroU64 usa `sd:/retrou/roms/n64/`. Si encuentra datos de la instalación N64
anterior, conserva un respaldo en `sd:/retrou/trash/`. Usa
`bash native/build-retrou.sh` para compilar las siete apps desde el repositorio.
[Novedades](release-notes-v0.8.0.md) · [Migración N64](n64-data-migration-plan.md).

# RetroU v0.5.2 — Pocket sin comprimir (histórico)

Release oficial: https://github.com/xoloDev-games/RetroU/releases/tag/v0.5.2,
bajo xoloDev-games. Descomprimir `RetroU-v0.5.2.zip` directamente en la raíz
de la SD, combinando `wiiu/` y `retrou/` y conservando tus datos y BIOS propias.
Incluye siete WUHB, siete RPX, C-BIOS libre, fuentes de nueve motores, licencias
y SHA-256; sin juegos ni BIOS originales de fabricantes.

Pocket acepta `.ngp`/`.ngc` compatibles en `sd:/retrou/roms/pocket/`.
RetroU identifica el cartucho y prepara el ZIP temporal requerido por FBNeo.
Sonic `.ngc` carga en Cemu y Wii U WUHB/Aroma según confirmación del usuario.
Pruebas de Pocket monocromo, datos/temporales y regresión de ejecución siguen
pendientes; ROM-3/4/5 mantienen su estado separado. RPX físico descartado.

Reconstruir motores y stage_apps como se indica abajo; empaquetar con
`python tools/package_release.py --version v0.5.2 --stable`.
[Novedades](release-notes-v0.5.2.md), [validación](hardware-release-v0.5.2.md)
y [suite restante](pocket-raw-validation.md).

---

# RetroU v0.5.1 — nombres de ROMs (histórico)

Release oficial: https://github.com/xoloDev-games/RetroU/releases/tag/v0.5.1,
bajo xoloDev-games. Descomprimir `RetroU-v0.5.1.zip` en la raíz de la SD,
combinando `wiiu/` y `retrou/` y conservando tus ROMs, partidas y BIOS propias.
Incluye siete WUHB, siete RPX, C-BIOS libre integrada, fuentes correspondientes
de nueve motores, licencias y hashes; sin juegos ni BIOS originales.

Conker latino funciona con nombre ASCII en Wii U WUHB/Aroma. Con tilde la
ruta problemática se rechaza con aviso para revisar el log. Se recomienda
evitar caracteres especiales. La normalización automática general,
colisiones y migración de datos (ROM-3/4/5) siguen pendientes de hardware.
RPX/Tiramisu se genera; sus pruebas fueron descartadas (REL-4).

Reconstrucción: seguir los comandos de motores y stage_apps de abajo;
empaquetar con `python tools/package_release.py --version v0.5.1 --stable`.
El manifiesto identifica revisión, binarios y límites de validación.
[Novedades](release-notes-v0.5.1.md), [resultado físico](hardware-release-v0.5.1.md)
y [suite pendiente](rom-name-normalization.md).

---

# RetroU v0.5.0 — FBNeo arcade y vídeo N64 (histórico)

Release oficial: https://github.com/xoloDev-games/RetroU/releases/tag/v0.5.0,
bajo xoloDev-games. Descomprimir `RetroU-v0.5.0.zip` directamente en la raíz
de la SD, combinando `wiiu/` y `retrou/` y conservando ROMs, partidas,
configuración y BIOS propias. Copiar ambas carpetas para instalar también
la C-BIOS libre de MSX, sin ZIP adicional.

Incluye siete WUHB y siete RPX: NES, SNES, GBA, N64, MSX, FBNeo y Atari
multicore 2600/5200/7800. Las nuevas mejoras FBNeo y aspecto/escalado N64
están confirmadas en Wii U WUHB/Aroma el 2026-12-05. RPX se genera para
Homebrew Launcher/Tiramisu, pero sus pruebas físicas fueron descartadas.

FBNeo: arcade adicional y Neo Geo en `sd:/retrou/roms/neogeo/`, Pocket/Color
en `sd:/retrou/roms/pocket/`, CPS-1/2/3 en `sd:/retrou/roms/cps/`.
Conservar nombres de los sets, ZIP/7z y dependencias compatibles con el core;
un renombrado no convierte una revisión incompatible. El toast de omisiones
remite a `sd:/retrou/retrou_fbneo.log`, con ruta/motivo por archivo.
Resto de formatos, hacks y BIOS en [la guía](expansion-usage.md), Atari en
[su guía multicore](atari-multicore-usage.md).

`RetroU-v0.5.0-sources.zip` contiene las fuentes correspondientes de nueve
motores y dependencias/avisos necesarios. `build-manifest.json` registra la
revisión y los binarios; `SHA256SUMS.txt` verifica ambos ZIP. No incluye juegos
ni BIOS originales. Se mantienen C-BIOS MSX y Altirra 5200 OS libres.

```sh
bash native/cores/build-static-cores.sh
# r64 histórico: el motor actual se compila con native/build-retrou.sh
/opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --target stage_apps -j4
python tools/package_release.py --version v0.5.0 --stable
```

[Novedades](release-notes-v0.5.0.md) y [validación](hardware-release-v0.5.0.md).
Sin pruebas WUHB pendientes de esta ronda.

---

# RetroU v0.4.0 — Atari multicore (histórico)

Release oficial: https://github.com/xoloDev-games/RetroU/releases/tag/v0.4.0, bajo xoloDev-games. Siete apps, con una sola RetroU Atari para 2600/5200/7800 y cambio de motor. Instalar descomprimiendo `RetroU-v0.4.0.zip` en la raíz de la SD, combinando `wiiu/` y `retrou/` y conservando datos y BIOS propias. Atari sigue en `wiiu/apps/RetroAtari2600U/`, con nombre visible RetroU Atari, para actualizar sin duplicar la app.

WUHB y RPX de las siete apps, fuentes de nueve motores, C-BIOS libre MSX, Altirra 5200 OS libre integrada, licencias y hashes. No hay juegos ni BIOS originales. Formatos Atari sin comprimir y rutas de BIOS en atari-multicore-usage.md; extraer ZIP/7z antes de copiar. AT-MC-1..8 y las pruebas N64 previas están confirmados por el usuario en WUHB/Aroma. RPX físico fue descartado, sin declararlo aprobado.

Incidencia conocida: aspecto/escalado N64 no se aplica al motor (N64-20); la corrección se realizará después de publicar este release por petición expresa. Estado de validación: hardware-release-v0.4.0.md.

Reconstrucción desde fuentes comiteadas:

```sh
bash native/cores/build-static-cores.sh
# r64 histórico: el motor actual se compila con native/build-retrou.sh
/opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --target stage_apps -j4
python tools/package_release.py --version v0.4.0 --stable
```

`RetroU-v0.4.0-sources.zip`, `build-manifest.json` y `SHA256SUMS.txt` permiten comprobar y reconstruir el paquete. Copiar `retrou/` además de `wiiu/` para incluir C-BIOS.

---

# RetroU v0.3.0 — instalación y reconstrucción

Release oficial bajo https://github.com/xoloDev-games/RetroU/releases/tag/v0.3.0. Siete apps: NES, SNES, GBA, N64, MSX, FBNeo y Atari 2600. Descomprimir `RetroU-v0.3.0.zip` en la raíz de la SD, combinando `wiiu/` y `retrou/` y conservando ROMs, partidas, configuración y BIOS propias. WUHB/Aroma y RPX/Tiramisu se incluyen juntos por app. No se distribuyen juegos ni BIOS originales.

ROMs Atari 2600: `sd:/retrou/roms/atari2600/`, `.a26`, `.bin`, `.mvc` sin comprimir; no requiere BIOS externa para cartuchos habituales. Detalle del resto de rutas/formatos y BIOS en las tablas históricas de instalación inferiores y en expansion-usage.md. C-BIOS libre MSX viene integrada; copiar también `retrou/`. No sobrescribir BIOS propias sin revisar los avisos del sistema de archivos.

`RetroU-v0.3.0-sources.zip` contiene las fuentes correspondientes de siete motores y dependencias, con avisos/licencias; `build-manifest.json` registra revisiones y hashes; `SHA256SUMS.txt` verifica ambos ZIP. Atari usa Stella 2014 con GPL v2 o posterior. RetroU está hecho con asistencia de IA, con aportaciones propias MIT y licencias ajenas conservadas.

El usuario confirmó Atari, la regresión y los ajustes N64 en Wii U WUHB/Aroma el 2026-12-03. RPX/Tiramisu se genera, pero sus pruebas fueron descartadas por el usuario (REL-4), sin declarar ese formato validado. Registro vigente: hardware-release-v0.3.0.md. No hay pruebas WUHB pendientes para esta liberación.

Reconstruir desde fuentes comiteadas:

```sh
bash native/cores/build-static-cores.sh
# r64 histórico: el motor actual se compila con native/build-retrou.sh
/opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --target stage_apps -j4
python tools/package_release.py --version v0.3.0 --stable
```

Atari 5200/7800 y cambio de core pertenecen a la ampliación siguiente, no a este ZIP.

---

## Instalación v0.2.2 — referencia de rutas y formatos anteriores

# RetroU v0.2.2 — instalación y reconstrucción

Distribución oficial: https://github.com/xoloDev-games/RetroU/releases/tag/v0.2.2, publicada por xoloDev-games. Incluye seis apps independientes: NES, SNES, GBA, N64, MSX y FBNeo. Desarrollado con asistencia de IA (OpenAI Codex); autores y condiciones de los motores en CREDITS.md y LICENSES.md.

## Archivos

- `RetroU-v0.2.2.zip`: seis WUHB y seis RPX, iconos/metadatos, C-BIOS 0.23 libre integrada, licencias y guías.
- `RetroU-v0.2.2-sources.zip`: fuentes correspondientes de RetroU, los seis motores y dependencias/avisos necesarios para reconstruir.
- `SHA256SUMS.txt`: integridad de ambos ZIP; `build-manifest.json`: revisión, hashes, herramientas y componentes.

No se incluyen juegos ni BIOS originales de fabricantes. C-BIOS es de sus autores originales y no una BIOS creada por RetroU. Su inclusión no exige un ZIP adicional.

## Instalar o actualizar

1. Descomprimir `RetroU-v0.2.2.zip` y copiar su contenido directamente a la raíz de la SD. Deben quedar `wiiu/` y `retrou/`, sin otra carpeta contenedora.
2. Combinar carpetas conservando las ROMs, configuración y partidas existentes. Al actualizar, respetar las BIOS propias instaladas y los avisos de reemplazo del sistema de archivos.
3. Con Aroma, ejecutar los WUHB desde el menú Wii U. Con Tiramisu/Homebrew Launcher, ejecutar los RPX; ambos formatos están juntos en `wiiu/apps/<app>/`.
4. Copiar juegos propios a las rutas siguientes; la app crea configuración y guardados bajo `sd:/retrou/`.

| App | ROMs bajo `sd:/retrou/roms/` | Formatos |
|---|---|---|
| NES/FDS | `nes/` | `.nes`, `.unf`, `.fds` (FDS requiere BIOS) |
| SNES | `snes/` | `.sfc`, `.smc`, `.fig` |
| GBA/GB/Color | `gba/` | `.gba`, `.gb`, `.gbc` |
| N64 | `n64/` | `.z64`, `.n64`, `.v64` |
| MSX1/2/2+/turboR | `msx/` | `.rom`, `.ri`, `.mx1`, `.mx2`, `.dsk`, `.cas`, `.m3u` |
| Neo Geo AES/MVS | `neogeo/` o `neogeo/aes-mvs/` | `.zip`, `.7z` |
| Neo Geo CD/CDZ | `neogeo/` o `neogeo/cd/` | `.cue`, `.ccd`, `.chd`, `.m3u` y pistas necesarias |
| Pocket/Color | `pocket/`, opcionalmente `mono/` o `color/` | `.zip`, `.7z` compatibles con el romset FBNeo |
| CPS-1/2/3 | `cps/`, opcionalmente `cps1/`, `cps2/`, `cps3/` | `.zip`, `.7z` compatibles con el romset FBNeo |

Extraer ZIP/7z antes de copiar contenido de MSX y de las otras apps que no son FBNeo. En FBNeo conservar los nombres de los romsets y sus dependencias padre; una clave o ROM requerida ausente no se corrige cambiando de extensión. La detección se limita a las familias integradas.

## BIOS de MSX y FBNeo

C-BIOS libre viene instalada en `sd:/retrou/config/msx/system/Machines/` y `Databases/`: usar Automático para cartuchos compatibles. C-BIOS no proporciona BASIC ni firmware de disco/cinta/turboR.

Se recomiendan BIOS propias compatibles para esos casos: definiciones de máquina en `sd:/retrou/config/msx/system/Machines/<máquina>/config.ini`, firmware en sus rutas referenciadas, normalmente `Machines/Shared Roms/`, y bases de datos en `Databases/`. No basta con una BIOS suelta sin definición compatible.

FBNeo usa `sd:/retrou/config/fbneo/system/fbneo/`: `neogeo.zip`, `neocdz.zip` y `ngp.zip` según la familia utilizada. MSX/FBNeo ofrecen comprobación y descarga automática/manual desde Assets, verificación de integridad, cancelación y respaldos. Las BIOS originales se instalan en la SD del usuario; no están en los ZIP del release.

Detalle: [guía de uso](docs/expansion-usage.md) y [romsets FBNeo](docs/fbneo-romsets.md) dentro del ZIP; en el repositorio están en esta misma carpeta.

## Validación

El usuario confirmó las seis apps y las mejoras pendientes de estados en Wii U física con WUHB/Aroma el 2026-12-02. **REL-4: RPX/Tiramisu continúa pendiente de confirmación para esta ronda**, aunque se compila y se incluye. La validación de cuatro RPX de v0.1.0 no sustituye esa prueba. Registro vigente: `docs/hardware-release-v0.2.2.md`; las suites anteriores incluidas conservan los casos históricos.

Nueve suites host verificadas y seis pares WUHB/RPX compilados. No se incluyen netplay, PS1, SEGA, Saturn ni Dreamcast.

## Reconstrucción

Instalar devkitPro/devkitPPC, WUT y los portlibs indicados en `build-manifest.json`. Python 3 y Pillow se usan para empaquetado y recursos gráficos. Desde MSYS2/bash, en la raíz de las fuentes:

```sh
bash native/cores/build-static-cores.sh
bash native/cores/build-static-cores.sh msx fbneo
# r64 histórico: el motor actual se compila con native/build-retrou.sh
/opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --target stage_apps -j4
python tools/package_release.py --version v0.2.2 --stable
```

El empaquetador exige fuentes comiteadas y registra la revisión exacta; `--local-build` permite snapshots de desarrollo y `--prerelease` genera paquetes de prueba. Ningún modo publica por sí mismo. Se comprueba que los doce ejecutables coincidan con staging, las revisiones y fuentes de motores, los ZIP y SHA-256. Los binarios compilados no se comitean.

El ZIP de fuentes conserva los motores en `.cores/` sin juegos/BIOS originales ni archivos compilados; C-BIOS usa una lista permitida de nueve ROMs libres. Incluye las fuentes auxiliares de FreeType/Mbed TLS y el SDK CafeGLSL exacto con cabeceras/avisos para la dependencia de shaders. Revisiones y hashes se registran en el manifiesto. El frontend N64 compila RetroU64 desde `native/cores/retrou64`; el paquete toma esa copia y su SDK CafeGLSL de los archivos versionados de RetroU.

Las aportaciones propias son MIT. Los motores y componentes ajenos mantienen sus licencias y restricciones, incluidas las de Snes9x y FBNeo; el conjunto no concede permiso comercial irrestricto. Consultar LICENSES.md y las licencias completas antes de redistribuir.
