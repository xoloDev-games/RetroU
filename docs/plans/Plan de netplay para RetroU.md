# Plan de netplay para RetroU

Versión 1 · 19 de diciembre de 2026 · Alcance inicial: NES y SNES, ampliable a Atari, MSX, FBNeo y GBA

## 1. Qué se construye y por qué así

RetroU es un frontend de Wii U donde cada consola es una app independiente con su core Libretro enlazado de forma estática. El objetivo es que dos o más consolas Wii U jueguen la misma partida por Internet o LAN, sin servidor propio.

El método que se usa se llama **rollback con host autoritativo**. Todas las consolas ejecutan el mismo juego a la vez. Por la red solo viajan las entradas de los mandos, que son pocos bytes por frame. Cuando llega una entrada remota que no coincide con lo que se predijo, la consola vuelve a un estado guardado y resimula los frames con la entrada correcta. Para que esto funcione hacen falta tres cosas: que el core sea **determinista** (misma entrada produce el mismo resultado), que pueda **guardar y restaurar su estado completo** (`retro_serialize` y `retro_unserialize`) y que el estado inicial sea idéntico en todos los participantes.

Por eso este plan empieza por comprobar el determinismo y no por escribir código de red. Si un core no cumple, ninguna red lo arregla.

Nota de alcance: este plan se basa en el README del repositorio y en su documento `netplay-kaillera-review.md`. No se ha leído el código fuente. El paso 0.0 existe para confirmar las suposiciones sobre la estructura del código.

## 2. Decisiones ya tomadas

- Conexión por **IP directa** del anfitrión, con apertura automática de puertos (UPnP y NAT-PMP). No hay servidor propio, ni relay, ni lista pública de salas.
- Se copia **el modelo** de netplay de RetroArch (host autoritativo, rollback), **no su protocolo**. RetroU solo se conecta con RetroU, con la misma versión exacta.
- Las ROMs **no se transfieren**. Se verifican por hash antes de conectar.
- Solo el host guarda y carga savestates. Cualquiera puede pausar y la pausa afecta a todos. Si el host abre el menú rápido, el juego se pausa para todos.
- Durante una partida online no se permite cambiar audio, vídeo, filtros, CRT ni opciones del core o la ROM, ni en host ni en cliente.
- El host emite su configuración de core y trucos; los clientes la guardan en un directorio aparte para online.
- SRAM: al conectarse, el cliente elige entre compartir el progreso del host (con respaldo de la suya) o guardarlo aparte.
- Mandos: el mapeo de botones es local; los slots los asigna el host por orden de llegada (el suyo primero) y puede reordenarlos. Una consola puede aportar varios mandos.
- Retardo de entrada automático según el ping (mínimo 2 frames, el host puede forzarlo). El máximo de jugadores lo fija cada core. Expulsar solo dura la sesión.
- Transporte TCP con `TCP_NODELAY` en la primera versión. Se pasa a UDP solo si el jitter lo exige.

## 3. Reglas de avance (válidas en todas las fases)

1. **Cada fase tiene una salida medible.** No se empieza la siguiente fase hasta cumplir todos los puntos de su salida. Una salida a medias no cuenta.
2. **Compilar no es funcionar.** Toda salida que mencione hardware se confirma en una Wii U real. Cemu sirve para iterar rápido, no para cerrar una fase.
3. **Si una salida falla, se vuelve atrás.** Se corrige en la fase actual o se reabre la anterior. No se tapa con parches en la fase siguiente.
4. **Todo lo que llega por red es hostil.** Cada longitud se valida antes de reservar memoria o copiar. Ningún tamaño declarado por el otro lado se usa sin comprobarlo.
5. **Todo cambio de formato de mensaje sube la versión del protocolo.** La versión del protocolo forma parte de la huella de conexión.
6. **Se registra cada prueba.** Cada prueba lleva un identificador (por ejemplo NET-0.5), fecha, consola, ROM, resultado y notas. El formato está en la sección 11. Este registro cumple el mismo papel que `PENDIENTES.md` en el repositorio.
7. **El alcance se congela por fase.** Las ideas nuevas se anotan en la sección de pendientes, no se mezclan.
8. **Un core entra a la lista blanca solo después de pasar la Fase 0.** Los demás se marcan como bloqueados o con retardo fijo.
9. **No hay estimaciones de tiempo en este plan.** El avance se mide por salidas, no por fechas.

