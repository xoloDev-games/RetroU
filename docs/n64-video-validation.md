# N64-20 — aspecto y escalado posteriores a v0.4.0

**Resultado 2026-12-05: N64-20 aprobado por el usuario** al confirmar todas
las pruebas pendientes en Wii U WUHB/Aroma. Se integra con FBNeo en v0.5.0.
El texto siguiente conserva la investigación y el procedimiento histórico;
no queda una prueba abierta de esta ronda.

La liberación estable [v0.4.0](https://github.com/xoloDev-games/RetroU/releases/tag/v0.4.0)
conserva los ejecutables aprobados por el usuario y la incidencia conocida de
vídeo N64. Esta corrección pertenece a `codex/n64-video-options`; no modifica
los archivos del release. Validación requerida: **Wii U, WUHB con Aroma**.

El adaptador N64 recibía los ajustes, pero `setVideoOptions` estaba vacío y
la presentación del motor imponía un marco 4:3. Ahora se comunica un par
aspecto/escala atómico al hilo gráfico. Cada salida calcula su propio marco
centrado y espera a la GPU antes de reemplazar un búfer de otro tamaño.
No cambia la resolución interna ni el campo de visión del juego.

En Ajustes → Vídeo, **Original** conserva la proporción del frame del motor
(normalmente 640×480, por lo que coincide con 4:3). **Ajustar** respeta el
aspecto elegido; **Estirar** ocupa toda la pantalla y tiene prioridad sobre
el aspecto; **Entero** conserva los píxeles originales con el mayor factor
entero que cabe. Si no cabe ni un factor 1, usa Ajustar. TV y GamePad pueden
mostrar tamaños distintos con Entero debido a sus resoluciones diferentes.

## Procedimiento de pruebas en Wii U

Usar `dist/wiiu/apps/RetroN64U/RetroN64U.wuhb` recompilado de esta rama.
Cambiar ajustes en la biblioteca antes de abrir la ROM; cerrar el juego para
comparar con la siguiente combinación. Conservar una copia de los estados
existentes si se van a sobrescribir durante la prueba.

| ID | Prueba | Resultado esperado |
|---|---|---|
| N64-20-A | Ajustar + 4:3; después Ajustar + 16:9, con la misma ROM | 4:3 centrado con barras laterales en una salida panorámica; 16:9 ocupa el ancho. Sin recortes ni corrupción. Original normalmente coincide con 4:3. |
| N64-20-B | Comparar Ajustar, Entero y Estirar | Entero mantiene el tamaño en múltiplos completos; puede verse menor. Estirar llena la pantalla independientemente del aspecto elegido. |
| N64-20-C | Repetir en TV y GamePad; comprobar TV+GamePad y las salidas individuales | Imagen centrada y limpia en las salidas habilitadas, con el tamaño correspondiente a cada pantalla. |
| N64-20-D | Cerrar/reabrir la misma ROM, abrir otra y reiniciar la app | Se conserva la configuración de vídeo y siguen aplicándose los ajustes, sin bloqueos ni píxeles corruptos. |
| N64-20-E | HOME, guardar/cargar estado, continuar, salir del juego y cerrar aplicación | Menú, miniaturas, confirmaciones y salida conservan el comportamiento aprobado. |

Registrar el resultado de A–E como N64-20. Si falla, conservar
`sd:/retrou/n64/retrou_n64.log` y `sd:/retrou/retrou_n64.log`, con sus rotaciones.
Las líneas `N64 video:` registran aspecto, escala, tamaño fuente, salida y marco
solo al cambiar la geometría. No se solicitan pruebas RPX/Tiramisu (REL-4
descartado por el usuario).

## Verificación local

`native/tests/runtime_transition_test.cpp` cubre 180 combinaciones de fuente,
pantalla, aspecto y escala, además de casos exactos 720p/1080p/GamePad,
límites y fallback para fuentes mayores que la salida. Verifica centrado,
rectángulos dentro del destino y geometría de presentación; no sustituye
una prueba física de GX2.

2026-12-04: suite host runtime-transition aprobada y `stage_pair_n64`
terminado correctamente. El WUHB/RPX de dist coincide con su salida nativa;
las otras seis apps y los cuatro assets estables v0.4.0 conservan sus hashes.
N64-20 sigue pendiente de verificación física, sin operar Cemu ni escribir
en la SD. Evidencia local: `native/build/n64-video-options-verification.json`.
