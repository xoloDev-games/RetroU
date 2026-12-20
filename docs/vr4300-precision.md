# RC64-F06 · Precisión del VR4300

La primera corrección cubre la entrada a una excepción general. Cuando Status.EXL
ya está activo, el manejador conserva EPC y Cause.BD de la excepción original.
Cuando EXL está desactivado, EPC guarda la dirección de la instrucción que falló
o la del salto anterior si la instrucción estaba en el delay slot. Referencia:
manual del VR4300 de NEC, secciones 6.3.6 y 6.3.7.

La prueba de host enlaza el manejador real de exception.c y suministra el estado
mínimo del procesador. Antes del cambio falla la comprobación de EPC en una
excepción anidada. Después pasan los cinco casos de EXL y delay slots. RetroU64
compila con el cambio para Wii U. La prueba de host no ejecuta código del
dynarec PowerPC ni valida el temporizador del hardware.

El 2026-12-07 el usuario confirmó el arranque, cierre y reapertura de GoldenEye
007 en Wii U WUHB/Aroma. La WUHB de la microSD coincide por SHA-256 con el build
de RetroU (`25bfb2c964b0b9e2c93a984d9672bf3530d055d4ab3bb612a3afdd6cf47238fd`).
El log del frontend registra dos sesiones del mismo juego con resultado 0 y
una salida limpia de la app. El log del motor y su rotación confirman 9362 y
19203 VI ejecutados y cierre con resultado 0 en las dos sesiones.

## Comparación de CPU en Wii U

La WUHB de diagnóstico se genera desde este repositorio con
`RETROU_N64_ONLY=ON`, `RETROU_VR4300_DIAGNOSTIC=ON` y el objetivo
`retrou_n64_gx2_wuhb`. Instálala como
`sd:/wiiu/apps/RetroU64-CPUTest/RetroU64-CPUTest.wuhb`. Se muestra como
**RetroU64 CPU Test** y usa un log independiente del motor normal.

1. Crea `sd:/retrou/config/n64/vr4300-mode.txt` como texto sin BOM con una
   sola línea que diga `interpreter`. Abre **RetroU64 CPU Test** y selecciona
   GoldenEye 007. La ejecución del programa de prueba termina al primer VI y
   vuelve a la biblioteca. Si tu instalación aún usa el directorio antiguo
   `sd:/retrou/n64/`, guarda ahí `vr4300-mode.txt`.
2. Cambia esa línea a `dynarec`. Selecciona el mismo GoldenEye 007 en la app
   de diagnóstico. Vuelve a la biblioteca y cierra la app.
3. Conserva ambos archivos de `sd:/retrou/logs/n64/`, `vr4300-test.log` y
   `vr4300-test.log.1`. Ejecuta
   `python tools/compare_vr4300_logs.py LOG_A LOG_B` desde el repositorio,
   pasando ambas rutas en cualquier orden.

El diagnóstico carga el encabezado de la ROM y ejecuta un programa fijo en la
memoria de arranque emulada. La ROM y sus guardados no se escriben. El programa
comprueba aritmética y escritura de 64 bits, saltos tomados y no tomados con
delay slot, y lecturas de byte con y sin extensión de signo. El comparador
requiere que ambas ejecuciones completen el programa y comunica el primer punto
que difiere entre modos o del valor esperado. El relleno de TLB y la
comparación de excepciones entre ambos modos se detallan más abajo.

En Wii U, ambos modos de `boot-v1` registraron las dos palabras esperadas para
la operación de 64 bits y volvieron a la biblioteca con resultado `-10`.
Al arrancar, Count era `0x5000` y el primer VI estaba programado para el
conteo decimal 5000, de modo que el primer salto provocó la salida anticipada.
`boot-v2` inicializa Count y la cola de eventos de la prueba juntos.
El comparador requiere los dos logs nuevos.

El 2026-12-07 se validó `boot-v2` en Wii U con el mismo GoldenEye 007 en
dynarec (`vr4300-test.log`) e intérprete (`vr4300-test.log.1`). Los seis
resultados coincidieron entre sí y con los valores esperados. Ambas
ejecuciones registraron `signature=0000600d`, cerraron con resultado 0 y
volvieron a dibujar la biblioteca según el log del frontend. La segunda
rotación (`.log.2`) conserva la ejecución anterior de `boot-v1`.

## Excepciones y TLB

`boot-v3` conserva las seis comprobaciones anteriores y añade siete. Ejecuta
`SYSCALL` en una instrucción normal y en el delay slot de un salto. El
manejador registra EPC, Cause.BD, ExcCode y Status.EXL, y usa `ERET` para
volver al programa. La última comprobación verifica que EXL quedó desactivado.
El dynarec delega `SYSCALL` al intérprete. La comparación comprueba también
que el código recompilado entregue el estado correcto al manejador y se
reanude en la dirección indicada por EPC.
Repite el procedimiento de Wii U con ambos modos y los dos logs `boot-v3`.

