# FBNeo arcade, input y audio — pruebas del 2026-12-05

**Resultado 2026-12-05: todas las pruebas OK según el usuario**, en continuidad
con Wii U WUHB/Aroma. FB-HACK-1/2, CTRL-16, FB-AUD-2, FB-PERF-1 y FB-ARC-1
quedan aprobados para v0.5.0, junto con N64-20 de su suite. No se infieren
juegos, duraciones o FPS individuales. La descripción siguiente conserva el
procedimiento utilizado; no es una nueva lista de pendientes.

Solo **Wii U con WUHB/Aroma**. No se solicita RPX/Tiramisu. La confirmación
previa del usuario cubre globalmente los hacks preparados sin cambios de código,
sin lista individual. Conker es un reporte de tercero sin reproducción específica;
no se atribuye una corrección de ese hack a la confirmación general.

Usar el WUHB FBNeo de esta rama. El instalado durante el diagnóstico corresponde
por SHA-256 a v0.3.0-atari.1. Conservar configuraciones, ROMs y partidas.

Salida local: `dist/wiiu/apps/RetroFBNeoU/RetroFBNeoU.wuhb`. Las once suites host
y la compilación de siete apps pasan; son comprobaciones locales, no validación
de Wii U. El catálogo contiene 9.023 juegos y el registro 9.032 entradas.
En esta tanda no se encontraron ZIP en las antiguas carpetas `roms/arcade`
inspeccionadas, así que no se copiaron juegos adicionales desde ellas.

| ID | Prueba | Resultado esperado |
|---|---|---|
| FB-ARC-1 | Arranque, splash, biblioteca y navegación con colección ampliada | Sin bloqueo previo al splash pese al registro ampliado |
| FB-ARC-1 | Otros arcade en `roms/neogeo/`: Golden Axe/Shinobi, Ikari, Konami, Data East o Irem disponibles | Etiqueta Arcade; carga o diagnóstico específico de romset/BIOS |
| FB-ARC-1 | Neo Geo → otro arcade → CPS → Pocket y reaperturas | Imagen limpia, datos propios, hasta cuatro mandos según driver |
| FB-HACK-1 | Repetir los hacks compatibles preparados que ya se probaron | Siguen detectándose y funcionando después de ampliar el registro |
| FB-HACK-2 | Arrancar con juegos omitidos, incluido `usf2t.zip`, y revisar el log | Toast durante 7 s con cantidad y ruta del log; desaparece sin bloquear navegación. Cada omisión deja ruta/motivo en `retrou_fbneo.log`, también con más de 32 archivos; no fuerza usf2u ni altera archivos |
| CTRL-16 | Ocho direcciones stick L en GamePad y Pro/Classic; saltos KOF y disparos Metal Slug | Diagonales simultáneas, centrado y cruceta correctos |
| CTRL-16 | Remapeo, dirección desasignada, perfiles, dos jugadores y HOME | Analógico respeta el mapa; capturador sigue eligiendo una fuente por acción |
| FB-AUD-2 | KOF, Metal Slug, Fatal Fury y Shock Troopers 15–20 min; saltos, ataques aéreos y entradas de objetos | Sin desfase creciente, notas distorsionadas ni cortes periódicos |
| FB-AUD-2 / FB-PERF-1 | CPS-1, CPS-2 y Red Earth CPS-3 en escenas exigentes | Audio/cadencia estables; no se presupone velocidad completa en todos los juegos |
| FB-PERF-1 | Si persiste una pausa de 1–2 s, después abrir HOME y salir | Log contiene `FBNeo frontend` (total/presentación) y `FBNeo timing`; se vuelca fuera de partida |
| FB-AUD-2 | Pausa/continuar, guardar/cargar y volver a abrir | No ejecuta de golpe el tiempo del menú; estados, audio y cierre estables |
| CTRL-16 | Regresión corta NES/SNES/GBA/MSX/Atari: stick/cruceta, HOME y guardado | Mapas conservados y audio de esas apps sin cambios |

Compartir `sd:/retrou/retrou_fbneo.log` y rotaciones, log compartido y
`retrou_ui_fbneo.log` tras abrir menú o salir: el runtime se guarda entonces y
un apagado forzado puede perder la cola. Si Red Earth sigue lento, anotar set
y escena sin cambiar opciones durante la comparación. Auto del core puede usar
ahora el estado de audio; no se fuerza ni se cambia el perfil del usuario.
