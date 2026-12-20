# Suite de pruebas — MSX/FBNeo y ajustes por ROM (2026-12-01)

> Actualización 2026-12-02: el usuario confirmó la ronda y las pruebas pendientes de estados OK en continuidad con Wii U WUHB/Aroma. Esta suite conserva los casos originales; prevalece el [registro v0.2.2](hardware-release-v0.2.2.md). RPX/Tiramisu sigue pendiente de confirmación para esta ronda (REL-4).

**Esta compilación está pendiente de Wii U física.** Las marcas OK de v0.1.0 más abajo son históricas y no validan esta tanda. Paquete actual: `v0.2.0`, con C-BIOS integrada; binarios de la ronda anterior, sin cambios de motor. Preparado para pre-release autorizado bajo xoloDev-games; no representa validación física.

## Resultado comunicado de la ronda anterior — 2026-12-01

El usuario confirma **AS-9/MSX-8 y CFG-ROM-5 OK** y aclara que probó **solo Cemu con WUHB**. El OK de las demás pruebas no incluye juegos de FBNeo. Se levanta el bloqueo por descargas, pero **NEO-1..6, CPS-1..5 y FB-NAV-1 siguen pendientes**, además de la configuración/regresión aplicada a FBNeo. Arranque BOOT-4 confirmado anteriormente no equivale a ejecutar su biblioteca.

La ronda completa sigue pendiente de Wii U física y RPX; la vibración física N64 no se da por validada en Cemu. REL-4 es parcial y LIC-1 registra por separado la revisión documental de licencias y ausencia de solicitudes de apoyo. No se solicita repetir en Cemu las pruebas ya aprobadas de las otras apps.

Cobertura mínima pendiente de FBNeo (un juego de cada fila; AES/MVS se comprueban como modos y CD/CDZ como modelos):

| Familia | Carpeta bajo `retrou/roms/` | Ejemplo del catálogo de esta compilación |
|---|---|---|
| Neo Geo AES/MVS | `neogeo/` | Metal Slug (`mslug.zip`), probar ambos modos cuando estén disponibles |
| Neo Geo CD/CDZ | `neogeo/` | Un juego en edición CD, inicialmente CUE/BIN; requiere firmware CD compatible |
| Neo Geo Pocket monocromo | `pocket/` | King of Fighters R-1 (`ngp_kofr1.zip`) |
| Neo Geo Pocket Color | `pocket/` | Sonic Pocket Adventure (`ngp_sonic.zip`) |
| CPS-1 | `cps/` | Street Fighter II (`sf2.zip`) |
| CPS-2 | `cps/` | Street Fighter Alpha 3 (`sfa3.zip`) |
| CPS-3 | `cps/` | Street Fighter III 3rd Strike (`sfiii3.zip`) |

Los nombres son drivers de esta revisión, no instrucciones para renombrar un dump diferente. Verificar contenido con el DAT correspondiente; Pocket usa romsets FBNeo, no un NGP/NGC suelto renombrado a ZIP. Esta compilación filtra el registro a las familias de la tabla, aunque FBNeo upstream tenga más sistemas. Las categorías visibles agrupan Neo Geo, Pocket y CPS, más Todos.

Instalación DOC-3 pendiente: extraer el ZIP en una SD de prueba y comprobar `wiiu/apps/`, `retrou/config/msx/system/Machines/` y `Databases/`, iniciar un cartucho con Automático y conservar los datos anteriores al actualizar. No hace falta descargar otro ZIP de C-BIOS.

El procedimiento de abajo conserva la secuencia histórica del bloqueo ya superado; no constituye una solicitud de repetir pruebas aprobadas.

## Incidencias FBNeo posteriores — 2026-12-01

**FB-COLOR-1:** usuario muestra CPS y Metal Slug con colores cian. La conversión XRGB8888 de renderer y miniaturas toma los primeros tres bytes como R/G/B; Libretro define el entero en endian nativo y PowerPC almacena X/R/G/B. Comprobación local: blanco 0x00ffffff termina como (0,255,255). Corregir y verificar patrones primarios/blanco, RGB565, miniaturas y regresión de las apps antes de darlo por resuelto. El usuario autorizó la corrección: imagen y miniaturas usan `frame_pixel.hpp` para leer el entero nativo mediante memcpy y extraer R/G/B; X se ignora y alpha es 255. RGB565 conserva exactamente sus ramas anteriores. Hay una prueba host nueva con 4.096 colores, datos desalineados y filas con relleno. Las seis suites host pasaron y las seis apps WUHB/RPX compilaron. Las ramas RGB565 se compararon con el paquete previo y permanecen idénticas. El usuario confirmó después que los colores quedaron solucionados en Cemu/WUHB. Miniaturas nuevas y Wii U/RPX siguen pendientes.

Pruebas tras instalar los nuevos WUHB/RPX del ZIP actualizado:

| ID | Comprobación pendiente | Resultado esperado |
|---|---|---|
| FB-COLOR-1 | Abrir Metal Slug y el CPS que mostraba el tinte; revisar blancos, rojo/verde/azul y pantalla de error del core si aparece. | Colores normales, sin tinte cian ni canales desplazados. |
| FB-COLOR-1 / CPS-4 / NEO-6 | Crear un estado nuevo en cada juego y revisar su miniatura; cargarlo, cerrar y reabrir. | Miniatura con el mismo color que el juego y estado recuperado. Las miniaturas antiguas no se regeneran hasta volver a guardar el slot. |
| REL-4 | Abrir una ROM en NES, SNES, GBA y MSX; revisar colores y una miniatura nueva. N64 conserva su captura propia. | Sin regresiones del render y guardado ya probados. Validar WUHB y RPX en sus entornos, sin confundir Cemu con Wii U. |
| NEO-3 | Instalar el ngp.zip propio compatible y probar un Pocket monocromo y uno Color. | El core ya no informa que faltan BIOS; juego y colores correctos. |

**NEO-3:** Mazy Mini tiene el CRC correcto f7180631, pero el log no encuentra el set BIOS ngp en ninguna ruta. La carpeta recomendada es `sd:/retrou/config/fbneo/system/fbneo/ngp.zip`, con las BIOS Pocket de 65536 bytes cada una y CRC 6232df8d (monocromo) / 6eeb6f40 (Color). El nombre interno del driver BIOS ngp_ngp no cambia la búsqueda externa de ngp.zip. Los ZIP de juegos no sustituyen firmware. Repetir Pocket/Color cuando el usuario aporte el set compatible.

Paquete local con C-BIOS ya verificado por extracción simulada, hashes de doce ejecutables, manifiesto/licencias y nueve ROM C-BIOS; no acredita juegos FBNeo ni instalación en Wii U.

## Descargas FBNeo — AS-10

El usuario reportó fallo total de imágenes. Los logs muestran HTTP404 de los índices antiguos y peticiones a metadatos inexistentes. Se sustituyen por los índices GitHub por carpeta `Named_Boxarts` y `Named_Snaps` de cada familia; CPS-1/2/3 comparten origen y se consultan una sola vez por lote. La consulta recursiva del árbol arcade completo falló, mientras los subárboles de 6.482 portadas y 12.268 capturas respondieron sin truncado. Se verificaron diez PNG reales, portada/captura para Neo Geo, CD, Pocket, Color y arcade, y seis suites locales.

