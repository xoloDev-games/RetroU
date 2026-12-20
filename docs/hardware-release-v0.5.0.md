# Validación de RetroU v0.5.0

El usuario confirmó «todas las pruebas: ok» el 2026-12-05 y autorizó integrar
y liberar la nueva versión. El entorno continúa siendo Wii U con WUHB/Aroma;
no se infiere validación RPX/Tiramisu, descartada como REL-4.

| IDs | Resultado |
|---|---|
| FB-HACK-1 / FB-HACK-2 | OK del usuario: hacks preparados, diagnóstico, toast y log de omisiones |
| CTRL-16 | OK del usuario: diagonales y mapeo de sticks |
| FB-AUD-2 / FB-PERF-1 | OK del usuario: audio, cadencia y rendimiento de la ronda |
| FB-ARC-1 | OK del usuario: catálogo arcade ampliado, arranque y regresiones de la suite |
| N64-20 A–E | OK del usuario: aspecto/escalado, salidas y regresiones N64 |
| Validación anterior | Se conservan las siete apps y Atari multicore aprobados para v0.4.0 |
| REL-4 | Descartado; RPX incluido sin afirmar prueba física |

Suites detalladas: [FBNeo](fbneo-arcade-validation.md) y
[N64](n64-video-validation.md). La confirmación es general: no se inventan
juegos individuales, tiempos ni mediciones. Un catálogo de 9.023 juegos no
equivale a probar cada driver o cada ROM hack posible.

La entrega utiliza los 14 ejecutables conservados tras el OK del usuario y
verifica sus hashes antes de empaquetar; las fuentes integran ambas ramas.
Las pruebas host combinadas, las fuentes correspondientes, C-BIOS, avisos y
la integridad de ZIP/SHA-256 se comprueban durante la liberación. No quedan
pruebas pendientes de esta ronda WUHB/Aroma.