## 4. Glosario mínimo

- **Frame confirmado:** frame cuyas entradas de todos los jugadores ya se conocen con certeza.
- **Frame especulativo:** frame ejecutado con entradas predichas que aún pueden corregirse.
- **Rollback:** restaurar el estado guardado de un frame anterior y resimular hasta el presente con las entradas correctas.
- **Desync:** las consolas divergen. Cada una cree estar en un estado distinto.
- **Retardo de entrada:** frames que se espera antes de aplicar la entrada local, para dar tiempo a que llegue la remota y reducir rollbacks.
- **Savestate:** estado completo del core serializado. Incluye la SRAM, pero puede no incluir configuraciones externas como los trucos (se comprueba en el paso 0.9).

## 5. Fase 0: Validación

### Para qué sirve

La Fase 0 responde tres preguntas antes de invertir en red: ¿qué cores son reproducibles?, ¿cuánto cuesta en la Wii U guardar y restaurar estados? y ¿funcionan los sockets y UPnP en la consola? La respuesta decide qué cores entran, cuántos frames de rollback caben y qué sistemas se quedan con retardo fijo.

### Método

La idea es una prueba de repetibilidad. Se ejecuta el core dos veces con la misma ROM y la misma secuencia de entradas, y en cada frame se calcula un hash de su memoria. Si los hashes coinciden en todos los frames, el core es determinista. Después se añaden las operaciones que usa el rollback (guardar, restaurar, resimular) y se repite la comparación. Si la ejecución con rollback coincide frame a frame con la ejecución lineal, el core sirve para netplay.

### Pasos atómicos

**0.0 Reconocer el código.** Localizar en el repositorio: dónde se llama a `retro_run`, dónde se alimenta `retro_set_input_state`, dónde están el guardado y la carga de savestates y la SRAM, y si existe una suite de pruebas en host (el README menciona una). Salida: una nota con rutas de archivo y nombres de función.

**0.1 Preparar el harness en PC.** Programa de línea de comandos que carga un core estático y una ROM, y avanza frames sin interfaz. Reutilizar la suite en host si existe. Salida: ejecuta 1000 frames de NES sin errores.

**0.2 Generador de entradas.** Función que produce, a partir de una semilla, la entrada de cada frame. Debe tener cuatro patrones: sin entradas, aleatoria, ráfagas de botones y pulsaciones de Start y Select. La misma semilla debe producir siempre la misma secuencia. Salida: dos ejecuciones con la misma semilla dan secuencias idénticas.

**0.3 Hash de estado.** Función que calcula un hash (por ejemplo, FNV-1a de 64 bits) sobre regiones de memoria del core obtenidas con `retro_get_memory_data` y `retro_get_memory_size`: RAM del sistema, VRAM y SRAM. Se registra también, por separado, el hash del buffer serializado. Se hace por separado porque el estado serializado puede contener relleno sin inicializar y dar falsos positivos. Salida: ambos hashes disponibles por frame.

**0.4 Prueba A, repetibilidad desde el reinicio.** Dos ejecuciones desde cero con la misma ROM y entrada. Comparar los hashes frame a frame durante al menos 100 000 frames. Si falla, el core no es determinista por sí mismo y queda bloqueado, salvo que se encuentre la causa (reloj en tiempo real, memoria sin inicializar, uso de hilos). Se anota el primer frame que diverge.

**0.5 Prueba B, ida y vuelta de savestate.** Ejecutar K frames y guardar el estado. Seguir N frames y registrar los hashes. Restaurar el estado y ejecutar otros N frames. Los hashes deben coincidir con los de la primera pasada. Es la condición central del rollback. Valores sugeridos: K entre 300 y 5000 y N = 600.

**0.6 Prueba C, rollback simulado.** En cada frame, guardar el estado en un búfer circular. Cada M frames (aleatorio entre 5 y 30), volver R frames atrás (R entre 1 y 8) y resimular con las mismas entradas. La ejecución final debe coincidir con la lineal de la prueba A.

**0.7 Prueba D, corrección de predicción.** Igual que la C, pero la resimulación usa una entrada distinta en el frame corregido, como ocurre cuando una predicción falla. El resultado debe coincidir con una ejecución lineal que usó esa entrada desde el principio.

