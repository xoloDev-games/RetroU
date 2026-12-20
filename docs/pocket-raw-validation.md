# Pocket .ngp/.ngc — pruebas en Wii U WUHB/Aroma

Implementación de v0.5.2 desde `codex/fbneo-pocket-raw`. No confundir los resultados
históricos de ZIP/7z con la nueva adaptación. No requiere RPX (REL-4 descartado).
El core conserva su requisito de archivo empaquetado; RetroU prepara el ZIP.

El usuario confirmó el 2026-12-06 que Sonic `.ngc` carga correctamente en
**Cemu y Wii U WUHB/Aroma**. Esa parte de FB-NGP-01 está aprobada. No se
reportó duración de partida ni el resto de las comprobaciones de esta tabla.

| ID | Prueba | Resultado esperado |
|---|---|---|
| FB-NGP-01 | Sonic `.ngc` en `retrou/roms/pocket/`, también con espacios/mayúsculas y en subcarpeta | Se reconoce como Sonic Pocket Adventure, Pocket Color y un puerto; abre y permite jugar |
| FB-NGP-01 | Cartucho monocromo `.ngp` compatible, p. ej. KOF R-1 | Se reconoce Pocket, abre y recibe controles; el sistema se determina por catálogo |
| FB-NGP-02 | Guardar partida/estado, cambiar opciones/mapa/favorito, cerrar y reabrir el mismo archivo | Datos conservados, sin crear identidad a partir del ZIP temporal |
| FB-NGP-02 | Cerrar ROM, abrir otra y salir de la app; repetir una carga con BIOS no válida o ausente | Temporal limpio en `config/fbneo/system/fbneo/pocket-cache/`; no se altera el original; BIOS sigue su comprobación habitual o se muestra el diagnóstico |
| FB-NGP-03 | Cartucho desconocido/truncado llamado `ngp_sonic.ngc`; cartucho Pocket colocado en neogeo/ o cps/ | Omisión con toast y log por motivo; el nombre válido no evita comprobar el contenido |
| FB-NGP-03 | Pocket ZIP/7z, Neo Geo y CPS; alternar con Pocket crudo | Carga previa conservada, imagen, audio, controles, HOME y cierre sin regresiones |

Conservar `retrou/retrou_fbneo.log` y rotaciones. Ante fallo de preparación,
revisar espacio libre/permisos; el ZIP de caché no es una nueva ROM para la
biblioteca. No borrar BIOS/partidas originales para simular errores. Las
pruebas de host usan datos sintéticos; el Sonic real se verifica sin modificarlo.
