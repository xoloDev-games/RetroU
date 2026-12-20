# RetroU Atari multicore — guía de desarrollo

Incluido en el release estable v0.4.0, posterior a v0.3.0. Una sola aplicación **RetroU Atari**, dentro de `wiiu/apps/RetroAtari2600U/`, reúne tres motores estáticos con símbolos aislados. Se mantiene esa carpeta para actualizar la instalación 2600 sin duplicar apps. El usuario confirmó AT-MC-1..8 en Wii U WUHB/Aroma el 2026-12-03. RPX se distribuye sin afirmar validación física, descartada por decisión del usuario.

## Sistemas y cambio de motor

La barra superior ofrece **Todos / 2600–Stella / 5200–a5200 / 7800–ProSystem**. ZL/ZR cambia sistema en las tres vistas; L/R también en Cards y mantiene letras en Lista/Carrusel. Touch permite elegir categoría. Abrir una ROM selecciona automáticamente el motor de su sistema sin cerrar RetroU: se cierra y desinicializa el anterior antes de inicializar el siguiente. No se cambia de motor con una ROM activa; salir del juego antes de elegir otro. No se mezclan archivos de estado entre motores.

En + → Este juego o HOME → Ajustes se indica el motor de la ROM. Como hay un motor compatible por sistema, no se permite forzar un core de otra consola. Los ajustes que requieren recargar se aplican con Reiniciar y aplicar. Al abrir ajustes desde biblioteca se toma el sistema de la ROM seleccionada para sus controles.

| Sistema | Motor fijado | ROMs sin comprimir |
|---|---|---|
| Atari 2600 | Stella 2014 7d1361e4 | `sd:/retrou/roms/atari2600/`: `.a26`, `.bin`, `.mvc` |
| Atari 5200 | a5200 40c6f2f1 | `sd:/retrou/roms/atari5200/`: `.a52`, `.bin` |
| Atari 7800 | ProSystem 8a880142 | `sd:/retrou/roms/atari7800/`: `.a78`, `.bin` |

Se aceptan extensiones mayúsculas y subcarpetas. Extraer ZIP/7z; a5200 no anuncia soporte directo CAR y esta integración no lo incorpora. A78 necesita cabecera `ATARI7800` completa y tamaño consistente; las cabeceras reconocidas de otro sistema se omiten. a5200 admite tamaños de cartucho de 4/8/16/32/40/64/128/256/512 KiB. Un BIN sin cabecera no identifica de forma universal su sistema: la carpeta sigue siendo obligatoria. La detección no garantiza compatibilidad de todos los cartuchos/homebrew. No se añaden Atari 800, Lynx, Jaguar ni ST.

## BIOS

2600 no necesita BIOS externa para cartuchos habituales. 5200 usa **Altirra 5200 OS**, alternativa libre integrada por a5200, cuando no se ha fijado otra opción y no existe BIOS propia. Altirra es de Avery Lee, no una BIOS creada por RetroU; conserva sus avisos. Su compatibilidad puede diferir de la BIOS original.

BIOS propias opcionales, sin redistribución en el ZIP:

- 5200: `sd:/retrou/config/atari5200/a5200/system/5200.rom` (2048 bytes). La opción BIOS permite escoger Original o Interna; cambiarla requiere reiniciar la ROM. Sin excepción explícita, se prefiere la propia si existe y se usa Altirra si falta.
- 7800: `sd:/retrou/config/atari7800/prosystem/system/7800 BIOS (U).rom`; para PAL, `7800 BIOS (E).rom`, según ROM/core. Es opcional; ProSystem permite arrancar sin ella.

Esta ampliación no añade un descargador nuevo de BIOS Atari. El release estable mantiene el descargador existente MSX/FBNeo. C-BIOS MSX sigue incluida de fábrica en el paquete.

## Mandos y teclado

Dos puertos según los motores elegidos, GamePad y Pro/Classic con orden, perfiles y mapas por juego. Diagramas nativos identifican el joystick/teclado 5200 y los dos botones 7800; 2600 conserva el CX40 autorizado.

- 2600 conserva asignaciones y switches de su versión publicada.
- 5200: stick L analógico y D-pad; A disparo 1, B disparo 2, Plus Start, Minus Pausa, L teclado en pantalla. Con el teclado abierto, D-pad navega, A pulsa y L cierra. Y = `*`, X = `#`, R = 0, ZL = 3, ZR = 1, clic L = 7 y clic R = 5. El stick R también puede actuar como teclado según opciones del core. El core limita teclado, segundo disparo y Start/Pausa a las señales de P1; no se prometen cuatro jugadores ni teclados independientes en P2. La opción del core puede convertir Pausa en Reset.
- 7800: B disparo 1, A disparo 2, X Reset, Minus Select, Plus Pausa, L/R dificultad izquierda/derecha. Se ocultan acciones sin función en este sistema.

Los mapas generales y perfiles se separan por sistema/motor. Las opciones de audio de dispositivo, tema/vista y salida se comparten dentro de la app Atari. Cada juego conserva sus excepciones de core, imagen y mapas.

## Datos y estados

Se conservan sin mover ni sobrescribir los datos publicados de 2600: `config/atari2600`, `saves/atari2600`, `snap/atari2600`. Su motor único sigue siendo Stella 2014 y carga sus estados raw anteriores.

Para los nuevos sistemas:

- `config/atari5200/a5200/` y `config/atari7800/prosystem/`: mapas, perfiles, `rom-options/<hash>.conf` y `system/` para BIOS.
- `saves/atari5200/a5200/save/<hash>/` y `saves/atari7800/prosystem/save/<hash>/`: SRAM si el cartucho/core la expone; ProSystem no ofrece SRAM universal.
- `snap/atari5200/a5200/` y `snap/atari7800/prosystem/`: cuatro estados por identidad de ruta, con miniaturas y toast.

Los estados nuevos llevan identificador de sistema/motor y rechazan carga cruzada antes de llamar al core. Los favoritos compartidos conservan rutas físicas; las carátulas/fondos/info se guardan por sistema bajo `retrou`. Logs de app: `retrou/retrou_atari2600.log`; escaneo conjunto: `retrou/retrou_atari.log`. Los cambios de motor registran `atari_core_switch`.

## Instalar y reconstruir

Combinar `wiiu/` y `retrou/` del ZIP de v0.4.0 en la raíz de la SD, conservando datos. Hay una sola carpeta de aplicación Atari. No contiene juegos ni BIOS originales. RPX se genera por distribución, pero sus pruebas físicas fueron descartadas por el usuario.

```sh
bash native/cores/build-static-cores.sh atari
/opt/devkitpro/portlibs/wiiu/bin/powerpc-eabi-cmake -S native -B native/build -DCMAKE_BUILD_TYPE=Release
cmake --build native/build --target stage_apps -j4
python tools/package_release.py --version v0.4.0 --stable
```

CMake genera archivos estáticos aislados con `tools/isolate_core_symbols.py`; las referencias externas de libc no se renombran. Fuentes fijadas, herramienta, avisos a5200/ProSystem/Altirra y dependencias se incluyen para reconstrucción. GPL v2 de los motores, aportaciones propias MIT y asistencia de IA declarada. v0.4.0 conserva v0.3.0 como release histórico. La corrección de aspecto/escalado N64 es posterior a v0.4.0.

Fuentes primarias: [a5200](https://github.com/libretro/a5200), [ProSystem](https://github.com/libretro/prosystem-libretro) y [documentación ProSystem](https://docs.libretro.com/library/prosystem/).