La prueba de host de la TLB reproduce que un fallo nuevo durante EXL=1 podía
modificar EPC o BD. El manejador corregido conserva ambos campos, actualiza
la información del fallo y usa el vector general. Los casos de host verifican
lectura, escritura, obtención de instrucción, vectores y registros del fallo.
El 2026-12-07 se validó `boot-v3` en Wii U con GoldenEye 007. Intérprete
(`vr4300-test.log`) y dynarec (`vr4300-test.log.1`) coincidieron en los
13 valores esperados. Ambas sesiones registraron la firma de finalización,
cerraron con resultado 0 y volvieron a la biblioteca.

La WUHB normal de la microSD coincidió por SHA-256 con el build que incluye
la corrección de TLB (`f3d33fd90eea34f6a1e9e231a17ffc70449fd4302393a619bcc6cb5e2521f505`).
Los logs del motor y del frontend confirman dos sesiones de GoldenEye con
1163 y 2200 VI, ambas con resultado 0 y regreso a la biblioteca.

## Accesos dirigidos a la TLB

`boot-v4` conserva las 13 comprobaciones de `boot-v3` y añade 15. El primer
`LW` usa una dirección sin mapear con EXL activo y BD conservado del
`SYSCALL` anterior. Debe entrar al vector general y conservar EPC y BD.
El segundo `LW` usa otra dirección sin mapear después de `ERET`. Debe entrar
al vector de recarga, guardar el EPC de la instrucción que falló y limpiar
BD. El diagnóstico también comprueba ExcCode, EXL, BadVAddr, Context y EntryHi.

Para validarlo en Wii U, repite el procedimiento con la WUHB diagnóstica
`boot-v4`, una vez por modo. El comparador debe confirmar 28 valores y ambas
sesiones deben terminar con `signature=0000600d`. No hace falta repetir la
prueba de la WUHB normal para esta ronda.

El 2026-12-07 se validó `boot-v4` en Wii U con GoldenEye 007. Los logs
`vr4300-test.log` (dynarec) y `vr4300-test.log.1` (intérprete) coincidieron
con los 28 valores esperados. El acceso anidado entró por el vector general
`0x80000180`, conservó EPC `0xa40000e8` y mantuvo BD activo. El acceso
fuera de EXL entró por el vector de recarga `0x80000000`, guardó EPC
`0xa40000f8` y limpió BD. Las dos sesiones terminaron con
`signature=0000600d` y resultado 0. Los logs del frontend confirman el
regreso a la biblioteca en ambos modos.

## RC64-F07 · Línea base del dynarec

`boot-v5` conserva los 28 puntos anteriores y añade tres. Ejecuta dos veces
una rutina situada en RDRAM que devuelve 7. Después modifica su primera
instrucción por el alias sin caché, sincroniza e invalida la línea de
instrucciones por la dirección con caché. La tercera llamada debe devolver
42 en ambos modos. Este caso comprueba el resultado al ejecutar el código
modificado después de la invalidación explícita.

El log añade el número de compilaciones, el tiempo acumulado dentro del
recompilador y el tiempo transcurrido en `go()`. El comparador informa la
media por compilación. La medida incluye el arranque y la ejecución de este
programa sintético hasta el primer VI. Se utilizará como referencia antes
de comparar una optimización. El número de compilaciones del intérprete debe
ser cero.

Para obtener la línea base, instala la WUHB diagnóstica `boot-v5` y repite el
procedimiento con GoldenEye en ambos modos. Deben coincidir los 31 valores y
la firma de finalización.

El 2026-12-07 se validó `boot-v5` en Wii U con Aroma. El intérprete
(`vr4300-test.log`) y el dynarec (`vr4300-test.log.1`) coincidieron con
los 31 valores esperados. La rutina devolvió 7, 7 y 42. Ambas sesiones
terminaron con resultado 0 y volvieron a la biblioteca.

| Modo | Compilaciones | Tiempo de compilación | Media por compilación | Tiempo total de la prueba |
|---|---:|---:|---:|---:|
| Intérprete | 0 | 0 µs | — | 280 µs |
| Dynarec | 10 | 1978 µs | 197,8 µs | 60733 µs |

Es una ejecución por modo, con arranque en frío y un programa sintético breve.
Para valorar una optimización, conviene repetir la misma carga varias veces
y medir por separado la compilación y el tiempo total.

### Reinicio de tablas en bloque

Al iniciar una ROM y al reconstruir la caché después de cargar un estado,
Wii U inicializa una tabla por página de código inválido de 1 MiB y una
tabla de punteros de 4 MiB. La primera optimización reemplaza el millón
de actualizaciones individuales por dos llenados en bloque. La caché de
saltos por registro se invalida una vez antes de reiniciar las tablas. El
cambio mantiene el mismo programa de prueba, el intérprete de referencia y
la ruta de invalidación individual durante una partida.

La WUHB diagnóstica candidata añade `VR4300: reinicio_tablas=en_bloque` al
log. Para medir el cambio, ejecuta GoldenEye con `dynarec` tres veces con la
línea base y tres con la candidata. Cierra y vuelve a abrir la app antes de
cada ejecución. Conserva las tres rotaciones de la línea base antes de
instalar la candidata, porque los nombres de los logs se reutilizan.
Compara las medianas de `total_us` y comprueba que se mantienen los mismos
31 puntos. `compile_us` sirve de control porque el cambio está en el arranque
del dynarec. Comprueba una ejecución con `interpreter` en la candidata.

