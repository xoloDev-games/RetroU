# Validación de v0.5.1 — 2026-12-05

Entorno: Wii U física, WUHB/Aroma, en continuidad con las pruebas del usuario.

- N64-21: confirmado. Conker latino con tilde se rechaza con aviso de revisar
  el log; la misma ROM con nombre ASCII funciona. El usuario solicita resolver
  el issue #1 y publicar la versión estable. No indicó duración de partida.
- ROM-3: pendiente de hardware, normalización automática general.
- ROM-4: pendiente de hardware, conservación/migración de datos anteriores;
  el rechazo controlado de N64 sí se observó en la prueba de Conker.
- ROM-5: pendiente de hardware, colisiones de nombres/carpetas.
- REL-4: descartado por el usuario; RPX generado sin aprobación física.

Doce suites host y stage_apps de siete pares WUHB/RPX completados; no se
extrapolan a las pruebas físicas pendientes. La validación histórica de las
siete apps, Atari y FBNeo/vídeo N64 permanece en hardware-release-v0.5.0.md.
No se operó Cemu ni se modificaron ROMs en la SD desde herramientas.

Suite pendiente: [rom-name-normalization.md](rom-name-normalization.md).