| ID | Prueba pendiente | Resultado esperado |
|---|---|---|
| AS-10 / NEO-5 / CPS-3 | Descargar portadas y fondos automáticamente y después manualmente en FBNeo. Probar Metal Slug, el CPS habitual y títulos de Pocket/Color/CD presentes en sus catálogos. | Recursos válidos en su familia, sin fallo global de índices. BIOS faltante no impide probar assets de biblioteca. |
| AS-10 | Navegar/cambiar vista y entrar/salir de ajustes durante el lote; dejarlo terminar. Usar Solo faltantes y probar Reemplazar sobre una imagen existente. | UI/progreso siguen respondiendo. Un fallo de red conserva las imágenes anteriores. |
| AS-10 | Comprobar año arcade (Metal Slug: 1996) y datos disponibles de un Pocket comercial; incluir un homebrew sin recurso. | Año del DAT FBNeo, campos Pocket de su fuente. Una ausencia individual no se interpreta como conexión caída. No se inventa desarrollador a partir del editor. |

La fuente arcade no publica DATs individuales de desarrollador/género; se descarga el año del DAT conjunto. Pocket/Color conservan sus DATs de desarrollador, género y año. No hay fuente por esos campos para Neo Geo CD en las rutas verificadas; no se solicitan URLs inexistentes ni se reutilizan datos arcade para CD. Alias de metadata solo normalizan puntuación y etiquetas del mismo título; valores regionales contradictorios quedan sin asignar.

Aclaración Pocket posterior: pacman.zip contiene los archivos del arcade original, no Pac-Man Pocket (CRC 21e8cc15). El frontend lo clasifica como ngp_pacman por coincidencia de nombre (FB-CAT-1), asunto separado de AS-10. También sigue sin encontrarse ngp.zip. Los dos requisitos (ROM Pocket y BIOS compatibles) deben satisfacerse para probar NEO-3; mover/comprimir/renombrar el arcade no lo convierte. Color confirmado OK por el usuario en Cemu.

## Procedimiento de la corrección anterior: bloqueo previo por AS-9

El usuario informa que CFG-ROM-5 parece funcional en Cemu, pero **test.3 sigue congelándose con descargas automáticas y manuales**. Las demás pruebas quedan bloqueadas hasta superar AS-9; no repetirlas todavía ni marcar hardware OK.

Los registros independientes localizan GBA en frame 200 y MSX en frame 2314, ambos en `artwork`, mientras el trabajador sigue descargando. GBA incluso termina 164 recursos sin que la UI avance. Esto acota la espera al procesamiento de imágenes; no identifica por sí solo la llamada concreta ni permite afirmar que es solo pérdida de input.

Test.4 elimina la condición de espera del cargador de imágenes: el trabajador comprueba su cola con reposos de 10 ms cuando está inactivo y la UI usa intentos sin espera para solicitar/recibir imágenes. Las solicitudes ocupadas se reintentan en el próximo frame. Se conserva la cola de dos resultados y la decodificación fuera del render. El observador distingue `artwork_request`, `artwork_receive`, `artwork_upload` y `artwork_evict` para separar sincronización, subida y liberación de texturas si persiste el fallo. Es una corrección candidata, aún sin validar en Cemu/Wii U.

Instalar las apps conservando `retrou/`; no borrar configuración, partidas ni imágenes. No se operó Cemu ni se escribió en su SD para preparar esta tanda.

| ID | Pasos | Resultado esperado |
|---|---|---|
| AS-9 / MSX-8 — primero | En GBA, SNES y MSX, activar auto-descarga en Solo faltantes y reiniciar la app. Durante el lote navegar, cambiar vista y entrar/salir de Ajustes. Dejar terminar y solicitar también descarga manual de portadas y fondos. Si ya no quedan archivos pendientes, usar Reemplazar para generar trabajo real, conservando imágenes previas si falla la red. | UI, sonidos, mando y progreso siguen respondiendo durante y después del lote automático y manual. Una ausencia individual de portada no congela la app. Conservar logs al primer fallo; no continuar la suite si se congela. |
| CFG-ROM-5 | Ya reportado como aparentemente funcional por el usuario. Completar persistencia/restablecer en Wii U cuando AS-9 pase. | Persisten las excepciones; conserva mapas, saves y estados anteriores. |
| Resto de la suite | Bloqueado hasta superar AS-9/MSX-8. Incluye Mazy/MSX-6, CFG-ROM restantes, MSX/Neo Geo/CPS, N64-15 y REL-4. | Reanudar solo tras confirmar descargas estables. |

Si se congela, conservar `retrou_ui.log`, `retrou_scan.log` y `retrou_rpx.log` en `retrou/logs/<app>/` (con rotaciones `.1` y `.2`) y log Cemu antes de abrir otra app. El observador independiente registra frame, etapa, error VPAD, botones/eventos de mando y contadores de descarga; emite también por OSReport. `UI stalled` significa que no detectó avance de frames en tres segundos: puede ser una operación larga y no prueba por sí solo un deadlock. Tiene límites de registro, no reinicia la app y no cambia input/GPU. N64 conserva su diagnóstico propio. No pedir el menú del sistema Wii U en Cemu.

Pruebas locales: las cinco suites pasan, incluida una nueva prueba del cargador con 3.000 consultas/cambios de navegación y escrituras simultáneas en otro hilo, cancelación y lectura posterior. No reproduce CafeOS ni valida GX2. Las consultas reales previas de GitHub/PNG pasaron para MSX, GBA y SNES; no aseguran que cada título tenga assets ni validan TLS en Wii U.

## Primera ronda para test.2

El usuario comprobó NES/SNES/N64 en Cemu con test.1. GBA se cerró antes de terminar el escaneo y FBNeo no dejó `main_enter`. No son resultados de hardware ni se considera corregido un bloqueo solo por compilar.

Resultados de test.2, usuario 2026-12-01, entorno Cemu según los logs compartidos: **BOOT-4, BOOT-5, UI-14 y UI-15 OK; NAV-12 OK a 60 FPS estables**. Siguen pendientes de Wii U. **MSX-7 falla** y se reporta bloqueo tras varios intentos. La inspección de la SD de Cemu confirma que aún no existen `retrou/config/msx/system/Machines` ni `Databases`; cada intento registrado devuelve «Falta Machines» antes de `RplCore loadGame`. Primero instalar el paquete libre separado y usar un cartucho con Auto. El log conservado no permite identificar la causa del bloqueo; no hay evidencia de que blueMSX ejecutara una ROM en esos intentos.

Prueba posterior de Mazy, misma fecha: Machines/Databases ya instalados; `Mazy-cartucho.rom` carga con fallback de `MSX2+` a `MSX2+ - C-BIOS`, seguido de `retro_load_game ok` y tres frames completos registrados. El usuario jugó y reportó congelamiento; no comprobó si HOME o audio seguían activos. El cartucho coincide por SHA-256 con el homebrew original de prueba (`57a7e1bfc8c23e59b59dc2fadc69cc710015d3ce335ace144efd7d0de52467f8`). No hay excepción/traza del fallo en los logs; solo se registran los primeros tres frames del core. Descargas de assets devuelven 404 en paralelo; esto no demuestra relación causal. Incidencia abierta en **MSX-6**, MSX-7 ya supera la carga inicial en Cemu y conserva pendiente de Wii U. Para acotar una repetición, anotar duración, acción, si la imagen/audio avanzan y respuesta de HOME; conservar logs antes de reiniciar. No exigir repetir un bloqueo sin datos nuevos de diagnóstico.