Con la WUHB normal candidata, abre GoldenEye, guarda y carga un estado,
reanuda el juego, vuelve a la biblioteca y abre GoldenEye de nuevo.

Rendimiento validado en Wii U con tres ejecuciones por build. Los logs
de la candidata quedaron en `historico/`; se identificaron mediante
`reinicio_tablas=en_bloque`. Los seis acertaron los 31 valores y cerraron con
resultado 0.

| Build | Tiempo total por ejecución (µs) | Mediana total (µs) | Mediana de compilación (µs) |
|---|---|---:|---:|
| Referencia | 60762, 61036, 60922 | 60922 | 1958 |
| Reinicio en bloque | 37504, 37701, 37271 | 37504 | 1704 |

La mediana total bajó 23418 µs (38,44 %). Cada ejecución compiló diez
bloques. La medición cubre el arranque y la ejecución del diagnóstico.
La WUHB normal de la microSD coincidió con la candidata por SHA-256
(`54b90236002876ca41b359f91ca8ecd338f686f0e405a08232f50050322f0736`).
GoldenEye guardó y cargó estados con resultado 0. El motor recompiló
después de la carga, siguió ejecutando fotogramas y cerró limpiamente en
las dos sesiones. El frontend confirmó el regreso a la biblioteca y la
reapertura de la ROM.

El intérprete de la candidata (`vr4300-test.log.1`, identificado por
`reinicio_tablas=en_bloque`) terminó con `signature=0000600d`, cero
compilaciones y resultado 0. La rotación más reciente corresponde al
intérprete de referencia. Los 31 valores de la candidata se comprobaron
individualmente y coincidieron con los esperados y con el dynarec validado.

## RC64-F08 · DMA e interrupciones

`boot-v6` conserva los 31 puntos anteriores. Añade una transferencia SP
de ocho bytes de RDRAM a DMEM y de vuelta a otra dirección de RDRAM. También
lee 64 bytes del PIF mediante DMA SI, espera su interrupción y la reconoce
por escrito. Comprueba los bits de SI_STATUS y MI_INTR antes y después de
la entrega o reconocimiento, según el registro, y verifica la última
palabra del DMA. Las direcciones de prueba están en la memoria emulada.

El log registra Count antes de solicitar el DMA SI y al observar la IRQ. El
comparador exige que se cumpla el plazo programado por el motor (0x900
incrementos de Count) y que la IRQ se observe antes del primer VI, sin
exigir el mismo conteo exacto entre modos. No mide el tiempo de un DMA en
una Nintendo 64 física.

Para probar `boot-v6` sin editar la microSD entre ejecuciones, instala juntas
las WUHB **RetroU64 Dynarec** y **RetroU64 Interpreter**. Se compilan con
`RETROU_VR4300_MODE=dynarec` e `interpreter`, respectivamente, y su modo
está fijado en la propia app. Selecciona GoldenEye en la primera, espera a
que vuelva a la biblioteca y ciérrala. Repite con la segunda. Conserva
`vr4300-test.log` y `vr4300-test.log.1`. Deben completarse 39 comprobaciones
y registrarse `signature=0000600d`.

Validado en Wii U con las dos WUHB de modo fijo. Los 39 puntos coincidieron
entre ambos modos y con los valores esperados. El DMA SP devolvió las dos
palabras originales y el reconocimiento de la IRQ SI borró ambos bits
pendientes. El dynarec observó la IRQ entre Count 318 y 2686 y el intérprete
entre 324 y 2692. En ambos casos transcurrieron 2368 incrementos desde la
lectura previa al DMA hasta observar la IRQ. Ambas sesiones terminaron con
resultado 0 y volvieron a la biblioteca. Quedan pendientes las demás pruebas
dirigidas de RCP/RSP.

### Ejecución vectorial del RSP

`boot-v7` conserva los 39 puntos de boot-v6 y añade cuatro palabras de
resultado del RSP. Ejecuta dos cargas vectoriales, una suma de ocho
elementos con saturación, un guardado y `BREAK` a través del adaptador
cxd4. Comprueba HALT, BROKE y el bit de IRQ SP en MI con interrupción por
BREAK habilitada. Este caso usa registros de prueba propios y deja para
una ronda posterior el despacho de tareas y su sincronización con la CPU.

Para probarlo, instala las dos WUHB de `boot-v7` juntas, selecciona
GoldenEye en cada una y conserva `vr4300-test.log` y
`vr4300-test.log.1`. El comparador debe confirmar 43 valores.

Validado en Wii U con Aroma el 2026-12-08. El dynarec
(`vr4300-test.log`) y el intérprete (`vr4300-test.log.1`) coincidieron
con los 43 valores esperados. cxd4 completó cinco instrucciones, dejó
HALT y BROKE activos (`SP_STATUS=0x43`) y marcó la IRQ SP
(`MI_INTR=0x01`). Ambas ejecuciones cerraron con resultado 0 y
volvieron a la biblioteca. `vr4300-test.log.2` es una rotación de boot-v6.

