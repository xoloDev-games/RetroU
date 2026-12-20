# RC64-F05 — Integración de RetroU64

RetroN64U conserva el frontend y las rutas de datos de RetroU. El motor se compila desde `native/cores/retrou64` y se enlaza estáticamente. La copia está fijada a `22479474ad05d4d52031a2156fc1a677b6a8ed0b`. Los archivos `REVISION` y `UPSTREAM.md` registran su procedencia. La app usa `sd:/retrou/roms/n64/` y `sd:/retrou/n64/`. La compilación normal registra las transiciones de la interfaz en `sd:/retrou/logs/n64/retrou_rpx.log`. Los registros del motor y GX2 pertenecen a las compilaciones de diagnóstico.

El build anterior clonaba r64 y aplicaba `r64-retrou.patch`. La rama sustituye ese camino, su Makefile y su antigua prueba de enlace. RetroU64 incorpora fuentes adaptadas de Not64, GLideN64/GX2 y los servicios Wii U, con los avisos correspondientes. Sus tres scripts locales siguen generando las variantes de AX, vídeo y GLideN64 a partir de esas fuentes. El empaquetador recoge el SDK CafeGLSL y el motor desde los archivos versionados de RetroU.

## Compilar solo N64

```sh
bash native/build-retrou-n64.sh
```

Este comando usa devkitPro, WUT, portlibs y Python con Pillow, configura `native/build-n64` y prepara los dos archivos en `dist/wiiu/apps/RetroN64U/`. Con Python de Windows se puede pasar `-DPython3_EXECUTABLE=/c/.../python.exe`. El build conjunto mantiene `stage_apps` y su salida habitual de `native/build`.

## Verificación

Release compiló desde un árbol de trabajo limpio de dependencias, sin carpeta `.cores` y con las variables de r64 apuntando a ubicaciones inexistentes. Se cotejaron 186 comandos de compilación, el enlace estático de RetroU64, los 162 miembros del archivo del motor, las importaciones Wii U del RPX y el RPX incluido byte por byte en la WUHB.

La segunda compilación, sobre el mismo directorio, también terminó y produjo los mismos hashes. En MSYS2 con Unix Makefiles, CMake rastrea dependencias sin los depfiles con rutas de unidad que genera devkitPPC. La suite host `runtime_transition_test.cpp` pasó.

| Archivo | Bytes | SHA-256 |
|---|---:|---|
| `RetroN64U.wuhb` | 9091992 | `ca56d2344eaeca68651bfcd36357f54030eb24e9d4b930fc5407d018ce9e34a4` |
| `RetroN64U.rpx` | 6652258 | `a9938a7999534db91509139f9a2793afedc73ab7475556aafdccb9d375d60795` |

La validación previa de RetroU64 independiente cubrió Banjo-Kazooie, GoldenEye, audio, mandos, Rumble y guardados en Zelda. La WUHB integrada requiere su propia prueba en Aroma. Comprobar biblioteca, apertura de Banjo, HOME, guardado y carga de un estado de prueba, salida a biblioteca y apertura de otra ROM. El caso de pantalla negra de 240p Test Suite mantiene su seguimiento separado.

## Cotejo de la SD · 2026-12-07

El usuario reportó que la ronda funcionó. Los logs de la SD registran cierre correcto de Banjo-Kazooie, Ms. Pac-Man y GoldenEye, además de guardado y carga de estados de Banjo. El WUHB instalado tiene SHA-256 `42720d1ecfe79b00e3b42536552fe9bfe825eba4f4d447113743d4b59e1ede98`, el de RetroU v0.5.2. El encabezado del frontend muestra un build del 6 de diciembre y el log interno de esas sesiones carece de las líneas `N64 AX:` del candidato integrado. La evidencia corresponde a la referencia v0.5.2. La validación física del WUHB F05 identificado arriba continúa pendiente.

## Prueba del WUHB integrado

Una nueva lectura de la SD confirmó el SHA-256 `ca56d2344eaeca68651bfcd36357f54030eb24e9d4b930fc5407d018ce9e34a4`. El usuario reportó que biblioteca, favoritos y configuraciones funcionaron. Los logs registran cargas de estado exitosas y cierres limpios en Banjo-Kazooie, Ms. Pac-Man y Resident Evil 2. F05 queda validada para el uso probado.

En GoldenEye 007 el estado del slot 1 se restaura con resultado 0, pero el usuario observa dos pitidos y una imagen que cambia uno o dos cuadros cada 15–20 segundos **solo en RetroN64U con RetroU64**. El síntoma ocurre al cargar estados creados por RetroU original y también estados creados por el nuevo RetroN64U. El usuario confirma que RetroU original carga correctamente. Se registra como regresión de F05 y queda abierta. Las sesiones terminaron de forma controlada; sus underruns totales incluyen las pausas y no localizan el problema. Se conserva el WUHB probado en `build/retrou-f05-hardware-validated`.