Bloqueo posterior **en biblioteca sin abrir ninguna ROM**, confirmado por el usuario el 2026-12-01: arranque actual con 1.131 juegos y 2.262 recursos pendientes. El log no contiene `RplCore loadGame`; el hilo de descarga continúa solicitando recursos mientras la interfaz se reporta congelada. El índice MSX del servidor devuelve 404 y se siguen probando nombres por recurso. Evidencia en `native/build/msx-library-20261201/`. Registrar **MSX-8** por separado de Mazy/MSX-6 y **AS-9** por el fallo HTTP confirmado. No atribuir el bloqueo de biblioteca a una ROM o a C-BIOS ni asegurar que los 404 son su causa. El menú HOME del sistema Wii U no está disponible como comprobación en esta prueba de Cemu; no pedir esa prueba. El usuario comparará con otra app; observar animación/audio, respuesta a mando y touch si sucede otra vez ayuda a acotar entrada frente a bucle UI.

Comparación con GBA, 2026-12-01: el usuario reporta 82/82 fallos de assets, congelamiento sin sonidos de menú y barra inmóvil tanto en GBA como en MSX. La copia `native/build/shared-library-freeze-20261201/` conserva el log GBA: el trabajador termina un lote con `fin gba fallos=82` aunque la interfaz se reportó congelada. Los fallos incluyen títulos sin coincidencia y recursos con HTTP404; no son 82 peticiones equivalentes con la misma causa. El log de aplicación GBA no contiene una carga de ROM y su último hito es `covers_refreshed`. Esto orienta a una ruta común de UI/descargas/presentación, pero no identifica aún la llamada que se detuvo ni prueba causalidad de la descarga. Conservar evidencias separadas por app al continuar la comparación.

Comparación controlada posterior, 2026-12-01: el usuario desactivó descargas automáticas en **GBA, SNES y MSX** y pudo jugar sin bloqueos. Esto acota el desencadenante a las descargas de imágenes o su actualización en la UI compartida; el código sigue intentando metadata al arrancar incluso con auto-descarga desactivada. Aún no se conoce la llamada exacta ni se valida estabilidad prolongada en hardware. Mantener MSX-8 abierto hasta corregirlo y repetir con descargas activas.

**CFG-ROM-5**, misma ronda: MSX muestra error al guardar ajustes por ROM; el log contiene `rom_controls_save_failed` antes de cargar Boomerang. `config/msx/rom-options/` no existe, mientras `auto.conf`/`view.conf` sí fueron guardados. La función compartida `makeDataDirectory` recorre desde los padres virtuales de `/vol/external01`; es una candidata al fallo que requiere diagnóstico de errno/etapa o corrección y prueba. Evidencia en `native/build/msx-rom-options-20261201/`. No declarar confirmado el errno ni cambiar firmware por este error. Al corregir, probar creación desde carpeta ausente, segundo guardado, reapertura/restablecimiento y conservación de archivos anteriores en las seis apps.

| ID | Pasos | Resultado esperado |
|---|---|---|
| BOOT-4 | Abrir FBNeo actualizado con una biblioteca pequeña; esperar a biblioteca. Abrir/cerrar una ROM propia válida. | Llega a biblioteca y mantiene respuesta. Conservar `retrou/logs/fbneo/retrou_scan.log` y log de Cemu si falla. |
| BOOT-5 | Abrir GBA actualizado con la biblioteca habitual (221 ROMs en el diagnóstico); recorrerla y ejecutar una ROM. Repetir arranque. | Completa `rom_scan_ready`, entra a biblioteca y no se cierra. Conservar `retrou/retrou_gba.log` si falla. |
| MSX-7 | Extraer `RetroU-MSX-CBIOS-test.zip` en la raíz de la SD; probar cartucho con preset Auto. | Encuentra Machines/Databases y puede iniciar cartuchos compatibles con C-BIOS. DSK/CAS/turboR requieren otro firmware; no se validan con este paquete. |
| MSX-8 | Tras diagnóstico/corrección, permanecer y navegar en biblioteca sin abrir ROM, comparando descarga automática activa y desactivada. | Biblioteca conserva respuesta; registrar si audio/imagen avanzan y si mando/touch responden. En Cemu no exigir abrir el menú del sistema Wii U. |
| AS-9 | Tras corregir el origen de assets, descargar portadas/fondos MSX/MSX2 de títulos presentes en su catálogo. | Descargas válidas; ausencias individuales diferenciadas de servidor/índice caído, sin miles de peticiones a un origen que devuelve 404. |
| UI-14 | Observar splash de TV en las seis WUHB. | Panel completo y centrado, sin borde derecho cortado. RPX no garantiza mostrar splash de WUHB. |
| UI-15 | Revisar icono, splash TV/GamePad y Mapear botones en MSX/FBNeo. Recorrer acciones de FBNeo. | Yamaha MSX y arcade stick de ocho botones según referencias. Indicadores de FBNeo alineados con palanca/botones. Los botones de joystick MSX no se señalan falsamente como teclas físicas. |
| NAV-12 | En las seis apps, recorrer rápidamente Cards/Lista/Carrusel con carátulas, cambiar letras/categoría y volver. Repetir con descargas activas y tras abrir/cerrar N64. | Mando responde durante las cargas, imágenes aparecen al terminar y corresponden al juego correcto; sin pausas cercanas a 4 FPS ni texturas corruptas. No arranca ROM al deslizar. |

Después de estas seis pruebas, continuar con los IDs de configuración, motores, vibración y regresión listados abajo; siguen pendientes de hardware.

## Preparación y orden

1. Respaldar `sd:/retrou/config/`, `saves/`, `snap/` y `n64/`. Conservarlos al instalar los seis WUHB de `dist/wiiu/apps/`, o los RPX del ZIP para Tiramisu. No mezclar ejecutables de tandas distintas: comprobar `build-manifest.json` y `SHA256SUMS.txt`.
2. Preparar juegos propios de prueba y firmware compatible según [rutas y uso](expansion-usage.md). MSX necesita Machines y Databases; FBNeo necesita los romsets de su revisión. No usar los archivos ficticios de las pruebas locales como juegos.
3. Probar primero arranque y una ROM sencilla por app; después configuración/mandos, medios y guardados; al final audio prolongado y regresiones. Probar CPS-3 por separado: compilar el core no garantiza velocidad adecuada en Wii U.
4. Repetir las pruebas de arranque, HOME, guardados y salida en **Aroma y Tiramisu**, registrando el entorno en cada resultado. Un OK en WUHB no valida RPX.
5. Tras un fallo, copiar logs antes de volver a abrir la app: `retrou_scan.log` y `retrou_rpx.log` en `retrou/logs/<app>/` con sus rotaciones `.1` y `.2`. Para N64 añadir `retrou_n64.log` y `retrou64_gx2.log` de la misma carpeta. Incluir qué juego/driver y versión de romset se usaron. No hace falta compartir ROMs ni BIOS.

Formato de respuesta recomendado: `ID: OK / parcial / error; app; Aroma/Tiramisu; mando(s); juego/driver; pasos; observado`. Si se bloquea, anotar última pantalla y tiempo esperado. Una capacidad que no ofrece un juego no se marca OK sin probarla en otro compatible.

## Configuración por ROM — repetir en las seis apps