**0.8 Variar las condiciones.** Repetir A a D con al menos tres ROMs distintas por core, elegidas con hardware distinto (por ejemplo, diferentes mappers en NES y chips de cartucho en SNES). Repetir con SRAM vacía y con SRAM con datos, y con las opciones del core por defecto y alteradas. Salida: tabla core × ROM × prueba con resultado.

**0.9 Medir el tamaño y el contenido del estado.** Registrar `retro_serialize_size()` por core y ROM. Comprobar si es constante entre frames (algunos cores lo cambian). Comprobar también si el savestate incluye los trucos y la SRAM. Salida: tabla de tamaños y nota sobre qué incluye cada estado.

**0.10 Medir costos en la Wii U.** Crear una build de diagnóstico que ejecute una ROM con el core real y registre, durante 5 minutos, los tiempos de `retro_run`, `retro_serialize` y `retro_unserialize`. Reportar mediana, p95 y p99 en milisegundos. No asumir que el PC predice la consola. Salida: tabla por core y ROM.

**0.11 Calcular el presupuesto de rollback.** El frame dura unos 16,6 ms. Un frame con rollback de R frames cuesta aproximadamente `(1 + R) × t_run + t_serialize + t_unserialize`. La ventana máxima segura R\_max es el mayor R que cabe con margen en el p95. Salida: R\_max por core. Si R\_max es menor que 2, el core usa retardo fijo.

**0.12 Prueba de sockets.** Programa mínimo TCP entre la Wii U y un PC: eco, medición de latencia y jitter, con `TCP_NODELAY`. Repetirlo con WiFi y, si es posible, con cable. Comprobar que cerrar los sockets al salir no deja colgado el Menú Wii U. Salida: RTT y jitter medidos, y salida limpia confirmada.

**0.13 Prueba de UPnP y NAT-PMP.** Desde la Wii U, descubrir el router (SSDP), pedir un mapeo de puerto, comprobar que es accesible desde fuera y eliminarlo. Anotar qué router y qué proveedor se probaron. Si no hay biblioteca disponible en la cadena de herramientas, valorar la implementación mínima del cliente IGD. Salida: veredicto por router, con la causa si falla.

**0.14 Comparación opcional con Cemu.** Ejecutar la misma secuencia en Cemu y comparar hashes con los de la consola real. No es requisito, pero es una buena red de seguridad para las pruebas futuras.

**0.15 Informe de la fase.** Documento con la lista blanca de cores, el R\_max de cada uno, el tamaño de estado, los veredictos de red y UPnP, y las decisiones que se derivan.

### Clasificación de cores al final de la Fase 0

| Resultado | Clasificación | Qué significa |
| --- | --- | --- |
| A, B, C y D pasan | Lista blanca con rollback | Entra a las fases siguientes |
| A pasa pero B falla | Solo retardo fijo, desde el reinicio | No se puede restaurar estados, así que no hay rollback ni unión a mitad de partida |
| A falla | Bloqueado | No es reproducible |
| R\_max menor que 2 | Retardo fijo | La CPU no alcanza para resimular |

### Salida de la Fase 0

- Pruebas A a D pasan al 100% en NES y SNES con al menos 3 ROMs por core y 100 000 frames cada una.
- Costos medidos en Wii U y R\_max calculado para cada core.
- Veredicto documentado de sockets y de UPnP o NAT-PMP.
- Informe de la fase completo y registrado.

Si NES o SNES no pasan, se detiene el plan y se investiga la causa antes de continuar.

## 6. Fase 1: Núcleo de rollback, sin interfaz

Objetivo: una sesión de dos jugadores en NES, conectada a mano por IP, sin desync.

**1.1 Módulo aislado.** Crear un módulo de netplay independiente de la interfaz, con una interfaz de transporte mínima (`send`, `recv`, `peer`). El netcode no sabe si hay TCP o UDP debajo.

**1.2 Formato de mensajes.** Encabezado con identificador fijo, versión de protocolo, tipo y longitud. Todos los enteros en little-endian, escritos y leídos byte a byte. Nunca volcar estructuras en memoria, porque la Wii U es big-endian y el PC no. Lectores con comprobación de límites.

**1.3 Pruebas unitarias del formato.** En PC, con casos válidos, truncados, con longitudes absurdas y con tipos desconocidos. Salida: el parser rechaza todo lo inválido sin fallar.

**1.4 Búfer circular.** Estados guardados y entradas por frame, con marca de confirmado o especulativo. Tamaño según R\_max.

