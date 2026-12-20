# Game Boy y Game Boy Color en RetroU GBA

RetroU GBA usa mGBA, que también emula Game Boy y Game Boy Color. La aplicación
reconoce los cartuchos por extensión, no por la carpeta donde estén.

## Carpetas

```text
sd:/retrou/roms/gba/     .gba (y .gb/.gbc heredados)
sd:/retrou/roms/gb/      .gb
sd:/retrou/roms/gbc/     .gbc
```

Los `.gb` y `.gbc` que ya estuvieran dentro de `roms/gba` siguen funcionando y
se clasifican correctamente. Las carpetas se aceptan en minúscula y en
mayúscula. `.sgb` no se admite.

## Biblioteca

La barra de categorías es circular: **Todos**, **GB**, **GBC** y **GBA**, con
`ZL`/`ZR` en todas las vistas y `L`/`R` en Cards. La lista muestra la etiqueta
de plataforma de cada juego.

## Portadas y datos

- Cada plataforma usa su propio catálogo: `Nintendo - Game Boy`,
  `Nintendo - Game Boy Color` y `Nintendo - Game Boy Advance`.
- Las portadas se guardan en `sd:/retrou/thumbnails/gb/`, `gbc/` y `gba/`.
- Las ROMs `.gba` conservan sus guardados, estados y miniaturas actuales.
- Las ROMs `.gb` y `.gbc` usan una identidad por hash de su ruta:

```text
sd:/retrou/saves/gba/save/gb/<hash>/<juego>.srm
sd:/retrou/saves/gba/save/gbc/<hash>/<juego>.srm
sd:/retrou/snap/gba/<plataforma>-<hash>-<slot>.state
```

Así `Tetris.gb` y `Tetris.gba` no comparten SRAM, estados ni miniaturas. Las
opciones por ROM ya usan la ruta completa, de modo que tampoco se mezclan.

## Rendimiento

Cada 300 fotogramas, la aplicación escribe una línea en
`sd:/retrou/logs/gba/retrou_rpx.log`:

Las líneas se acumulan en memoria y se vuelcan al log **al pausar, salir del
juego o cerrar la aplicación**, nunca durante la partida: escribir en la SD
mientras se juega provocaría los mismos tirones que se quieren medir.

```text
perf frames=300 run_avg_ms=… run_max_ms=… audio_wait_ms=… queued_ms=… audio_drops=…
```

- `run_avg_ms` / `run_max_ms`: duración de `retro_run`, incluida la espera de
  audio.
- `audio_wait_ms`: tiempo total esperando a que baje la cola de audio.
- `queued_ms`: nivel de la cola al emitir la línea.
- `audio_drops`: veces que la cola superó 500 ms y se descartaron muestras.
- `audio_cb_avg_ms` / `audio_cb_max_ms`: coste del callback de audio
  (remuestreo y encolado) dentro de `retro_run`.

Y una línea por ventana con el coste de la interfaz:

```text
perf ui frames=300 upload_avg_ms=… upload_max_ms=… present_avg_ms=… present_max_ms=…
```

- `upload_*`: convertir y subir el frame del core a textura GX2.
- `present_*`: presentar el frame, incluida la espera de vsync.

Sirve para comparar antes y después de un cambio con la misma ROM y escena. En
FBNeo la línea conserva el nombre histórico `FBNeo timing`.

## Limitación conocida: fotogramas lentos del motor

Medido en Wii U el 2026-12-17 con Banjo-Pilot durante 20 minutos: la interfaz
es estable (subida del frame ≤2,7 ms, presentación ≤7 ms) y el audio no pierde
muestras, pero cada 40–50 segundos aparece un fotograma de 25–27 ms dentro de
la emulación. El frontend no interviene en ese tiempo: ni el remuestreo
(≤1,5 ms por lote) ni el encolado lo explican. Se acepta como coste del motor
mGBA en los fotogramas más cargados; no se corrige desde RetroU.

## Rendimiento: valores por defecto

- **Bucles de espera del motor.** mGBA trae «Remove Known» de fábrica. RetroU
  escribe `Detect and Remove` la primera vez en
  `sd:/retrou/config/gba/core-options.conf`, y todos los juegos lo heredan.
  Para cambiarlo en todos a la vez, edita esa línea:

  ```text
  core.mgba_idle_optimization="Detect and Remove"
  ```

  Valores admitidos: `Remove Known`, `Detect and Remove`, `Don't Remove`.
  Un juego concreto puede usar otro valor desde **Este juego**, que tiene
  prioridad sobre el general.
- **Frameskip.** El core puede omitir fotogramas cuando la cola de audio va
  justa (`mgba_frameskip` = `auto`). RetroU ya informa al core del estado de
  la cola, condición que antes solo se cumplía en FBNeo. Viene desactivado:
  se activa por juego y cambia fluidez por fotogramas repetidos.
- **Vídeo por defecto en una instalación nueva**: original, ajustar a pantalla,
  filtro suave, bilineal, nitidez 1, FXAA y CRT desactivados. Un
  `screen.conf`/`video.conf` existente siempre manda.

## Pendiente de verificar en Wii U

Ejecución de `.gb` y `.gbc`, portadas descargadas, separación de guardados,
filtro de categorías y ausencia de tirones con los contadores estables.