| ID | Pasos | Resultado esperado |
|---|---|---|
| CFG-ROM-1 | En generales cambiar mapa/imagen. En ROM A crear una excepción; abrir ROM B sin excepción, volver a A. Cambiar luego el ajuste general. | A conserva solo sus excepciones; B hereda el cambio. No quedan opciones de la ROM anterior. En N64 usar vibración/mapas; en MSX añadir preset. |
| CFG-ROM-2 | Seleccionar A, + → Este juego; salir, seleccionar B y repetir. Abrir desde las tres vistas. | Título/contexto correctos; los generales siguen accesibles desde biblioteca. La edición no ejecuta la ROM. |
| CFG-ROM-3 | En partida HOME → Ajustes → Controles; navegar, mapear y volver. Mantener A un instante al cerrar. | Juego pausado, ningún botón del menú llega al core; al soltar vuelve el control. Solo opciones de esa ROM, sin tema/biblioteca/frecuencia globales. |
| CFG-ROM-4 | Cambiar una opción de máquina/core durante partida; usar Reiniciar y aplicar. Repetir desde biblioteca antes de cargar. | Se indica necesidad de reinicio; el reinicio carga el mismo juego con la opción guardada. No se ejecutan dos motores. N64 reinicia su sesión completa. |
| CFG-ROM-5 | Guardar excepciones, cerrar app y volver. Restablecer ajustes del juego. Probar una ROM que ya tuviera rom-maps/ y un estado antiguo. | Persisten excepciones, «General» vuelve a heredar. Reset no borra SRAM/estados/favoritos/mapas históricos. Las acciones sin mapear siguen sin mapear. |

## MSX

| ID | Pasos | Resultado esperado |
|---|---|---|
| MSX-1 | Cartuchos MSX y MSX2 con Auto; probar juegos compatibles con presets MSX/MSX2/MSX2+/turboR. Probar sin carpeta Machines y después con una definición cuyo firmware falte. | Inicio con BIOS correctas; el preset se limita a esa ROM. El error vuelve a biblioteca sin bloqueo ni falso éxito; log identificable. Auto no promete detectar todos los dumps. |
| MSX-2 | DSK, CAS y M3U de dos discos en subcarpeta. Cambiar Disco desde Este juego, continuar. Probar CUE/M3U con una referencia faltante. | Una entrada por conjunto; orden de medios conservado; expulsión/cambio/inserción real. Mensaje claro si falta un archivo. Las cintas que requieran comandos usan teclado, sin scripts automáticos ocultos. |
| MSX-3 | Dos mandos en juego compatible. HOME → Ajustes → Abrir teclado virtual; escribir/Enter y cerrar con Select. Asignar X a Espacio y Y a F1 en una ROM; mantener/soltar. | OSK navegable con mando, un solo teclado visible, joystick y teclas funcionan, no quedan teclas sostenidas al pausar/salir. Otra ROM hereda sin esos atajos. |
| MSX-4 | En juego con SRAM guardar internamente; cerrar y reabrir. Guardar/cargar cuatro slots, revisar miniaturas; verificar progreso de disco cuando el motor lo soporte. | Datos/miniaturas recuperados y separados de otros juegos del mismo nombre en otra ruta. No anunciar escritura de medios si ese juego/core no la permite. |
| MSX-5 | Descargar portadas/fondos de cartucho MSX y MX2 con nombre del catálogo. Cancelar/salir y volver. | Assets de MSX/MSX2 correctos; fallo individual visible sin dañar archivos anteriores. |
| MSX-6 | Jugar 30 minutos; HOME varias veces; salir del juego, abrirlo de nuevo y luego otro. HOME en biblioteca/ajustes y Cerrar aplicación desde partida. | Audio continuo, sin basura visual, mandos activos, sin congelamiento y regreso correcto al sistema. |

## FBNeo: biblioteca y Neo Geo

| ID | Pasos | Resultado esperado |
|---|---|---|
| FB-NAV-1 | Instalar al menos un Neo Geo, Pocket y cada CPS. En Cards recorrer L/R y ZL/ZR; en Lista/Carrusel ZL/ZR y letras L/R. Entrar a barra con D-pad; probar touch, favoritos, búsqueda, cambio de vista, reinicio de app y categorías vacías. | Todos → Neo Geo → Pocket → CPS → Todos en ambos sentidos. Al cambiar sistema selección 0/letra All; vista conservada y categoría persistida. «Todos» mezcla las tres carpetas. Las etiquetas distinguen CPS-1/2/3 y Pocket/Color. Ningún cambio de categoría lanza una ROM. |
| NEO-1 | ZIP/7z AES/MVS correcto; cambiar la opción BIOS/modo que ofrezca el core y reiniciar. Probar un clon sin padre, BIOS ausente y un set incompleto. | Carga válida en modo previsto; errores sin bloqueo, detalle del core en log. No se renombra ZIP ni se confunde BIOS con juego. |
| NEO-2 | Neo Geo CD con CUE/BIN, CCD y CHD; CDZ con BIOS/modelo compatible. M3U multidisco cuando lo exponga el core. | Pistas no aparecen como juegos separados; audio CD y carga correctos. Si el core no expone cambio de disco, documentar la limitación, no simularlo. |
| NEO-3 | Pocket y Pocket Color con ZIP/7z reconocidos dentro de pocket/. Probar imagen NGP/NGC suelta y set sin firmware requerido. | Subsistema ngp, título/plataforma correctos y un puerto. Los formatos sueltos no se muestran como soportados. |
| NEO-4 | Neo Geo con dos jugadores y driver de 3/4 jugadores si se dispone; Pocket uno. Asignar orden, repetir A del mismo mando, desconectar y reconectar Pro/Classic. | Número de puertos correcto, sin robar asignaciones al repetir A; termina al asignar los mandos disponibles. A/B/C/D, Start y moneda funcionan según juego. |
| NEO-5 | Assets para Neo Geo, CD, Pocket y Color. Comparar título legible con ZIP intacto; volver a abrir favoritos. | Catálogo/títulos y recursos por plataforma; no se mezclan portadas homónimas. BIOS no se ofrece en biblioteca. |
| NEO-6 | SRAM/NVRAM cuando esté soportada, cuatro estados/miniaturas, 30 min de audio, HOME, salir/reabrir misma ROM y otra familia, Cerrar aplicación. | Persistencia disponible del core y separación entre juegos; sin bloqueo, input filtrado en menú y retorno al sistema. |

## CPS en RetroU FBNeo

| ID | Pasos | Resultado esperado |
|---|---|---|
| CPS-1 | Cargar un set conocido de CPS-1, CPS-2 y CPS-3 desde cps/. Repetir con clon/padre según el set. | Driver/placa reconocidos y ejecutados; una sola app/motor. Registrar rendimiento por placa y errores reales de romset. |
| CPS-2 | Juego de lucha de seis botones y juego de 3/4 jugadores compatible. Mapear desde partida y probar cada acción, Start/moneda y orden. | Las seis acciones son distintas, descripciones reales del core, puertos por driver hasta cuatro; HOME nunca se envía al juego. |
| CPS-3 | Portadas/fondos de cada placa; juego vertical si se dispone. Cambiar filtro/aspecto y reiniciar. | Recursos arcade y etiquetas CPS correctos; imagen vertical orientada y miniatura sin rotación incorrecta. |
| CPS-4 | Guardar/cargar cuatro slots y revisar miniaturas; cerrar/reabrir para probar NVRAM admitida. Abrir título homónimo de otra plataforma. | Estados de la ROM correcta, sin colisión de rutas ni datos de otra plataforma. |
| CPS-5 | Sesión de 30 min por placa, pausas HOME y tres ciclos de abrir/cerrar alternando Neo Geo/Pocket/CPS. | Audio estable, frames y controles correctos; sin fuga evidente ni bloqueo. Anotar bajadas de FPS especialmente CPS-3; no se declara rendimiento antes de medirlo. |