**1.5 Bucle de sesión.** En cada frame: leer entrada local, enviarla, tomar la entrada remota (o predecir repitiendo la última), avanzar el core y guardar el estado. Al llegar entrada real, compararla con la predicha y hacer rollback si difiere.

**1.6 Supresión de audio y vídeo en resimulación.** Marca de “repitiendo” que descarta el audio, el vídeo y la vibración de los frames que se rehacen. Solo el frame presente se muestra.

**1.7 Retardo de entrada configurable.** Valor fijo por ahora, de 0 a un máximo.

**1.8 Detección de desync.** Cada unos 60 frames, intercambio de hashes de regiones de memoria (no del estado serializado completo). Al detectar divergencia, la sesión lo registra con el frame exacto.

**1.9 Simulador de red.** Capa de pruebas que añade latencia, jitter y pérdida entre dos instancias en PC. Salida: pruebas repetibles sin depender de la red real.

**1.10 Integración en la app NES.** Conexión por IP y puerto escritos a mano, mediante una opción de depuración. Sin interfaz final.

**1.11 Prueba en hardware.** Wii U contra Cemu en la misma LAN, y después dos Wii U si es posible.

### Salida de la Fase 1

- 30 minutos continuos sin desync en tres ROMs, con latencias simuladas de 0, 50, 100 y 150 ms.
- Lo mismo confirmado en hardware real.
- La sesión mantiene 60 fps. Si baja, se ajusta el retardo antes de seguir.
- Sin fugas de memoria observables tras 30 minutos.

## 7. Fase 2: Sala y handshake

Objetivo: crear una sala, unirse y jugar con verificación completa, pausa coordinada y desconexiones controladas.

**2.1 Estados de la sala.** Definir y documentar el diagrama: creando, esperando, sincronizando, jugando, pausada, cerrando.

**2.2 Mensajes.** Saludo y respuesta (con motivo de rechazo), unirse, perfil, estado en trozos (inicio, trozo, fin), listo, comienzo, entrada, hash de control, pausa, reanudar, expulsar, sala cerrada, ping y pong.

**2.3 Huella de conexión.** Se compara antes de aceptar: versión de la app, versión del protocolo, hash de la compilación del core, hash del contenido tal como el core lo ve (con parches IPS y RomData aplicados; en FBNeo, el romset y el driver, no el ZIP), BIOS en uso y hash del perfil. Cualquier diferencia produce un rechazo con motivo claro.

**2.4 Caché de hashes por ROM.** Guardar el hash junto con tamaño y fecha de la ROM para no recalcular desde la SD en cada conexión.

**2.5 Perfil de configuración.** El host envía sus opciones de core y trucos por juego. El cliente los guarda en el directorio online (Fase 3) y los aplica como capa sobre su configuración local.

**2.6 Estado inicial.** El host envía su savestate en trozos. El cliente exige que el tamaño sea exactamente `retro_serialize_size()` del core y rechaza cualquier otra cosa. Se ponen límites al número y tamaño de trozos.

**2.7 Barrera de listos.** Nadie arranca hasta que todos confirman. Después, cuenta atrás corta.

**2.8 Retardo automático.** Medir el RTT con ping y pong al unirse y fijar el retardo (mínimo 2 frames). El host puede forzarlo.

**2.9 Slots y mandos.** Cada consola anuncia cuántos mandos aporta. El host asigna slots contiguos por orden de llegada y puede reordenarlos. Cada paquete de entrada lleva un vector con una entrada por mando local. Se respeta el máximo de jugadores del core.

**2.10 Pausa coordinada.** Pausar detiene el avance de todos, pero la red sigue enviando mensajes de vida. Mensaje visible “Juego en pausa”. Al reanudar, cuenta atrás corta. Se distingue la pausa del juego (que es solo una entrada más) de la pausa del emulador.

**2.11 Desconexiones.** Tiempo límite de unos segundos (RetroArch usa 5). Un cliente que cae libera su slot y se sustituye por entrada neutra. Si cae el host, la sala se cierra. Los sockets se cierran siempre de forma ordenada al salir.

**2.12 Expulsar y cerrar.** El host expulsa a un jugador durante la sesión y cierra la sala con aviso.

**2.13 Recuperación de desync.** Ante una divergencia, el host reenvía el estado una vez. Si se repite, la sala se cierra con un mensaje claro.

**2.14 Unirse a mitad de partida.** Reutiliza el camino del savestate, con una pausa breve para todos mientras se transmite.