### Despacho de tareas durante una partida

La WUHB **RetroU64 RSP Test** usa dynarec y ejecuta el juego con el
despacho habitual de gráficos y audio. Registra una muestra al volver de
la ejecución y otra después de drenar las tareas en
`sd:/retrou/logs/n64/rsp-sync-test.log`. Esta compilación desactiva los
estados y el guardado del juego.

En Wii U con Aroma, abre GoldenEye, entra a una partida y juega unos 30
segundos con imagen y sonido. Sal a la biblioteca con el menú rápido.
La muestra `phase=play` debe registrar trabajo gráfico despachado,
decodificado y retirado, señales SP/DP y listas de audio despachadas y
recogidas. Los contadores deben cumplir
`gfx_retired <= gfx_decoded <= gfx_posted`; el audio no debe recogerse
antes de su plazo (`audio_early=0`). En `phase=drain`, los tres contadores
gráficos deben coincidir y `audio_pending` debe ser cero. La muestra de
partida se usa para verificar la entrega de tareas, ya que el drenaje
puede descartar las que todavía queden pendientes al salir.

Validado en Wii U con Aroma el 2026-12-08. Durante 17179 VI, GoldenEye
despachó, decodificó y retiró 7930 tareas gráficas, con 7930 señales SP y
DP. Despachó y completó 8549 tareas de audio, todas con señal SP y sin
recogidas antes del vencimiento. El log de cierre registró cero audio
pendiente, resultado 0 y vuelta a la biblioteca.

## RC64-F09 · Perfil de referencia multicore

**RetroU64 Profile** reutiliza el diagnóstico durante partidas y registra
ventanas de 300 VI en `multicore-profile.log`. Identifica el núcleo de CPU
y el de gráficos, los tamaños del área JIT y la memoria reservada, y la
ruta de audio que eligió el motor. Registra compilación, intérprete,
esperas de vídeo, audio y del trabajador RSP, fotogramas y llamadas
lentas de memoria separadas por dirección TLB o directa. Las esperas de
vídeo no equivalen a utilización de GPU y las llamadas lentas no miden
todo el tráfico de memoria. La afinidad permanece con los valores
originales para obtener una referencia.

En Wii U, abre GoldenEye, entra a la primera misión y juega al menos
30 segundos seguidos con imagen y sonido. Evita abrir HOME hasta terminar
esa muestra. Sal a la biblioteca y conserva
`sd:/retrou/logs/n64/multicore-profile.log`. Como en el diagnóstico
anterior, esta app desactiva estados y guardado del juego.

El 2026-12-08 se recibieron 38 ventanas. La CPU quedó en el núcleo 1, y
gráficos y audio RSP compartieron el núcleo 2. La mediana por ventana fue
4998 ms y la mediana de espera de vídeo de CPU fue 643,8 ms. Durante toda
la sesión se completaron 3528 tareas gráficas y 5693 de audio, sin
entregas de audio tempranas ni trabajo pendiente al salir.

### Comparación de afinidad de audio

**RetroU64 Audio Core 0** deja la CPU y los gráficos en sus núcleos
anteriores y mueve el trabajador de audio RSP al núcleo 0. Es una variante
de diagnóstico, sin cambios en la afinidad de la compilación normal.

Instala ambas apps juntas. En cada una entra a la primera misión de
GoldenEye con la misma configuración y deja el juego en el punto de inicio
30 segundos sin mover el mando. Verifica que se oiga y que se vea la
partida. Sal a la biblioteca y cierra cada app antes de abrir la otra.
Ambas escriben `multicore-profile.log`. Conserva `.log` y `.log.1`.
Compara las ventanas de la escena estable, la espera de vídeo, la espera
del trabajador de audio y los underruns. Contrasta los contadores de
tareas, interrupciones y drenaje antes de adoptar el cambio.

En la primera comparación en Wii U ambas afinidades cerraron con
resultado 0. Con el trabajador en núcleo 0 se completaron 1238 tareas
gráficas y 1880 de audio. Con el trabajador en núcleo 2 se completaron
1276 y 1913. En ambos casos hubo una señal SP por cada tarea de audio y
no hubo entregas tempranas ni trabajo pendiente. La espera del trabajador
de audio fue menor en las ventanas tardías de la candidata, mientras que
la espera de vídeo varió. Los logs registraron entradas de menú en VI
distintos entre las dos ejecuciones, así que los resultados de partida
son preliminares.

La repetición controlada usa dos WUHB con `RETROU_PROFILE_AUTORUN=ON`.
Selecciona GoldenEye una vez por app y espera a que vuelva a la biblioteca.
El programa deja las entradas del juego en cero y termina al VI 1800,
con seis ventanas de 300 VI por sesión. HOME sigue disponible para abortar.
Al terminar ambas ejecuciones, conserva `multicore-profile.log` y su
rotación `.1`. El encabezado de ambos debe indicar
`workload=boot_no_input limit_vi=1800`. La carga compara el arranque
y la secuencia inicial, y complementa la comprobación en partida.