## N64, regresión y paquetes

| ID | Pasos | Resultado esperado |
|---|---|---|
| N64-15 | Juego con Rumble Pak; probar GamePad y Pro por puerto. General No/excepción Sí y viceversa; cambiar mando seleccionado. Activar vibración, abrir HOME, desconectar/reordenar, cerrar juego, reabrir y cargar un juego con Controller Pak. | Solo vibra el puerto permitido y seleccionado por el juego; se detiene al pausar/desconectar/salir. Preferencia persiste, herencia correcta y Mem Pak conservado. |
| REL-4 | En cada app, Aroma y Tiramisu: arranque en frío, ROM, mapa, estado+miniatura, HOME durante partida, salir del juego, HOME en biblioteca/Ajustes, segunda ROM, Cerrar aplicación. | Los doce ejecutables pertenecen al manifiesto y completan el ciclo sin bloqueo. Repetir tres aperturas N64 y GBA 30 minutos; revisar transiciones sin píxeles corruptos. |
| LIC-1 | Revisión documental del mantenedor, no prueba de juego. Revisar avisos/fuentes, ausencia del botón Sponsor en repo y resolver frase de apoyo antes de publicar. | Revisión documental: avisos/fuentes incluidos, sin Sponsor ni solicitud de apoyo al perfil en el proyecto; perfil personal intacto, sin invocar excepciones. |

En REL-4 repetir también regresiones ya resueltas: selección al cambiar letra (NAV-9), portada N64 horizontal (UI-13), touch selecciona antes de ejecutar y swipe no lanza (NAV-10), páginas de cinco en Lista (NAV-11), controles y salida TV/GamePad. Los OK históricos no deben borrarse ni duplicarse como incidencias nuevas sin evidencia.

## Verificación local realizada

- Compilación devkitPro/WUT de seis WUHB y seis RPX y staging en dist.
- Pruebas nativas de identidad, herencia, persistencia, recuperación, errores de escritura, opciones del core y liberación de teclas.
- Fixtures sin juegos: catálogo de placas CPS, Pocket de un puerto, exclusión de firmware, CUE/M3U, recursos y favoritos.
- Iconos MSX/FBNeo inspeccionados; ZIP y hashes verificados por herramienta de empaquetado.
- Estas comprobaciones **no sustituyen** ninguna fila de hardware. Logs locales: `native/build/final-build4.log`, `settings-test-build.log`, `library-test-build.log` y manifiesto del paquete.

---

# Historial de validaciones anteriores

# Validación en Wii U de la tanda GX2

Esta guía cubre las rondas del 12 y 13 de noviembre de 2026. Las tres
WUHB están en `dist/wiiu/apps/`; Cemu y la compilación no cuentan como prueba
en hardware. Antes de cada ronda, conserva una copia de
`sd:/retrou/logs/<app>/retrou_rpx.log` y sus versiones `.1` y `.2` si aparece un
fallo. El arranque rota esos archivos.

El usuario confirmó en Wii U la navegación, controles, guardados y Assets de
NES/SNES/GBA, y que RetroN64U funciona (N64-1). En la ronda del 2026-11-13
confirmó UI-2, CTRL-8 y AS-6. También confirmó que el Pro llega al core de
GBA aunque la ROM tenga mapa propio (CTRL-9). Reportó ruido en el audio de
GBA (AUD-1); la conversión de frecuencia requiere otra prueba. El usuario
confirmó UI-10, AUD-3 y APP-1 en Wii U física el 2026-11-13. N64-2 sigue
pendiente; los resultados N64 de esta ronda proceden de Cemu.

## Preparación

1. Copia `RetroNESU`, `RetroSNESU` y `RetroGBAU` de `dist/wiiu/apps/` a
   `sd:/wiiu/apps/`, conservando los nombres de carpeta y WUHB.
2. Conserva tus ROMs, saves y configuraciones actuales. Prueba primero con
   una ROM de cada consola que ya haya funcionado.
3. Anota la consola, ROM, pasos exactos y última línea del log si algo falla.

## Navegación y biblioteca

1. En cada app, abre Ajustes con Plus. Comprueba que las secciones ocupan
   la columna izquierda y las opciones la derecha. Entra en Personalizar, prueba touch en
   ambos paneles y vuelve con B paso a paso.
2. Cambia entre Cards, Lista y Carrusel. En Lista y Carrusel, mueve el filtro
   alfabético con L/R y abre el buscador con Minus. En Cards, Minus debe abrir
   el sidebar. El cambio de vista debe persistir tras reiniciar la app.
3. Prueba D-Pad y stick L, GamePad y Pro Controller. En el GamePad, toca una
   card, una fila, una letra y una opción de Ajustes. El toque debe producir
   la misma acción visible que A o las flechas.
4. En el buscador, escribe dos caracteres: B borra uno; con búsqueda vacía,
   B sale. X acepta y sale.
5. Activa y desactiva Fondo dinámico. Prueba sus esperas de 0, 1, 3, 5 y
   10 segundos dejando fija la selección; el fondo de la ROM debe aparecer
   aproximadamente tras el valor elegido. Comprueba también el Carrusel.
6. En NES, comprueba que las portadas del carrusel conservan su orientación
   vertical. En SNES, revisa que la portada central y las laterales muestran
   la imagen completa, incluidos los bordes de las cajas.
7. En Lista y Carrusel, marca una ROM con X: debe aparecer su estrella.
   Con L/R, recorre «All», la estrella de Favoritos, «#» y A–Z; la estrella
   también debe responder al touch. Comprueba que Favoritos muestra solo las
   ROMs marcadas y que «All» restaura la lista completa.
8. En GBA Cards, recorre hasta P y el juego 144; continúa más allá. Si se
   cierra, conserva `retrou_rpx.log` antes de volver a abrir la app. Compara
   `gba_cards_focus` (índice, memoria libre y título), `gba_cover_load`/
   `gba_cover_ready`, `gba_cards_rendered` y `main_exit_clean`.

## Controles

1. En Ajustes → Controles, pulsa A sobre cada puerto para conectarlo y prueba
   también «Cambiar orden de mandos». Pulsa A en el
   dispositivo elegido para Mando 1 y, en NES/SNES, para Mando 2. GBA debe
   pedir solo Mando 1. Comprueba el orden dentro del juego. El acceso directo
   por puerto está en el commit `f0e5c00`; build y staging:
   `native/build/logs/build-20261113-195251.log`.
2. En Mapear botones, cambia una acción y reinicia la app. Confirma que el
   cambio persiste. Comprueba un Pro/Classic si está disponible.
3. En el editor, pulsa Plus. Guarda un perfil con Y, cambia una asignación,
   carga el perfil con A y confirma que recupera el valor guardado. Repite
   para GamePad y Pro/Classic.
4. Entra a una ROM, abre el menú con Minus+Plus y elige Controles. Cambia una
   acción, cierra el juego y vuelve a entrar: el cambio debe persistir solo
   para esa ROM. Otra ROM debe conservar el mapa general.
