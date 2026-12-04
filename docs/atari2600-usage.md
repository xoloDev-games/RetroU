# RetroU Atari 2600 — uso y límites

Incluido en el release v0.3.0, integrado a main desde codex/atari-2600 y validado por el usuario en Wii U WUHB/Aroma el 2026-12-03. Una app y un motor: Stella 2014, revisión 7d1361e407e63f29e52892655069e5fb4096e691, compilado desde sus fuentes como biblioteca estática. No contiene RetroArch ni un selector multicore.

## Instalar

- WUHB/Aroma: `sd:/wiiu/apps/RetroAtari2600U/RetroAtari2600U.wuhb`.
- RPX/Homebrew Launcher/Tiramisu: `sd:/wiiu/apps/RetroAtari2600U/RetroAtari2600U.rpx`, acompañado de icon.png y meta.xml.
- ROMs: `sd:/retrou/roms/atari2600/`. Se aceptan `.a26`, `.bin` y `.mvc` sin comprimir, también en subcarpetas y con extensiones en mayúsculas. ZIP/7z deben extraerse antes de copiarlos. La extensión aceptada no garantiza que el contenido sea un cartucho válido.

Los cartuchos habituales Atari 2600 no requieren una BIOS externa. No hay descarga de BIOS Atari ni firmware propietario incluido. Este soporte no ejecuta juegos 5200/7800/Lynx/Jaguar. Los formatos especiales como MVC siguen sujetos a compatibilidad del core y memoria disponible; no se garantiza toda ampliación o homebrew.

El paquete de v0.3.0 se descomprime en la raíz de la SD, combinando `wiiu/` y `retrou/` y conservando ROMs, ajustes y partidas. Las otras seis apps y C-BIOS MSX permanecen incluidas. La ampliación 5200/7800 con cambio de core se desarrollará después, dentro del mismo RetroU Atari.

## Mandos

Dos puertos iniciales; GamePad, Pro/Classic y reconexión/orden mediante el flujo actual de RetroU. D-pad y stick L controlan el joystick. El joystick ilustrado es la referencia CX40 del usuario; los switches de consola no se dibujan como botones del mando.

| Acción Atari | Asignación inicial GamePad/Pro |
|---|---|
| Disparo de joystick o de paleta detectada | A o B |
| Select de consola | Minus |
| Reset de consola | Plus |
| Dificultad del puerto izquierdo A/B | L / ZL |
| Dificultad del puerto derecho A/B | R / ZR |
| Color / Blanco y negro | X / Y |

HOME abre el menú rápido durante el juego; en biblioteca/ajustes abre HOME de Wii U. Desde la biblioteca, Plus abre ajustes. Todos los botones se pueden remapear mediante A cambiar, Y añadir, X desasignar, perfiles y mapas generales/por ROM; la documentación de ajustes compartidos sigue aplicando.

Stella detecta ciertos controles especiales por su base de datos del cartucho. Para paletas se suministra el eje horizontal real del stick L, además del control digital existente del core; la sensibilidad y zona muerta se ajustan en las opciones de la ROM. La entrada se neutraliza al pausar o desconectar. No se anuncia soporte de adaptadores Stelladaptor USB ni de cuatro jugadores/QuadTari en esta ronda. Las opciones Stelladaptor que publica el core no implican disponer de su hardware.

Cuando el core identifica un teclado numérico, el mapeo muestra las teclas correspondientes durante la partida; fuera de ella conserva las acciones de joystick/consola. Revisar y ajustar ese mapa por ROM. Paletas y teclado numérico requieren la prueba física ATARI-4; no se afirma compatibilidad universal por la compilación.

## Datos y opciones

- Configuración: `sd:/retrou/config/atari2600/`, incluyendo atari2600.conf, audio.conf, video.conf, view.conf, control-map.conf, profiles y rom-options.
- Guardados que admita el core: `sd:/retrou/saves/atari2600/save/`.
- Cuatro estados con miniatura: `sd:/retrou/snap/atari2600/`.
- Portadas/fondos: `sd:/retrou/thumbnails/atari2600/` y `sd:/retrou/backdrops/atari2600/`.
- Logs: `sd:/retrou/retrou_atari2600.log`, el registro compartido histórico y `retrou_ui_atari2600.log` cuando aplique.

Usar nombres reconocibles por el catálogo Atari - 2600 de Libretro para las descargas. No todas las variantes/homebrew tienen recursos; un fallo conserva los archivos existentes. Cargar/guardar muestra la ranura y el resultado real, sin cerrar la partida ni confundir errores con éxito.

Las opciones por ROM incluyen profundidad/paleta de color, mezcla de fotogramas, filtro de audio y sensibilidad de paletas, según el core. Las que necesitan reinicio se aplican con la acción de reiniciar y aplicar, sin modificar otras ROMs.

## Licencias y estado

Stella 2014 y sus autores conservan GPL v2 o posterior, avisos y fuentes; ver licenses/Stella2014.txt, LICENSES.md y CREDITS.md. La ilustración fue generada con image_gen desde la fotografía aportada, con prompt y hashes en assets/generated/atari2600-prompts.json. Compilación local no equivale a hardware: suite en atari2600-validation.md. Kaillera solo es una posibilidad de netplay futura, no una función implementada.