La repetición del 2026-12-08 alcanzó 1800 VI en ambos modos de afinidad,
con seis ventanas completas, las 859 tareas de audio retiradas y sus 859
señales SP. Ambas terminaron con resultado 0 y colas vacías.

| Afinidad del audio RSP | Suma de las seis ventanas | Espera de audio RSP en las últimas cinco | Underruns en las seis ventanas |
|---|---:|---:|---:|
| Núcleo 2 | 31648 ms | 527,3 ms | 16 |
| Núcleo 0 | 33143 ms | 372,3 ms | 14 |

El núcleo 0 redujo la espera de audio un 29,4 % después de la primera
ventana, con un aumento del 4,7 % en el tiempo total de esta prueba.
Las tareas gráficas fueron 1421 y 1425 respectivamente, por lo que
esta secuencia no produjo exactamente el mismo trabajo gráfico.
El usuario identificó los logos 3D giratorios de Nintendo y Rare en la
introducción de GoldenEye como un caso reproducible de tirones. La carga
automática de 1800 VI ya abarca esa escena. Los registros agrupan los datos
en ventanas de 300 VI sin marcar el inicio y el final de los logos, así
que no permiten atribuir un tirón a un fotograma o a una espera concreta.
Se conserva la afinidad de la compilación normal. La comparación pendiente
debe medir la cadencia de imagen y los cortes de audio durante esos logos
con ambas afinidades.

### Registro de la introducción de GoldenEye

Las WUHB de captura mantienen el mismo programa automático de 1800 VI.
Ejecuta GoldenEye una vez con **RetroU64 Profile** y otra con **RetroU64
Audio Core 0**, con salida a TV habilitada y la misma configuración.
Ambas vuelven solas a la biblioteca. Conserva `multicore-profile.log`, su
rotación `.1` y los dos archivos `multicore-core2-pace.bin` y
`multicore-core0-pace.bin` del mismo directorio de logs.

`python tools/compare_multicore_pace.py LOG_A LOG_B` compara los intervalos
entre cambios de imagen en TV. Se puede acotar la escena por VI. Los
underruns se observan una vez por VI y se correlacionan con el mismo reloj
de Wii U. La proximidad entre eventos no demuestra causalidad y un cambio
de imagen en TV puede repetir el mismo fotograma del juego. El analizador
cuenta por separado los saltos de captura.

Las dos capturas de 1800 VI terminaron con código 0 y sin interrupciones
de audio RSP adelantadas, tareas pendientes ni saltos de secuencia en los
intervalos analizados. La comparación completa arrojó:

| Núcleo de audio | Underruns | Intervalos de TV >25 ms | p95 de intervalos | VI nuevos preparados / identificados en TV |
|---|---:|---:|---:|---:|
| 2 | 20 | 64 | 16,70 ms | 1450 / 1403 |
| 0 | 8 | 229 | 33,37 ms | 1451 / 1240 |

El usuario observó menos tirones con el núcleo 0 y que la animación llegó
más lejos. La reducción de cortes de audio es compatible con una mejor
percepción, pero los intervalos de TV cubren la secuencia completa. No
identifican por sí solos el tramo exacto de los logos. Ambas ejecuciones
alcanzaron 1800 VI. El último VI identificado en TV fue 1800 con el núcleo
0 y 1798 con el 2. Ese dato no mide por sí solo la fluidez. Se mantiene la
afinidad conservadora hasta contrastar el tramo observado.

La siguiente compilación registra dos pulsaciones físicas de **A en el
GamePad**. Pulsa una vez al aparecer el logo 3D de Nintendo y otra cuando
desaparezca el de Rare. La pulsación que abrió la ROM queda excluida si se
mantiene presionada. Los botones de juego siguen silenciados durante la
prueba. Repite en ambas apps con la misma salida a TV y espera el regreso
automático a la biblioteca. Conserva las dos rotaciones de perfil y los
dos binarios de presentación. `python tools/compare_multicore_pace.py
--marked LOG_A LOG_B` recorta la comparación al reloj registrado para las
dos pulsaciones de cada ejecución.

Las marcas del 2026-12-08 delimitaron los VI 419–902 en núcleo 2 y
426–920 en núcleo 0. Al comparar el rango común 426–902, el núcleo 0
registró 16 intervalos de TV mayores de 25 ms y ningún underrun, frente a
55 y 6 en el núcleo 2. El p95 pasó de 33,37 ms a 16,69 ms. Ambas variantes
alcanzaron 1800 VI, completaron sus tareas y volvieron a la biblioteca
con resultado 0. Se valida la ventaja en esa escena. Se conserva el
núcleo 2 como valor general dado que los resultados de secuencia completa
variaron entre rondas y aún falta cobertura en más juegos.

## RC64-F10 · Perfil de referencia GX2

**RetroU64 GX2 Profile** registra el trabajo muestreado del backend GX2
durante el tramo marcado, con el trabajador de audio RSP en el núcleo 0.
La primera compilación diagnóstica lo tenía en el núcleo 2. Para medir
cambios del backend a partir de esta referencia, la afinidad de audio se
mantendrá idéntica en ambas compilaciones de comparación. El perfilador
existente toma muestras de GPU aproximadamente cada diez fotogramas y
reporta tiempo ocupado, tiempo ocioso y las categorías de operaciones
que alcanzó a medir. Las muestras agregadas ayudan a elegir qué investigar
en el backend; no corresponden uno a uno a los tirones de la TV.