La variante instrumentada registra `N64 estado: post_vi=` en el primer VI y en el VI 60 tras restaurar y reanudar, con tiempo real, tareas gráficas y underruns acumulados. Esto permite separar un avance lento de VI de una presentación detenida mientras el motor sigue ejecutando.

La variante quedó compilada en Release. El SHA-256 de la WUHB preparada en `dist/wiiu/apps/RetroN64U/` es `675a830e243785010731569631660bb12f49ea7172b4669f701c541e57ca489b`.

### Repetición del fallo en Wii U

La SD tenía el WUHB `ca56d234…` de la integración inicial. La sesión más reciente cargó el slot 1 en el VI 5821, completó tareas gráficas después de restaurar y cerró con resultado 0 en el VI 5969. El motor avanzó tras la carga. Esta compilación no registra duración real después de restaurar, así que esos 148 VI no permiten calcular el ritmo. La medición continúa pendiente con el WUHB instrumentado `675a830e…`.

### Medición con el WUHB instrumentado

El SHA-256 instalado coincidió con `675a830e…`. GoldenEye restauró el slot 2 con resultado 0. El primer VI tras reanudar tardó 1352 ms. El contador de gráficos estaba al día en ese punto (`955/955`) y se registraron más tareas completadas, con `968/968` al cerrar. El contador acumulado de underruns era 26 en el primer VI y 32 al cierre. No quedó registrada la muestra del VI 60. El log del frontend confirma cierre normal. La demora afecta al menos al inicio de la ejecución tras la carga. Estos datos no bastan para identificar si el tiempo se consume en el intérprete/recompilador, en la sincronización de audio o en esperas de vídeo.

El usuario precisa que la imagen del juego avanza aproximadamente a un cuadro por segundo mientras el menú rápido conserva su fluidez. Hasta ahora lo observa solo en GoldenEye y después de cargar un estado. El número de cuadros visibles se recoge como observación del usuario y los VI como métrica del motor. La siguiente comparación conservará el estado que reproduce el fallo y contrastará la misma escena al jugar sin cargarlo y después de restaurarlo.

### Candidato con desglose de esperas

El cotejo con las fuentes locales usadas por la referencia encontró que las fuentes C/C++ de Not64, los servicios y el RSP coinciden con las vendorizadas en las rutas comparadas. En GLideN64 y el archivo de vídeo de plataforma se encontraron cambios de nombres de logs. Por separado, la integración usa CMake, el adaptador AX revisado y la espera GX2 antes de liberar un búfer redimensionado. El cotejo de fuentes no determina cuál de estas diferencias influye en GoldenEye.

El candidato registra muestras tras 1, 10, 30 y 60 VI, y un cierre parcial si el despacho termina antes del VI 60. El log `N64 estado: post_vi=` incluye espera de la CPU por vídeo, espera de GPU, espera al escribir audio AX, tiempo de regulación de VI y tiempo de atención al frontend, además de contadores de presentación. Son mediciones acumuladas desde la reanudación. Los tiempos pueden solaparse entre hilos. La instrumentación no cambia el formato de estado ni modifica la lógica de restauración.

Compilación Release verificada. SHA-256 de `dist/wiiu/apps/RetroN64U/RetroN64U.wuhb`: `11657929dbc0916e2a356c8fdfb05f028ed1944930c8157092f66d878d9909db`. Para la siguiente prueba física, cargar el slot 2 que reprodujo el fallo, mantener el menú cerrado unos 15 segundos y salir normalmente. Conservar las líneas `N64 estado: post_vi=`, incluida `reason=dispatch_exit` si aparece.

### Resultado del desglose en Wii U

La WUHB instalada coincidió con `11657929…`. Tres cargas exitosas de GoldenEye alcanzaron el VI 10 en **8,660 s (slot 1), 30,828 s (slot 2) y 6,659 s (slot 3)**. En las tres muestras la espera medida de CPU por vídeo, la espera por espacio de AX y la regulación de VI fueron cero. La espera GPU fue como máximo 0,1 ms y el tiempo del frontend como máximo 305 ms. Los contadores gráfico de envío y finalización coincidían y hubo cuadros presentados. Se excluyen de esta comparación las muestras de salida que incluyen el menú y su sincronización.

El síntoma afecta al avance de la emulación y aparece en varios slots. Los contadores reducen el área de búsqueda al trabajo entre VI que aún no está medido. El siguiente aislamiento debe cubrir el trabajo del VR4300 y dynarec, las esperas del RSP de audio y las operaciones de VI fuera de los contadores actuales. El contador AX de esta prueba mide espera por espacio en su ring, no el tiempo de emulación de audio.

### Candidato con mediciones de CPU y RSP

