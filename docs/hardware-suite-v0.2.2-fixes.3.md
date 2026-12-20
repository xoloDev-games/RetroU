# Pruebas pendientes — v0.2.2-fixes.3

> Actualización 2026-12-02: el usuario confirmó la ronda y las pruebas pendientes de estados OK en continuidad con Wii U WUHB/Aroma. Esta suite conserva los casos originales; prevalece el [registro v0.2.2](hardware-release-v0.2.2.md). RPX/Tiramisu sigue pendiente de confirmación para esta ronda (REL-4).

SAVE-3 replica los avisos de estados en NES, SNES, GBA, MSX y FBNeo, con el mismo texto, ranura, duración y colores de N64. El flujo de ranuras de las cinco apps se mantiene: al terminar vuelve al menú rápido. N64 conserva la pantalla de ranuras de N64-17. El éxito de escritura se comprueba tras write/flush/close. Esta tanda no añade funciones de red.

El ZIP contiene seis WUHB/RPX, fuentes/avisos y C-BIOS integrada; no contiene BIOS originales. Combinar carpetas al instalar y conservar juegos, configuración y partidas. La prueba física nueva continúa pendiente; los OK anteriores no confirman estas modificaciones.

| ID | Caso | Resultado esperado |
|---|---|---|
| SAVE-3 | En cada app NES/SNES/GBA/MSX/FBNeo: guardar en las cuatro ranuras desde HOME. | «Estado guardado · Ranura N» al terminar correctamente, visible unos 3 segundos; miniatura según el flujo existente. La partida permanece pausada con el menú abierto. |
| SAVE-3 | Cargar dos ranuras diferentes y volver manualmente a la partida. | «Estado cargado · Ranura N» solo si el motor acepta el estado; al continuar corresponde a la ranura elegida. |
| SAVE-3 | Intentar cargar una ranura vacía/no válida y repetir después con una válida. | Aviso de error de carga, sin falsa confirmación; se puede reintentar. |
| SAVE-3 | Repetir una operación antes de que desaparezca el aviso; cerrar/reabrir menú y cambiar ROM. | El aviso nuevo sustituye al anterior, expira a los 3 segundos y no reaparece un aviso viejo en otra sesión/ROM. |
| SAVE-3 | Si se dispone de un medio de prueba sin permiso de escritura, intentar guardar sin arriesgar la SD con partidas reales. | Aviso de error; una escritura fallida no se comunica como guardado correcto. No llenar ni retirar deliberadamente la SD durante una operación. Los fallos de write/flush también están cubiertos con fixtures host. |
| N64-17 | Guardar/cargar consecutivamente, ranura vacía, avisos y miniaturas; cerrar manualmente y volver a biblioteca/sistema. | Se conserva la mejora N64 de fixes.2. Ver los casos detallados de esa suite. |

Registrar WUHB/Aroma y RPX/Tiramisu por separado. Conservar `retrou/retrou_<app>.log` si falla e indicar ROM, ranura y operación. La investigación de netplay se mantiene solo como conversación, sin código ni plan implementado.