En Wii U con Aroma, abre GoldenEye con salida a TV y marca con **A** la
aparición del logo de Nintendo y la desaparición del de Rare. Espera el
regreso automático a la biblioteca. Conserva `retrordp-profile.log` y
`retrordp-pace.bin` de `sd:/retrou/logs/n64/`. El log debe incluir las
dos marcas, al menos una muestra GPU y salida con resultado 0.

Primera captura validada el 2026-12-08. Los logs corresponden a dos
arranques de GoldenEye de 1800 VI con resultado 0:

| Núcleo de audio RSP | Muestras GPU | Ocupación media | Máximo muestreado | Espera de comandos | Copias al final |
|---|---:|---:|---:|---:|---:|
| 0 | 46 | 2,76 ms | 4,46 ms | 0,88 ms | 0,91 ms |
| 2 | 49 | 2,57 ms | 4,32 ms | 1,74 ms | 0,72 ms |

Los rangos marcados difieren (429–901 y 411–920 VI) y el archivo binario
se reutiliza entre ejecuciones. Ambos perfiles agregados son válidos,
pero el binario adjunto más reciente solo corresponde a la ejecución
con núcleo 0. Las copias al final fueron la categoría más costosa
en las dos capturas. Una carga GPU media menor que un período de TV
no descarta picos que quedaron fuera del muestreo.

La WUHB de seguimiento conserva el audio en núcleo 0 y separa, dentro
del mismo perfil, la preparación del marco y la copia final de TV y
GamePad. Repite el procedimiento con esa compilación y conserva el log
con `RETRO-RDP scan_profile=v2` y su binario de cadencia. Las categorías
de preparación aparecen cuando las dimensiones requieren un marco
intermedio.

El perfil v2 completó 45 muestras con audio en núcleo 0, 1800 VI y
cierre con resultado 0. Copiar a TV costó 1,54 ms y al GamePad 0,47 ms
por fotograma muestreado. Con el ajuste probado, ambas salidas usaron
directamente el marco de 640×480. El usuario identificó tirones también
en la secuencia posterior de los puntos blancos, la mira y Bond caminando.

### Comparación de copias de salida

El par v3 conserva el audio RSP en núcleo 0. **RetroU64 GX2 Profile**
presenta en TV y GamePad. **RetroU64 GX2 TV** omite únicamente la
preparación y copia de la imagen hacia el GamePad durante el juego. El
GamePad sigue siendo el mando. La compilación normal mantiene su ruta.

En ambas apps, usa la misma TV y configuración, y pulsa **A** cuatro
veces: al aparecer Nintendo, al aparecer Rare, al aparecer los puntos
blancos y cuando Bond dispara. Suelta el botón entre marcas. El disparo
delimita el tramo de la mira porque el corte automático a los 2400 VI
ocurre durante la animación de la sangre en la prueba del usuario. El
perfil de GPU agrega el tramo entre la primera y la cuarta marca. El
comparador de cadencia recorta los dos tramos por separado con
`--scene logos` o `--scene mira`.

Conserva `retrordp-profile.log`, `retrordp-profile.log.1`,
`retrordp-dual-pace.bin` y `retrordp-tv-pace.bin` en el mismo directorio.

La captura de solo TV completó los 2400 VI y las cuatro marcas, con
perfil GPU v3 y resultado 0. El binario de TV y GamePad corresponde por
nombre y hora a la rotación `.log.1`, con tres marcas y fin manual en
VI 2288. Esa sesión no dejó un perfil GPU completo. La rotación `.log.2`
fue un intento anterior que acabó en VI 680 con dos marcas y cuyo binario
fue reemplazado. Los rangos de VI comunes se usaron como comprobación
parcial; el tramo de los logos solo tenía 23 intervalos de TV medibles en
la sesión dual. No se atribuye una mejora de cadencia al cambio de salida
con esta evidencia. Basta repetir TV y GamePad con las cuatro marcas y
guardar el binario existente de solo TV.

La repetición de TV y GamePad completó cuatro marcas, 2400 VI y resultado
0. La GPU ocupó 4,48 ms por fotograma muestreado frente a los 3,87 ms de
solo TV en el resumen anterior. La copia de GamePad se midió en 0,44 ms.
En la captura dual, los logos tuvieron 28 intervalos superiores a 25 ms
y la mira 49, sin underruns en esos dos tramos. La microSD ya no contiene
el binario de solo TV ni su rotación de perfil. Se conservó una copia
verificada de la captura dual en el directorio local de compilación.
La comparación de cadencia queda pendiente de recuperar el binario y
log de solo TV o repetir únicamente esa variante.

La repetición de solo TV completó las cuatro marcas y 2400 VI, con
audio en núcleo 0 y resultado 0 en ambos perfiles. La ocupación GPU
media muestreada bajó de 4,48 ms a 3,83 ms. Los resultados de TV fueron:

| Tramo | TV y GamePad, intervalos >25 ms / underruns | Solo TV, intervalos >25 ms / underruns |
|---|---:|---:|
| Nintendo → Rare | 28 / 0 | 36 / 6 |
| Puntos blancos → disparo | 49 / 0 | 56 / 7 |

No se adopta la omisión de la salida GamePad como solución a los tirones.
Las duraciones se delimitaron a mano y difieren entre ejecuciones.

### Esperas asociadas a los tirones

La siguiente WUHB registra esperas de al menos 2 ms del hilo de CPU
por tareas de vídeo y del hilo gráfico por espacio para presentar o por
la finalización de un fotograma anterior. Mantiene ambas salidas y
audio en núcleo 0. El binario conserva las esperas con el mismo reloj
de las presentaciones y marcas de audio. `--waits --scene logos` o
`--waits --scene mira` informa cuántos intervalos largos solapan cada
tipo de espera. El solapamiento da indicios, no prueba causalidad.

Repite una vez la prueba de cuatro marcas con esa WUHB. Conserva
`retrordp-profile.log` y `retrordp-dual-pace.bin`. El encabezado de
la captura debe incluir `wait_profile=1`.

En la captura de Wii U, las esperas con plazo del hilo de CPU por tareas
gráficas coincidieron con 44 de 47 intervalos largos en los logos y 58
de 65 en la mira. Las esperas de finalización de un fotograma anterior
de GX2 coincidieron con 8 y 5, respectivamente. El solapamiento puede
reflejar tanto trabajo gráfico tardío como una espera por regulación.
La captura terminó con 2400 VI, cero tareas pendientes y resultado 0.

### Límite experimental para la espera con plazo

**RetroU64 GX2 Wait Cap** limita a 1000 µs cada espera con plazo del
despachador por una tarea gráfica, excepto en el camino de microcódigos
de señal que requieren sincronización particular. Las tareas inconclusas
se vuelven a consultar mediante el evento existente. Se conservan las
esperas obligatorias, ambas salidas y audio RSP en el núcleo 0.

Repite las cuatro marcas una vez con la candidata. Conserva
`retrordp-waitcap.log` y `retrordp-waitcap-pace.bin`. El log debe incluir
`gfx_wait_cap_us=1000`. Compara los intervalos de TV y underruns por
tramo, el número de tareas despachadas y retiradas y el cierre con la
captura de referencia. El tope de una espera individual no es un límite
del tiempo de todo el fotograma.

La variante completó los 2400 VI y el cierre con resultado 0. Se
retiraron las 1970 tareas gráficas y 1159 de audio, sin audio adelantado
ni pendiente. No registró esperas de CPU de 2 ms o más, que es el
umbral de ese instrumento.

| VI comunes | Métrica | Referencia | Tope de 1 ms |
|---|---|---:|---:|
| Logos 406–883 | Intervalos >25 ms | 46 | 30 |
| Logos 406–883 | Máximo | 550,55 ms | 233,57 ms |
| Mira 1215–1672 | Intervalos >25 ms | 59 | 37 |
| Mira 1215–1672 | Intervalos >200 ms | 2 | 4 |
| Mira 1215–1672 | Máximo | 216,88 ms | 383,72 ms |

El usuario percibió más pausas. En la mira disminuyeron los intervalos
largos, pero aumentaron los más severos. Los picos cercanos a los VI
1430, 1499, 1550 y 1671 aparecen en ambas variantes. Se conserva el
despacho habitual. Queda aislar el trabajo de CPU y del hilo gráfico
cerca de esos VI antes de probar otro cambio de espera.

### Medición de los picos de la mira

La WUHB diagnóstica en `native/build/retrordp-spikes/` usa la espera
habitual, salida TV + GamePad y audio RSP en el núcleo 0. Guarda en
memoria los intervalos de al menos 25 ms entre los VI 1380 y 1730.
Al terminar escribe `spike_profile=1` y una línea `VI-SPIKE` por intervalo
en `retrordp-profile.log`. Incluye el tiempo del manejador del VI anterior,
el tiempo transcurrido entre su salida y el VI siguiente, la compilación
dinámica, el intérprete y los contadores gráficos. Las medidas pueden
solaparse porque los hilos corren en paralelo. El PC registrado corresponde
a la entrada del VI siguiente. El binario de tiempos conserva la ruta
`retrordp-dual-pace.bin`.

En Wii U, abrir GoldenEye y pulsar A al aparecer Nintendo, Rare, los puntos
blancos y al disparar Bond. Dejar que vuelva solo a la biblioteca a los
2400 VI. Conservar juntos el log y el binario de esa ejecución.

La captura del 8 de diciembre completó 2400 VI, 1970 tareas gráficas y
1159 de audio. Los intervalos que terminan en los VI 1432, 1552 y 1672
duraron 239,62, 236,71 y 384,24 ms. Los tres siguen a registros de
lecturas del Controller Pak. El intervalo de 485,67 ms que termina en
el VI 1501 acumuló 483,76 ms en el manejador del VI 1500, justo cuando
el perfil escribe su resumen periódico. En esos cuatro intervalos el
tiempo de espera gráfica medido en CPU fue cero. El log del motor se
escribía directamente en la SD. El log de la biblioteca también muestra
descargas concurrentes. Estos indicios aún no identifican por sí solos
la causa de los picos.

