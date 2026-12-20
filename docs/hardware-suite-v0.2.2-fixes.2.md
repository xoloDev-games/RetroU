# Pruebas pendientes — v0.2.2-fixes.2

> Actualización 2026-12-02: el usuario confirmó la ronda y las pruebas pendientes de estados OK en continuidad con Wii U WUHB/Aroma. Esta suite conserva los casos originales; prevalece el [registro v0.2.2](hardware-release-v0.2.2.md). RPX/Tiramisu sigue pendiente de confirmación para esta ronda (REL-4).

El usuario confirmó todas las pruebas de v0.2.2-fixes.1 el 2026-12-02. Se conserva la referencia explícita previa de Wii U con WUHB/Aroma; RPX queda sin confirmación por formato hasta aclaración. Esta tanda solo modifica el menú de estados de N64. Las pruebas nuevas no están confirmadas en hardware.

Instalar el ZIP en la raíz de la SD combinando carpetas, sin borrar partidas/configuraciones. Contiene seis WUHB/RPX y C-BIOS integrada; no contiene BIOS originales. No incluye funciones de juego en línea.

| ID | Caso | Resultado esperado |
|---|---|---|
| N64-17 | Guardar en ranuras 1 y 2 desde HOME, sin cerrar el menú entre operaciones. | Permanece abierta la pantalla de ranuras y el juego vuelve a quedar pausado al terminar. «Estado guardado · Ranura N» aparece solo tras confirmar el motor, dura unos 3 segundos y desaparece. Miniatura actualizada sin salir/reabrir. |
| N64-17 | Cargar ambas ranuras consecutivamente y alternar guardar/cargar. Después cargar una ranura y guardarla en otra desde el mismo menú. | «Estado cargado · Ranura N» al finalizar; se mantiene el menú y la pausa. Al continuar, el juego corresponde al estado elegido. La copia posterior conserva su miniatura correspondiente. |
| N64-17 | Intentar cargar una ranura vacía o inválida. | Aviso de error específico de carga, nunca confirmación de éxito; el menú sigue abierto y permite reintentar con una ranura válida. No se altera el estado actual por el fallo de lectura. |
| N64-17 | Pulsar A repetidamente o intentar B/HOME durante una operación; esperar y cerrar manualmente al finalizar. | Una operación a la vez. No se cierran el menú ni la ROM por terminar el guardado/carga. Al cerrar manualmente, los botones no se filtran al juego. |
| N64-17 | Volver a biblioteca, abrir de nuevo la ROM o una distinta y salir al sistema. Repetir en WUHB/Aroma y RPX/Tiramisu si ambos están disponibles. | HOME, entrada, audio, estados y salida estables; no bloqueo ni corrupción. Separar resultados por formato. |

Conservar `sd:/retrou/retrou_n64.log` y `sd:/retrou/n64/retrou_n64.log` si falla. Indicar ROM, ranura, operación y formato. Las demás pruebas anteriores no se reabren como fallidas por esta mejora.
