# Validación de v0.5.2 — 2026-12-06

El usuario confirma explícitamente la carga correcta de Sonic Pocket
Adventure `.ngc` en **ambos entornos: Cemu y Wii U WUHB/Aroma**.
Archivo de 2097152 bytes, CRC32 356f0849, driver ngp_sonic; el archivo original
y sus copias SD/Cemu coinciden por SHA-256. No indicó duración de partida.

| ID | Estado |
|---|---|
| FB-NGP-01 | Sonic Color aprobado en ambos entornos; monocromo y variantes de ubicación pendientes |
| FB-NGP-02 | Pruebas locales de integridad/ZIP/fallos correctas; ciclo de juego, BIOS y datos pendiente Wii U |
| FB-NGP-03 | Clasificación y regresiones locales correctas; regresión de ejecución pendiente Wii U |
| ROM-3/4/5 | Mantienen su validación física pendiente separada |
| REL-4 | Descartado por el usuario; no se afirma validación RPX |

Trece suites host y stage_apps completo, siete pares WUHB/RPX. Esta liberación
preserva esos ejecutables, sin cambios posteriores al código probado.
Se mantienen los resultados históricos de v0.5.1 y anteriores. Suite detallada
en [pocket-raw-validation.md](pocket-raw-validation.md).

La publicación no incluye el Sonic ni ningún juego. C-BIOS MSX libre y
Altirra 5200 OS libre se conservan; BIOS originales no se redistribuyen.