### Salida de la Fase 2

- Sala de dos jugadores en LAN con pausa, expulsión, cierre y unión a mitad de partida, confirmada en hardware.
- Cada motivo de rechazo de la huella probado con un caso real (versión distinta, ROM distinta, perfil distinto).
- Una desconexión abrupta (apagar la red de un jugador) deja a los demás en un estado limpio.
- Un paquete corrupto o truncado enviado a mano no cuelga ni bloquea la app.

## 8. Fase 3: Persistencia online

Objetivo: ningún corte de red puede dañar partidas ni configuraciones locales.

**3.1 Directorios.** `sd:/retrou/saves/<consola>/online/<juego>/` para la SRAM online y un directorio equivalente para la configuración online, separados de los datos locales.

**3.2 Diálogo de SRAM al conectar.** El cliente elige entre compartir el progreso del host o guardarlo aparte. Si su SRAM local tiene datos, el texto lo dice claramente. El host tiene la misma opción para jugar la sala con una partida aparte.

**3.3 Respaldo con rotación.** Antes de reemplazar una SRAM local se guarda una copia. Se conservan las últimas 3.

**3.4 Escritura atómica.** Archivo temporal, flush, cierre y renombrado. Reutilizar el mismo camino que ya verifica escritura, flush y cierre en los savestates.

**3.5 Checkpoints.** Cada unos 30 segundos, y solo si el hash de la SRAM cambió. Se escribe únicamente desde frames confirmados, nunca desde una resimulación.

**3.6 Hilo de escritura.** Copiar el búfer y escribir desde otro hilo, que no sea el núcleo 0, para no congelar el juego durante la escritura.

**3.7 Volcado al cerrar.** Al recibir sala cerrada o al detectar un timeout, volcar la SRAM antes de volver a la biblioteca.

**3.8 Trucos fijos por sala.** Quedan establecidos al crear la sala. Si el host cambia uno, pausa, aplica el cambio, reenvía perfil y estado y todos reanudan.

### Salida de la Fase 3

- 20 cortes forzados (cable desconectado, apagado, cierre de la app) en distintos momentos, sin ningún archivo corrupto.
- El hash de la SRAM recuperada coincide con el último checkpoint.
- La partida local de un cliente que eligió “guardar aparte” queda intacta, comprobado por hash.
- La restauración desde el respaldo funciona.

## 9. Fase 4: Interfaz

Objetivo: todo lo anterior accesible desde la interfaz con las restricciones elegidas.

**4.1 Entrada de menú.** “Partida online” con “Crear sala” y “Unirse a sala”.

**4.2 Pantalla de crear sala.** Puerto, número de jugadores (limitado por el core), contraseña opcional, estado de UPnP y aviso de privacidad (compartir la IP expone la conexión).

**4.3 Pantalla de unirse.** IP, puerto y contraseña, con teclado en pantalla. Recordar las últimas salas.

**4.4 Lista blanca de opciones.** Durante una sala, audio, vídeo, filtros, CRT y opciones del core o la ROM aparecen deshabilitados. Se implementa por opción para poder liberar alguna después.

**4.5 Menú del cliente.** Sin pausar el juego: mapeo de controles, abandonar sala y cerrar menú. Mientras el menú está abierto, el cliente envía entrada neutra y el editor de mapeo no filtra pulsaciones al juego.

**4.6 Menú rápido del host.** Pausa a todos con aviso. Incluye guardar y cargar, trucos, mapeo y asignación de slots, expulsar y cerrar sala.

**4.7 Indicadores.** Ping, retardo actual, estado de pausa y jugadores conectados.

**4.8 Mensajes de error.** Textos claros para cada rechazo y fallo, por ejemplo “te falta la ROM X, hash Y”, “versión distinta” o “el router no permite abrir puertos”.

### Salida de la Fase 4

- Una sesión completa se maneja solo con interfaz, sin depuración manual.
- Cada opción bloqueada se comprueba una por una.
- Cada mensaje de error se provoca y se lee en pantalla.

## 10. Fases 5 a 7

### Fase 5: Internet

**5.1** Apertura de puerto con UPnP y NAT-PMP al crear la sala, con vigencia corta y eliminación del mapeo al cerrarla.

**5.2** Detectar la IP externa y avisar si es CGNAT (rango 100.64.0.0/10) o privada, porque la conexión directa no funcionará.