5. Tras una partida, el log debe incluir `input summary` y los eventos
   `rom_controls_*`, `global_controls_*` o `control_profile_*` que correspondan.
6. En Ajustes → Controles cambia por separado las combinaciones «Menú GamePad»,
   «Menú Pro / Classic» y «Menú Wii Remote / Nunchuk». Reinicia otra app y
   confirma que el ajuste global persiste. Prueba cada combinación durante una
   partida; Minus+Plus debe seguir abriendo el menú desde el mismo mando.
   Pulsar Minus en un mando y Plus en otro no debe abrirlo. Comprueba en el log
   `menu_shortcut_saved` y `core_menu_shortcut_opened` con su origen.
7. Asigna Pro o Classic a Mando 1 (y Mando 2 en NES/SNES), desconéctalo durante
   la biblioteca y luego durante una partida, y reconéctalo. Comprueba que
   conserva puerto, mapa y navegación de la UI, incluso si cambia de canal.
   En el log busca `controller_disconnected`, `controller_rebound` y, si cambió
   de canal mientras aún figuraba el anterior, `controller_restored`.
8. En GBA, elige el Pro como Mando 1 y abre una ROM que ya tenga archivo en
   `rom-maps/`. Prueba D-Pad, A, B y Start con el Pro. El log debe mostrar
   `rom_controls_loaded`, luego `core_ports_global p1=...` con el índice del
   Pro y un `input summary` con `wpad=[<canal>,-1]`.

## Guardados y Assets

1. Durante una partida, guarda en los cuatro slots y comprueba la miniatura
   de cada uno; carga un slot anterior y confirma que restaura el juego.
2. En un juego que use SRAM, crea un guardado interno, sal del juego y de la
   app; vuelve a abrir y confirma que el guardado interno sigue presente.
   Comprueba `sd:/retrou/saves/<consola>/save/` y, si existe, el `.bak`.
3. Con auto-descarga apagada, reinicia y comprueba que la metadata disponible
   se actualiza. En Assets, descarga primero portadas y luego backdrops;
   verifica contador/barra y que no se mezclan los dos tipos.
4. Prueba «Solo faltantes» y «Descargar todo» con conexión. Comprueba en la SD
   `sd:/retrou/thumbnails/<consola>/` y
   `sd:/retrou/backdrops/<consola>/`. Si una descarga falla, localiza la línea
   `GX2 asset: fallo` en `retrou_rpx.log` para identificar el recurso y el
   error HTTP/red; `GX2 asset: indice` debe indicar entradas mayores que cero.
   Interrumpe una tanda y reanúdala: el nuevo total debe contar las imágenes
   que aún faltan, sin metadata ni archivos presentes. «Procesadas» incluye
   intentos fallidos; comprueba el contador «Fallos» y `pendientes=` en el log.
   Pulsa Descargar inmediatamente después de abrir la app: debe indicar
   «En cola» si sigue actualizando metadata y luego iniciar las imágenes.
5. Descarga portadas con la app abierta y vuelve a Cards, Lista y Carrusel sin
   reiniciarla. Cada vista debe mostrar las nuevas imágenes cuando termine el
   trabajo. Confirma `covers_refreshed` en `retrou_rpx.log`.
6. Inicia una descarga larga y sal hacia el menú de Wii U. Comprueba que la
   consola responde, que el log termina con `asset_shutdown_begin`,
   `asset_shutdown_complete` y `main_exit_clean` (si la transferencia ya
   había comenzado, también `GX2 asset: cancelado`), y que
   la siguiente apertura puede reanudar «Solo faltantes».

## Audio GBA

Abre en Wii U la misma ROM que producía ruido y escucha música y efectos al
menos durante un minuto. Cambia el volumen del core y reanuda tras abrir el
menú de partida. Confirma que el log muestra
`Audio reusing external device: 65536 Hz -> 32000 Hz` (o la frecuencia real
que SDL haya abierto) y que no hay ruido, aceleración ni cortes. Repite una
partida breve de NES o SNES para detectar una regresión en la ruta directa.

## N64: ronda del port RetroU (N64-2)

La WUHB base de r64 funcionó en Wii U (N64-1). La WUHB nueva del port
todavía **no** tiene una ronda completa de pruebas en hardware. Cemu confirmó
el arranque y las vistas de biblioteca con 82 ROMs; generó
`sd:/retrou/n64/retrou_n64.log` con líneas `GAME:` e `INPUT:`.
La apariencia de Ajustes difiere de NES/SNES/GBA y queda como pendiente
visual separado.

| Evidencia antes de sustituir la WUHB | Valor |
|---|---|
| r64, código de la compilación | `d3c56db` (buscador y trazas de Assets; el commit se creó después de compilar el mismo árbol) |
| SHA-256 de la WUHB nueva | `a9321c308f594a0f9e2f3762bdffd58f691fbbec8755a9978f4b691317536cea` |
| SHA-256 de la WUHB previa | `9d5a7dabeb0b079f3e14192bf84437cfef5450ca4889e37bba43c37ea9b3190b` |
| Build | `C:/proyectos/r64/player/build-release/logs/build-20261114-024624.log` |
| Staging nuevo / reversión | `dist/wiiu/apps/RetroN64U/RetroN64U.wuhb` / `RetroN64U.previous.wuhb` |
| Log en SD | `sd:/retrou/n64/retrou_n64.log` |

La nueva WUHB guarda hitos `ASSETS:` antes del escaneo, al crear el worker,
al iniciar la red y antes/después de cada juego. La reproducción del cierre
con esta WUHB sigue pendiente; la última traza permitirá localizar el fallo.

Conserva una copia de la WUHB previa y del log N64 antes de cada prueba.
Copia solo la nueva `RetroN64U.wuhb` a
`sd:/wiiu/apps/RetroN64U/RetroN64U.wuhb`. Registra modelo de mando,
formato y nombre de ROM, número de jugadores, resultado y última línea del
log en cada fallo. Estas casillas siguen abiertas hasta probarse en Wii U:

| Prueba en Wii U | Resultado esperado | Estado |
|---|---|---|
| HOME durante ROM y desde biblioteca/Ajustes | Durante ROM abre menú RetroU; fuera de ROM abre HOME de Wii U sin bloqueo | ⬜ NAV-8/N64-11 |
| Cargar una ROM `.z64`, otra `.n64` y otra `.v64` | Las tres arrancan; anotar título y rendimiento por separado | ⬜ |
| Recorrer Cards, Lista y Carrusel, incluidos los extremos del catálogo | Selección, desplazamiento, filtro A–Z y proporciones de portadas correctos | Cemu: «ok»; falta Wii U |
| Buscar, marcar favorito, filtrar por estrella y volver a All | El filtro y las estrellas reflejan el cambio sin reiniciar | Cemu: filtrado/favoritos «ok»; B/X del buscador fallan (N64-4); falta Wii U |
| Descargar portada y backdrop con la app abierta | Progreso y arte se actualizan sin reiniciar; el log registra `ASSETS:` | Cemu: la WUHB provisional de r64 se cierra. El log `sd:/retrou/n64/retrou_n64.log` llega a `ASSETS: existing network result=00d00000 connected=1` y no registra el siguiente hito. El usuario pidió sustituir por el descargador de RetroU y las URL de Libretro; N64-5 sigue abierto. |
| Navegar y jugar con GamePad, Wii U Pro, Classic, Wii Remote y Nunchuk | Cada mando disponible responde según su perfil y asignación; anotar los no disponibles | ⬜ |
| Asignar y jugar con 1, 2, 3 y 4 jugadores | Cada puerto recibe solo su mando y conserva su orden | ⬜ |
| Desconectar y reconectar Pro/Classic durante biblioteca y partida | El mando recupera su puerto y el juego responde; revisar `INPUT:` | ⬜ |
| Menú rápido con HOME en NES/SNES/GBA/N64 | Pausa el juego; «Salir del juego» vuelve a biblioteca y «Cerrar aplicación» vuelve al menú de Wii U | ⬜ NAV-8 |
| Crear y reabrir guardado SRAM del juego | Persiste tras salir y volver a entrar; queda bajo `sd:/retrou/n64/saves/` | ⬜ |
| Guardar/cargar tres slots manuales y probar la cuarta tarjeta Undo | Los tres slots y la reversión de carga, sobrescritura o reset funcionan | ⬜ |
| Escuchar música y efectos mediante AX, pausar y reanudar | Audio estable, sin ruido ni pérdida tras la pausa | ⬜ |
| Volver del juego a la biblioteca, cerrar al menú y usar HOME | No se bloquea ni pierde guardados; revisar `retrou_rpx.log` y `retrou_n64.log` | ⬜ N64-11 |
| N64: controles desde el arranque de la ROM | El juego recibe GamePad y mando externo antes y después del menú rápido; el log `N64 input` muestra raw y puerto no nulos al pulsar | ⬜ N64-13 |
| N64: Controles del menú rápido | Ver las 18 acciones y alternar entre cuatro mandos sin cerrar la ROM | ⬜ CTRL-11 |
| Entrar y salir de ROM en las cuatro apps | «Cargando juego» y «Volviendo a la biblioteca» cubren la transición, sin píxeles corruptos | ⬜ UI-12 |
| Salir mientras se descargan Assets | Termina o cancela el trabajador sin congelar la Wii U; revisar `ASSETS:` | ⬜ |
| Usar datos anteriores de r64 sin moverlos | Si `sd:/retrou/roms/n64` está vacía, detecta las ROMs antiguas de solo lectura; lee controles/guardados previos cuando faltan los nuevos | ⬜ |
| Revisar Ajustes frente a NES/SNES/GBA | Igualar secciones, contenido y flujo con RetroU, manteniendo la ejecución N64 de r64 | Cemu: discrepancias visuales y funcionales confirmadas (N64-3/N64-7) |

Los estados son **tres slots manuales más Undo**, no cuatro slots manuales.
Para revertir, cierra la app, restaura `RetroN64U.previous.wuhb` en
`dist/wiiu/apps/RetroN64U/`, verifica el SHA-256 previo de la tabla y
vuelve a copiarla a la SD. Conserva `sd:/retrou/n64/` y el log para
diagnosticar; no presentes una prueba en Cemu como verificación de Wii U.

## Trazabilidad y reversión

| Commit | Cambio | Log de compilación |
|---|---|---|
| `9d05cdf` | Mapeo, navegación, guardados, Assets y staging | `native/build/logs/build-20261112-005205.log` |
| `f1dfa27` | Vistas y Ajustes en dos paneles | `native/build/logs/build-20261112-075850.log` |
| `5ff602b` | Controles por ROM, perfiles y orden | `native/build/logs/build-20261112-081407.log` |
| `d2d3ad7` | Espera configurable del fondo | `native/build/logs/build-20261112-084054.log` |
| `6cd6789` | Creación de carpetas de configuración en SD limpia | `native/build/logs/build-20261112-084956.log` |
| `98c3d79` | Diagnóstico y reemplazo de descargas | `native/build/logs/build-20261112-085535.log` |
| `62317fc` | Lectura segura de máscaras de controles | `native/build/logs/build-20261112-090940.log` |
| `7fdf860` | Reinicio del temporizador al cambiar de ROM | `native/build/logs/build-20261112-091305.log` |
| `a2d87ae` | Carrusel NES/SNES, Favoritos en Lista/Carrusel, recarga de portadas y atajos del menú por mando | `native/build/logs/build-20261112-130827.log` |
| `9bfce0e` | Favoritos junto a All, progreso de imágenes pendientes y diagnóstico de cierre GBA | `native/build/logs/build-20261112-142320.log` |
| `2838306` | Recorte de títulos UTF-8 y traza del título enfocado en GBA P | `native/build/logs/build-20261112-143059.log` |
| `67f44e5` | Rutas seguras GBA, índice de assets y cola de descargas manuales | `native/build/logs/build-20261112-150558.log` |
| `a227b86` | Cancelación al salir, restauración de mandos y nueva distribución de Ajustes | `native/build/logs/build-20261112-234215.log` |
| `826b787` | GBA conserva Mando 1 global al abrir una ROM con mapa propio | `native/build/logs/build-20261113-002521.log` |
| `4d73820` | Conversión de audio del core GBA a la frecuencia de SDL | `native/build/logs/build-20261113-003709.log` |

Los logs y WUHB están ignorados por Git: conserva una copia antes de limpiar
`native/build/` o `dist/`. Para retirar un cambio, revierte su commit con Git,
recompila con `native/build-retrou-gx2.sh` y copia de nuevo la WUHB a la SD.
La reversión del código no borra configuraciones ni guardados de la SD.

Marca cada ID en `PENDIENTES.md` con ✅ y fecha solo después de confirmar su
resultado en una Wii U. Si falla, conserva el log y deja el ID en 🔧.

Ronda del 2026-11-22 (después de instalar las cuatro WUHB nuevas):

- N64-11/NAV-8: iniciar ROM, HOME, continuar, salir del juego; HOME en biblioteca
  y ajustes debe abrir el menú Wii U y permitir regresar. Repetir con una segunda
  ROM y probar Cerrar aplicación desde el menú rápido.
- UI-12: arranque N64 sin basura visual en TV/GamePad, también en la segunda ROM.
- CTRL-11: mapa N64 en Controles del menú rápido (aún sin probar).
- CTRL-12: orden y navegación NES/SNES (dos puertos), GBA (uno). Un mando unido
  no debe reasignarse durante el orden. Terminar al asignar todos los conectados,
  limitado a los puertos del core; confirmar después de reiniciar.
- CTRL-13: recapturar las ocho direcciones L/R en GamePad y Pro/Classic; comprobar
  la etiqueta y la respuesta dentro de una ROM. Los mapas anteriores se conservan.
- AUD-4: partida GBA prolongada, abrir/cerrar menú y cambiar de ROM; sin ruido.
- DOC-2/N64-2/7: validación final cuando las anteriores estén confirmadas.

Pendientes tras la ronda del 2026-11-23:

- N64-14: abrir/cerrar la misma ROM tres veces y después otra distinta, con audio
  e input; comprobar que HOME sigue funcionando al terminar.
- UI-12: comprobar la salida de N64 hacia biblioteca en TV y GamePad, sin basura.
- AUD-4: permanecer en biblioteca/editor GBA sin abrir ROM y después jugar durante
  el tiempo en que antes aparecía el ruido. Revisar también los efectos de navegación.
- APP-2: repetir cierre de GBA al menú Wii U desde biblioteca y desde partida;
  registrar si vuelve a ocurrir el bloqueo aislado.