En el intervalo común VI 1215–1672, la captura nueva registró 80
intervalos de TV superiores a 25 ms y un máximo de 500,50 ms. La
referencia anterior registró 59 y un máximo de 216,88 ms. En ambas
capturas la mediana fue de 16,68 ms y el percentil 95 de 33,37 ms.

Para aislar las escrituras del motor, repetir la misma prueba con la
WUHB de `native/build/retrordp-ramlog/` y conservar el ajuste actual de
descargas. Esta variante acumula hasta 64 KiB del log del motor en
memoria durante la ejecución y vuelca la captura al terminar. Confirmar
`engine_log=memory`, el mismo número en `bytes` y `written`, y
`dropped=0` antes de comparar los mismos VI. Si se fuerza el cierre
antes del volcado, la captura en memoria se pierde.

### Resultado del log en memoria

En Wii U/Aroma se completaron dos sesiones seguidas de 2400 VI: una
sin pulsaciones y otra reabriendo GoldenEye desde la biblioteca y
registrando las cuatro marcas. Las dos volcaron el log completo, sin
mensajes descartados. La segunda completó 2121 tareas gráficas y
1159 de audio, sin tareas pendientes al volver a la biblioteca.

En los VI 1215–1672, la pausa máxima de TV bajó de 500,50 a 33,38 ms,
los intervalos de más de 25 ms de 80 a 54 y los cortes del búfer de
audio de seis a cero. El usuario no percibió tirones en la pasada con
marcas. Los picos de más de 200 ms no se reprodujeron.
El analizador ahora usa las marcas de VI para descontar el acumulado del
motor gráfico tras reabrir una ROM. La última captura binaria corresponde
a la pasada con marcas. El archivo de texto anterior conserva la
pasada sin marcas, cuyo binario fue reemplazado por la última captura.

El intento inicial se congeló después de que el frontend registrara
la etapa 10 («ejecutando»). Los archivos conservados no contienen el VI
del bloqueo ni un volcado que permita atribuirle una causa. La medición
de rendimiento queda validada para esta escena. La comprobación pendiente
era el arranque en frío con la misma WUHB, que el usuario confirmó el
8 de diciembre tras repetir las cuatro marcas. El congelamiento inicial
quedó como un fallo aislado sin causa atribuida.

## RC64-F11 · WUHB normal

La WUHB normal usa `retrou_rpx.log` para las transiciones y errores
del frontend. Los logs del motor y GX2, el registro en memoria y
las capturas de rendimiento quedan reservados a las WUHB de
diagnóstico. La candidata local está en
`native/build/retrou64-ui-log/wiiu/apps/RetroN64U/RetroN64U.wuhb`.
En Wii U/Aroma, abrir GoldenEye, comprobar HOME, guardar y cargar
un estado, volver a la biblioteca y abrirlo de nuevo. Verificar que
`retrou_rpx.log` registra ambas sesiones y que los archivos de
diagnóstico anteriores conservan su fecha de modificación.

El 8 de diciembre el usuario confirmó una partida prolongada de GoldenEye
y una prueba adicional de Mario Kart 64, sin tirones ni bloqueos y con
arranque fluido. En
`retrou_rpx.log` figuran HOME en ambos juegos, tres operaciones de estado
exitosas en GoldenEye, dos cierres de sesión con resultado 0 y salida
limpia de la aplicación. El directorio de logs de N64 contenía solo el
log de la interfaz. El registro permite confirmar el cambio de ROM en la
misma instancia. Los resultados de estado no identifican el tipo de
operación, y esta captura no incluye una segunda apertura de GoldenEye.
La regresión pendiente de las demás apps se registra como RTU64-SET.

## Calidad de imagen después del motor

1. **Filtro de salida.** Añadir una opción Nítido/Suave a la presentación
   final. Probar muestreo puntual y bilineal en TV y GamePad con el mismo
   aspecto y modo de escala. Verificar el texto, los elementos 2D y que
   el modo entero conserve bordes nítidos.
2. **Filtro de texturas 3D.** Exponer, como opción, el filtrado de tres puntos
   de N64 o el bilineal que permita el backend. Verificar superficies 3D,
   transparencias, texturas de interfaz y efectos especiales. Conservar la
   opción existente como referencia por juego.
3. **Resolución interna.** Evaluar resolución nativa y un primer escalón
   superior en juegos representativos. Medir tiempo de fotograma,
   memoria de framebuffer y cortes de audio antes de ampliar los valores.
4. **Antialiasing de salida.** Evaluar un filtro de bordes ligero después
   de los pasos anteriores. Comprobar que no difumine texto ni elementos 2D.

Medir las opciones de una en una, con capturas de la misma escena, tiempos
de fotograma y underruns en Wii U. Revisar los defectos gráficos del motor
por separado de los ajustes estéticos. Esta fase comienza después del
trabajo del motor de RetroU64.