**5.3** Diagnóstico visible: qué falló y qué puede hacer el usuario (abrir el puerto a mano, probar con cable, usar otra red).

**5.4** Contraseña obligatoria o recomendada cuando la sala es pública.

**5.5** Pruebas entre dos redes distintas, con al menos dos proveedores si es posible.

**Salida:** 30 minutos de sesión estable entre dos redes diferentes; mapeos eliminados al cerrar (se comprueba en el router); el diagnóstico acierta en un caso de CGNAT real o simulado.

### Fase 6: Más sistemas

Cada core repite un ciclo corto: Fase 0 para ese core, alta en la lista blanca, prueba de sala completa y registro. Orden sugerido: SNES, Atari 2600/5200/7800, MSX, FBNeo y GBA (solo en modo “mismo juego”, sin cable link).

Consideraciones: en Atari el core lo define el sistema de la sala. En MSX los juegos multidisco y las BIOS necesitan huella propia y se dejan fuera de la primera versión. En FBNeo el hash es del romset y el driver, y CPS-3 puede quedar con retardo fijo por costo de CPU. Neo Geo CD queda fuera por tamaño. N64 es un proyecto aparte con su propia investigación, porque su motor no es Libretro y no se sabe si es lo bastante determinista.

**Salida por core:** pasa la Fase 0 y la Fase 2 de ese sistema, y queda registrado.

### Fase 7: Endurecimiento

**7.1** Fuzzing del parser y del handshake en PC, con el módulo aislado como objetivo.

**7.2** Revisión de límites: tamaños, número de trozos, tiempos de espera y reservas de memoria.

**7.3** Pruebas de larga duración (2 horas) y de pérdida de paquetes y latencia con el simulador.

**7.4** Aviso al usuario de que solo debe unirse a salas de gente de confianza, porque carga un estado enviado por el host.

**7.5** Documentación de usuario (`docs/netplay.md`) con límites y requisitos, notas de versión y revisión de licencias, incluidas las restricciones no comerciales de Snes9x y FBNeo.

**Salida:** fuzzing sin fallos durante el tiempo acordado, sesión de 2 horas sin desync y documentación publicada.

## 11. Registro de validación

Cada prueba se anota con este formato, por ejemplo en `docs/netplay-validation.md`:

| Campo | Contenido |
| --- | --- |
| ID | NET-\<fase>.\<paso>, por ejemplo NET-0.5 |
| Fecha | Día de la prueba |
| Plataforma | PC, Cemu o Wii U (WUHB/Aroma) |
| Core y ROM | Core, revisión y nombre de la ROM |
| Resultado | OK, falla o parcial |
| Notas | Primer frame que diverge, ms medidos, causa probable |

Una prueba que falla se mantiene en el registro y se marca como resuelta cuando se repite con éxito.

## 12. Riesgos principales

| Riesgo | Efecto | Qué lo mitiga |
| --- | --- | --- |
| Core no reproducible | Rollback imposible | Fase 0 antes de la red; retardo fijo como alternativa |
| CPU insuficiente en Wii U | Pérdida de fps al resimular | R\_max medido; retardo adaptativo |
| Router sin UPnP o CGNAT | No se puede conectar | Diagnóstico claro; documentar alternativas |
| Estado malicioso del host | Posible explotación | Tamaño exacto, contraseña, aviso de confianza |
| Parser vulnerable | Ejecución de datos ajenos | Límites estrictos y fuzzing |
| SRAM dañada por corte | Pérdida de progreso | Escritura atómica, checkpoints y respaldos |
| Escrituras lentas | Congelamientos | Hilo aparte, no núcleo 0, frecuencia limitada |
| Cierre sucio de sockets | El Menú Wii U no carga | Cierre ordenado y probado siempre |
| WiFi con jitter | Rollbacks frecuentes | Recomendar cable; retardo adaptativo |

## 13. Pendientes que se cierran durante el plan

- Qué incluye exactamente el savestate de cada core, trucos y SRAM (paso 0.9).
- Valor mínimo realista de R\_max por core (paso 0.11).
- Si la cadena de herramientas ofrece UPnP y NAT-PMP o hay que implementarlos (paso 0.13).
- Tamaño y tiempo de transferencia del estado inicial en WiFi (Fase 2).
- Comportamiento exacto de los menús actuales ante el bloqueo de opciones (Fase 4).