- DOC-2: ronda final del conjunto cuando lo anterior quede confirmado.

Siguiente prueba: solo N64-14 con la WUHB diagnóstica actual. Abrir una ROM,
salir del juego y volver a abrirla; conservar `retrou_rpx.log` inmediatamente
tras el fallo. El último `n64_startup stage=...` indica si se alcanzó el hilo,
la validación del archivo o la apertura de `retrou_n64.log`. UI-12, AUD-4 y
APP-2 ya están confirmados y no requieren repetir esta ronda.

Nueva ronda N64-14: la compilación corrige los IDs de tareas compartidos entre
RSP y vídeo, con drenaje al cerrar. Abrir una ROM, salir y abrirla de nuevo;
repetir con otra ROM. Comprobar imagen, audio, controles y HOME. El log N64
incluye `tareas graficas puente=... video=...` al arrancar y `tareas drenadas`
al cerrar. Los valores de ambos lados deben coincidir, incluso al reabrir.
APP-3: comprobar también si el arranque anterior al splash vuelve a fallar;
no atribuirlo al motor sin nueva evidencia de ejecución de la aplicación.

El usuario confirmó NAV-9, UI-13, NAV-10 y NAV-11 el 2026-11-23.

Ronda de cierre confirmada por el usuario el 2026-11-23:

- REL-2: los cuatro RPX en Tiramisu/Homebrew Launcher, incluyendo arranque,
  ROM, controles, audio, guardados, HOME y cierre, correctos en Wii U.
- DOC-2: validación final del conjunto de las cuatro WUHB, correcta en Wii U.

No quedan pruebas pendientes para esta versión.


## FB-CAT-1: raíces de FBNeo — 2026-12-02

Corrección autorizada y preparada para prueba, no confirmada en hardware. No obliga a crear subcarpetas ni renombrar romsets. ZIP/7z: driver exacto del catálogo y familia acorde a la raíz; alias `ngp_` solo en Pocket. CD solo en Neo Geo. No valida el contenido de un ZIP ni identifica sectores CD de otras consolas durante escaneo. El error por BIOS/romset Pocket faltante sigue siendo NEO-3, independiente.

| ID | Pasos | Resultado esperado |
|---|---|---|
| FB-CAT-1 | Dejar únicamente romsets Neo Geo compatibles directamente en `retrou/roms/neogeo/`, sin subcarpetas; arrancar y recorrer Todos/Neo Geo/Pocket/CPS. | Los juegos aparecen en Neo Geo; Pocket/CPS no reciben copias ni aliases de ellos. Contador correcto. |
| FB-CAT-1 | Si ya se dispone de dumps propios, colocar temporalmente copias de un Pocket y un CPS conocidos en neogeo/, conservando sus nombres. | Se omiten de todas las categorías; log `wrong_family` o `unknown_driver`. Archivos intactos. |
| FB-CAT-1 / NEO-3 | Colocar esos archivos en pocket/ y cps/, reiniciar la app; probar un Pocket con prefijo ngp_ y un nombre abreviado válido, sin duplicar el mismo juego. | Aparecen solo en su familia y con título/puertos correctos; Pocket carga si su romset y ngp.zip propios son compatibles. |
| FB-CAT-1 | Revisar un archivo no conocido y, si existe, un descriptor CD en pocket/cps. | Omitidos con motivo en `retrou/logs/fbneo/retrou_scan.log`, sin archivos movidos o renombrados. |
| FB-CAT-1 / NEO-1 / CPS-1 | Abrir un Neo Geo y un CPS válidos; cerrar y reabrir; probar un CD propio si está disponible. | Clasificación correcta y carga como antes; pistas/BIOS no se listan como juegos. |

Registrar por separado Wii U/Aroma/WUHB y Wii U/Tiramisu/RPX, juego/build/resultado. No exigir repetir las demás pruebas ya aprobadas, ni declarar NEO-3 resuelto si faltan BIOS o contenido. Si un romset válido desaparece, compartir su nombre/ruta y líneas `rom_scan skipped`; no cambiar su extensión para forzar detección.

## Ronda FBNeo 2026-12-02 — v0.2.1-fbneo.1

Solo compilación y pruebas host; no hay OK nuevo de Wii U. Consultar [ROMsets y BIOS](fbneo-romsets.md) antes de probar.

| ID | Procedimiento | Resultado esperado |
|---|---|---|
| FB-ZIP-1 / FB-CAT-1 | Reiniciar con la colección organizada, sin descarga de metadata; revisar categorías y cartuchos Pocket de nombre largo. | 120 entradas actuales: 63 Neo Geo, 10 Pocket, 47 CPS. Tennis incompatible omitido; BIOS fuera de lista. Nombres físicos, favoritos y opciones intactos. |
| FB-LOAD-1 / NEO-3 | Intentar Pocket sin ngp.zip; instalar después las BIOS propias con CRC indicados y abrir Mazy y otro cartucho. Probar cierre/reapertura. | Sin BIOS: diagnóstico en biblioteca y lista completa en log, sin guardar estado erróneo. Con BIOS/romset compatibles: juego, controles y HOME; alias temporal limpiado. |
| FB-LOAD-1 / CPS-1 | Abrir avsp europeo reparado y un CPS-1; intentar avspu/megaman2 todavía sin clave. | Juegos completos cargan; faltantes retornan a biblioteca, sin pantalla blanca permanente ni desactivar CRC. Probar de nuevo tras instalar romsets propios compatibles. |
| FB-AUD-1 / CPS-5 | Reiniciar FBNeo en frecuencia Automática; jugar CPS-3 30 min y alternar HOME/cierre/segunda ROM. | Audio estable; comparar FPS y guardar logs FBNeo timing. No declarar velocidad completa sin medida Wii U. Repetir si se elige frecuencia manual. |
| ROM-3 | Revisar arcade-systems.csv y respaldos de la auditoría local; abrir SFA2 europeo y Puzzle Bobble. | Ningún original perdido; 45 arcade ajenos conservados, fuera del registro reducido. Variante SFA2 antigua fuera de biblioteca. |
| REG-FB-1 | Abrir MSX con C-BIOS, NES, SNES, GBA y N64; revisar audio/HOME, carga y ajustes por ROM. | Sin regresión; N64-15, AS-10, NEO-2/4/5/6, CPS-2/3/4 y REL-4 conservan sus verificaciones pendientes. |

## Suite actual consolidada — v0.2.1-bios.1

La lista completa vigente para las seis apps es [hardware-suite-v0.2.1.md](hardware-suite-v0.2.1.md): 45 pruebas de Wii U, incluyendo BIOS-1/2/3, más LIC-1 documental. Conserva todos los pendientes MSX/FBNeo, ajustes por ROM, rumble N64, descargas y formatos WUHB/RPX. No marca OK físicos a partir de Cemu o pruebas host.

### Resultado Wii U y nueva ronda — 2026-12-02

El usuario aclaró que los resultados de v0.2.1-bios.1 fueron WUHB/Aroma en Wii U física; aprobó las pruebas salvo MSX-1..8 y la vibración de Resident Evil 2. Los fallos nuevos de textura FBNeo entre sistemas, textos Assets, etiqueta Ajustes y controles rápidos se registran por separado en PENDIENTES. No extender ese OK al nuevo código ni a RPX. Suite acotada de repetición: [v0.2.2-fixes.1](hardware-suite-v0.2.2.md).