Release `927c9c7b60d5a98ea159f8a7de0ca6312f2903169d2b93a7b1fc8918b3855745`. La WUHB añade líneas `N64 estado CPU:` con delta de Count, PC del despachador, tiempo y llamadas a compilación de bloques, tiempo de intérprete instrumentado, espera de la CPU por el RSP de audio y tiempo de actualización de pantalla. Los bloques PPC ya compilados no se cronometran individualmente. Las líneas `N64 estado:` mantienen la medición de tiempo real y las otras esperas. `phase=before` toma los primeros 60 VI de ejecución, y `phase=after` mide tras reanudar un estado. El cierre del despachador deja una muestra parcial cuando corresponda. La aceptación en hardware sigue pendiente.

### Resultado de CPU en Wii U

El SHA-256 de la SD coincidió con `927c9c7b…`. GoldenEye restauró el slot 1 y salió con resultado 0.

| Ventana | Tiempo real | Llamadas de recompilación | Tiempo en recompilar |
|---|---:|---:|---:|
| Arranque, 60 VI | 1069 ms | 193 | 13,2 ms |
| Tras restaurar, 1 VI | 4093 ms | 23103 | 3769,8 ms |
| Tras restaurar, 10 VI | 30377 ms | 224623 | 28301,3 ms |
| Tras restaurar, 23 VI al salir | 74662 ms | 522878 | 66881,2 ms |

Al VI 10, el dynarec consumió cerca del 93 % del tiempo medido compilando bloques. En esa muestra la espera del RSP de audio fue cero y el procesamiento de pantalla consumió 0,1 ms. El PC registrado estaba en `0x7f03e470`. El cuello de botella queda identificado como recompilación repetida después de restaurar. Sigue pendiente determinar qué invalidación, traducción o expulsión de caché impide reutilizar ese código. Las ventanas de arranque y restauración corresponden a escenas distintas.

### Candidato de reinicio del dynarec

El despachador propaga marcas de invalidez entre direcciones equivalentes. Tras restaurar y marcar todas las páginas, una dirección espejo preexistente puede conservar la marca y volver a invalidar código recién compilado. El candidato descarta todas las funciones compiladas y la tabla de bloques una sola vez después de una carga exitosa, fuera del despachador. La siguiente entrada a `go()` reconstruye la tabla con el PC, registros y TLB restaurados. Se sigue usando el dynarec y se conservan los formatos de estado y guardado.

Release compiló y se preparó como WUHB `21ef26bae618bdc4463b25aa210695eea0c30a1dc6e67c941ae1fb015974cbc6`. El binario instrumentado anterior queda en `build/retrou-f05-goldeneye-profile`. La prueba en Wii U debe cargar el mismo slot 1 de GoldenEye que registró 224623 compilaciones en 10 VI y comprobar si la imagen y el audio recuperan su ritmo. Conservar `N64 estado: dynarec_cache_reset` y las líneas posteriores `N64 estado CPU:`. Comprobar también que Banjo-Kazooie siga cargando estados. La causa precisa y la corrección quedan pendientes de confirmación física.

### Cotejo de la siguiente ronda

La SD tenía instalada la WUHB instrumentada anterior (`927c9c7b…`). GoldenEye siguió lento y en esa prueba hizo 78312 recompilaciones en los primeros 10 VI después de cargar. El frontend registró el inicio posterior de Banjo-Kazooie, pero no su cierre. El usuario observó congelación de imagen y audio tras cargar. La sesión no aporta una traza completa del motor para ese bloqueo de Banjo. El candidato con reinicio de caché (`21ef26ba…`) aún carece de una prueba confirmada por hash.

### Confirmación en Wii U · 2026-12-07

El SHA-256 del WUHB instalado coincide con `21ef26ba…`. El usuario confirma que cargó un estado de GoldenEye sin sobrescribirlo y que Banjo-Kazooie cargó y siguió funcionando. Se confirmaron el reinicio de caché, la reanudación y el cierre de ambas sesiones.

| Juego y slot | Primeros 10 VI | Compilaciones en 10 VI | Primeros 60 VI |
|---|---:|---:|---:|
| GoldenEye, slot 1 | 391 ms | 1233 | 1226 ms |
| GoldenEye, slot 3 | 237 ms | 333 | 1070 ms |
| Banjo-Kazooie, slot 1 | 216 ms | 947 | 1225 ms |

Para el slot 1 de GoldenEye, la medición previa de referencia fue 224623 recompilaciones y 30377 ms en 10 VI. Con el reinicio, en ese mismo slot solo hubo 13 compilaciones adicionales del VI 10 al 60. El log principal de esta comprobación es `sd:/retrou/n64/retrou_n64.log`. Los logs de la raíz registran las transiciones del frontend y el sufijo `.1` corresponde a la rotación anterior.

**F05 se cierra para los casos probados en Wii U.** La migración de rutas y la incidencia de 240p Test Suite tienen seguimiento separado.
