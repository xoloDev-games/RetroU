# RetroU v0.9.0

- **Reiniciar desde el menú rápido.** Las siete apps ofrecen «Reiniciar» justo
  antes de «Salir del juego». Libretro recarga la ROM reaplicando sus ajustes;
  N64 detiene y relanza el motor conservando el juego. Sin volver a la
  biblioteca.
- **Actualizador estable.** Ajustes → SISTEMA comprueba, descarga e instala
  releases estables de xoloDev-games/RetroU, con progreso, cancelación,
  verificación SHA-256 e instalación transaccional. Si una instalación se corta,
  la aplicación la repara al arrancar.
- **Game Boy y Game Boy Color en RetroU GBA.** Clasificación por extensión,
  carpetas `roms/gb` y `roms/gbc`, filtro Todos/GB/GBC/GBA, portadas de los
  catálogos Game Boy/Color y guardados, estados y miniaturas con identidad
  propia para que no choquen con las ROMs `.gba`.
- **Corrección de SRAM en GBA.** La carpeta de guardado se fija en cada carga;
  antes, tras jugar a GB/GBC, la SRAM de una `.gba` podía ir a la carpeta
  equivocada.
- **Rendimiento GBA medido con datos.** Registro en RAM de tiempos de
  `retro_run`, subida de frame, presentación y audio; se vuelca al pausar o
  salir. `mgba_idle_optimization` pasa a «Detect and Remove» por defecto y el
  core puede usar su frameskip automático.

El usuario confirmó en Wii U WUHB/Aroma el reinicio en las siete apps, la
regresión del menú, GB/GBC, la SRAM de GBA y la sección SISTEMA. La instalación
real del actualizador se valida con esta misma publicación. RPX se incluye
para Tiramisu; su prueba física sigue descartada (REL-4).

Limitación conocida: en GBA queda algún fotograma de 25–27 ms dentro de la
emulación de mGBA, aproximadamente uno cada 40–50 segundos, sin pérdida de
audio. La interfaz y el audio están descartados como causa.

Extraer `RetroU-v0.9.0.zip` sobre la raíz de la SD conservando los datos, o
actualizar desde la propia consola con Ajustes → SISTEMA. Guías:
`docs/updater.md`, `docs/gba-gb.md` y `docs/v0.8.x-validation.md`.
