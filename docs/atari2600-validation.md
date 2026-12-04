# Suite Atari 2600 — v0.3.0-atari.1

Compilación experimental de codex/atari-2600. Pruebas físicas pendientes; el usuario las ejecuta. La validación solicitada es solo Wii U con WUHB/Aroma. No se solicitan pruebas RPX/Tiramisu por decisión del usuario (2026-12-03); Cemu/WUHB no confirma funciones del sistema Wii U.

| ID | Pasos | Resultado esperado |
|---|---|---|
| ATARI-1 | Abrir la app, comprobar splash TV/GamePad, biblioteca vacía y después cartuchos propios .a26/.bin/.mvc. Probar subcarpetas y extensiones mayúsculas. | Splash centrado, título RetroU Atari 2600, rutas independientes; ZIP/7z/.a78/juegos ajenos no se cuentan como formatos admitidos. Un archivo admitido pero inválido no equivale a juego compatible. |
| ATARI-2 | Recorrer Cards/Lista/Carrusel, letras, páginas de cinco y touch; buscar/favoritos. Descargar portadas/fondos e información automática/manual, cancelar y reintentar. | UI responde; catálogo Atari, sin carátulas de otra consola; conservar recursos anteriores si falla la descarga. |
| ATARI-3 | Jugar con GamePad y Pro/Classic, cambiar orden de los dos mandos, reconectar, remapear/desasignar/añadir y guardar perfiles/general/ROM. Probar Select, Reset, dificultad A/B de ambos puertos y Color/B/N. | Joystick/fire y switches correctos; indicador verde en botón/joystick visible, sin señalar switches inexistentes en la foto; persistencia y aislamiento por ROM. |
| ATARI-4 | Probar un cartucho conocido de paletas y, si se dispone, uno de teclado numérico compatible con el core. Cambiar sensibilidad/zona muerta y mapear las teclas identificadas. | Stick L horizontal y botón de paleta recibidos, direcciones correctas y neutralidad al pausar/desconectar; teclado identificado con etiquetas y acciones correctas. Registrar cartucho y limitaciones; no extrapolar a adaptadores USB ni cuatro jugadores. |
| ATARI-5 | Guardar y cargar las cuatro ranuras, miniaturas, ranura vacía y varios estados consecutivos; volver manualmente al juego y reabrir la app. | Estado correcto con miniatura, confirmación de ranura/éxito/error sin falsa confirmación y persistencia; menú rápido permanece abierto. |
| ATARI-6 | HOME durante partida; entrar a Ajustes/Controles de ROM y volver; salir del juego, HOME en biblioteca/ajustes y cerrar aplicación. Repetir diez aperturas, del mismo cartucho y otros. | Pausa/input aislados, menú del sistema en biblioteca, reanudación/reapertura y salida estables sin corrupción visual ni bloqueo. |
| ATARI-7 | Probar cartuchos NTSC/PAL y jugar unos 30 minutos; probar volumen/filtro, modos de salida TV/GamePad y opciones de color/mezcla. | Ritmo correcto según ROM/core, imagen/colores/audio estables; sin ruido acumulado, desincronización ni degradación por reapertura. |
| ATARI-8 | Instalar el ZIP combinando carpetas; confirmar rutas de juegos/datos y que configuración, partidas y C-BIOS MSX previas sigan disponibles. | WUHB/RPX y avisos presentes; datos anteriores conservados, sin juegos ni BIOS originales incorporados. |
| REG-ATARI | En NES/SNES/GBA/N64/MSX/FBNeo, cargar una ROM, abrir HOME, guardar/cargar, salir y reabrir; en MSX/FBNeo comprobar Assets/BIOS y cambios de sistema FBNeo. | No regresión de las seis apps. Sus OK de v0.2.2 no certifican automáticamente estos binarios reconstruidos. |

Anotar app, formato, firmware/entorno, ROM/región/hash, mando, duración, ranura/acción, resultado y log. Logs Atari: retrou/retrou_atari2600.log y retrou_ui_atari2600.log. No retirar ni llenar deliberadamente la SD para provocar errores.

REL-4 fue descartado por el usuario el 2026-12-03; no es una prueba pendiente ni un OK de RPX/Tiramisu. No hay pruebas de Kaillera/netplay porque no se implementó.
