# Plan de migración de datos N64 en RetroU

## Estado de implementación

RetroN64U comprueba el origen al montar la SD. Si encuentra `retrou/n64`, muestra el aviso, bloquea los mandos y ejecuta la migración en segundo plano antes de abrir la biblioteca. La app revalida las copias por tamaño y SHA-256 y mueve el árbol original completo a `retrou/trash/n64` o al primer nombre disponible. Si encuentra un conflicto activo, muestra el destino y mantiene el árbol original accesible.

La importación de logs de la raíz se ejecuta por separado incluso si falta `retrou/n64`. Los logs por app se guardan en `logs/<app>/historical/` y los compartidos en `logs/legacy/`. Si dos archivos difieren, se guardan en rutas distintas. El registro de importación está en `logs/legacy/log-import.log`. El directorio histórico conserva su inventario aparte de la rotación de los logs de actividad.

El registro de intentos N64 está en `logs/n64/migration.log`. Un respaldo terminado se identifica por la carpeta y el manifiesto contiguo con el mismo nombre, por ejemplo `trash/n64/` y `trash/n64.manifest`. El manifiesto se escribe antes del traslado. Si existe solo el manifiesto, el traslado no se completó y el siguiente arranque vuelve a verificar las copias desde el origen. Los archivos activos en conflicto se conservan en sus dos ubicaciones y el registro indica el destino que requiere revisión. Los favoritos, perfiles y mandos que ya usa RetroU conservan sus rutas. Los archivos antiguos sin lector identificado quedan en el respaldo.

Las pruebas de PC cubren ausencia de origen, migración completa, destino idéntico, conflictos, colisión de mayúsculas, preservación de datos desconocidos e interrupciones durante la copia y justo antes del traslado. En Cemu, la migración completó el traslado a trash y abrió la biblioteca. Se comprobaron 300 archivos en el respaldo y 299 en sus destinos contra los tamaños y SHA-256 del manifiesto, sin diferencias. El archivo restante quedó solo en el respaldo. En Wii U, el usuario confirmó que la app carga estados y partidas SRAM desde la SD migrada. En la ronda de persistencia en Wii U, el usuario confirmó que recuperó el guardado y el estado después de volver a abrir RetroN64U. El log de Ocarina of Time registra la lectura de SRAM desde `saves/n64/save` y la carga del slot 1 con resultado 0. En Cemu, el usuario también confirmó el bloqueo de mandos durante la pantalla de espera.

## Orden de trabajo

Primero fijar el mapa de rutas. Después hacer que RetroN64U lea y escriba en esas rutas y probarlo con una SD de ensayo preparada a mano. Por último conectar la migración automática al arranque y probarla con copias de datos antiguos. Así, si una partida funciona cuando se coloca a mano y falla después de migrar, la investigación empieza en el migrador.

La migración se desarrollará aparte de la regresión de GoldenEye. Para distinguir un problema de ruta de uno de emulación, las pruebas de persistencia usarán primero Banjo-Kazooie para estados y Zelda para guardado dentro del juego. Se conservarán el formato binario y la identidad de cada juego y slot.

## 1. Inventario y mapa

Todas las rutas de la tabla son relativas a `sd:/retrou/`, también en la SD virtual de Cemu.

| Origen | Destino propuesto | Tratamiento |
|---|---|---|
| `n64/saves/` | `saves/n64/save/` | Conservar identificadores, extensiones y contenido de EEPROM, SRAM, FlashRAM y Controller Pak. |
| `n64/states/` | `snap/n64/` | Conservar subcarpetas por juego, slots `.o64s` y sus archivos asociados. Mantener el lector de estados N64. |
| `n64/shaders/` | `shaders/n64/` | Conservar la estructura de caché. RetroN64U crea la carpeta según la necesite. Decidir por core si otra consola necesita su propia carpeta. |
| `n64/config/` y opciones del motor en la raíz | `config/n64/` | Identificar qué archivos siguen activos, incluidos los ajustes de GLideN64. Validar el formato de perfiles, favoritos y mandos antiguos antes de incorporar valores. Preservar los ajustes actuales si ambos existen y documentar los conflictos. |
| Logs y archivos de diagnóstico reconocidos | `logs/n64/` | Actualizar productores, rotación y rutas mostradas en pantalla. Conservar logs históricos en el respaldo si el destino ya existe con otro contenido. |
| Archivos desconocidos o de herramientas antiguas | `trash/n64/` junto con el árbol original | Inventariarlos y conservarlos íntegros. Asignar destino activo solo cuando se identifique un consumidor. |

La biblioteca ya lee `roms/n64/`. Los favoritos y otros ajustes que ya residen en las rutas actuales conservan esa ubicación. En esta etapa se documentará qué nombres son de RetroU actual, cuáles son históricos y cuáles deben convertirse para que la app los lea.

## 2. Lectura y escritura en las rutas nuevas

Definir un resolver de rutas N64 a partir de la raíz de la SD. Entregar rutas explícitas a guardados, estados, configuración, caché y logs. El puente actual comparte una sola raíz con varios subsistemas. Separarla evita que un cambio para shaders desplace también las partidas. Mantener el directorio del diagnóstico independiente y retirar del frontend el `mkdir` de `retrou/n64`.

Para aislar la prueba de rutas, usar una SD de ensayo sin la carpeta anterior. Colocar una partida y un estado conocidos en los destinos nuevos. Verificar que la app los lee, guarda, reabre y encuentra la miniatura del estado. Comprobar que el caché se genera en la carpeta nueva y que no reaparece `retrou/n64`. Probar también un arranque con una SD vacía. El resultado de esta etapa fija el mapa que usará el migrador.

### Logs de todas las aplicaciones

- Centralizar el directorio de logs en `sd:/retrou/logs/`, con una subcarpeta por aplicación: `nes/`, `snes/`, `gba/`, `n64/`, `msx/`, `fbneo/` y `atari2600/`. Cada app crea su subcarpeta al montar la SD. La SD virtual de Cemu usa la misma estructura.
- Conservar como máximo tres versiones por archivo, el actual, `.1` y `.2`. Al iniciar otra sesión de registro se retira la versión más antigua. Los mensajes de escaneo e interfaz se escriben en `retrou_scan.log` y `retrou_ui.log`. Por ejemplo, N64 escribirá el log del frontend en `retrou/logs/n64/retrou_rpx.log` y el del motor en `retrou/logs/n64/retrou_n64.log`. Aplicar el resolver común al arranque, escaneo, descargas, diagnósticos de ROM, interfaz y motores. Si la SD no está disponible, conservar los errores de arranque en memoria hasta que se pueda abrir el log.
- Actualizar los avisos en pantalla y la documentación de las siete apps, incluidos los mensajes de ROM omitida y diagnóstico de FBNeo. El texto debe apuntar al mismo archivo que usa el escritor.
- Inventariar los logs históricos de la raíz y sus rotaciones. Importar los que se puedan atribuir con certeza a una app y conservar los compartidos, como el antiguo `retrou_rpx.log`, en `retrou/logs/legacy/`. Verificar las copias antes de retirar los originales de la raíz. Preservar ambos archivos si el destino tiene contenido distinto. Este traslado tiene su propio registro y también se ejecuta cuando falta `retrou/n64`. En ese caso se omite la migración de datos N64 y su aviso.
- Probar en cada app que sus logs se crean, se pueden rotar, coinciden con las rutas anunciadas al usuario y dejan de aparecer en la raíz. Verificar también que dos apps que usan el nombre `retrou_rpx.log` escriben en sus respectivas carpetas.

## 3. Migración automática en el arranque

1. Tras montar la SD e inicializar la pantalla, comprobar si existe `retrou/n64` como directorio. Si no existe, arrancar normalmente sin aviso ni operación de migración. Distinguir ausencia de un fallo de lectura.
2. Si existe, mostrar **«RetroU ahora usa otra estructura para los datos de N64. Migraremos tus datos automáticamente, sin pérdida de datos. Conservaremos la carpeta original en la papelera de RetroU.»** Antes de habilitar la biblioteca o iniciar trabajos que usen datos, mostrar una pantalla de espera con progreso.
3. Bloquear el enrutamiento de mandos a acciones de la app durante todo el proceso. Mantener el dibujo de la pantalla y el procesamiento de eventos del sistema. Ejecutar la copia en segundo plano y vaciar eventos de mando acumulados al salir de la espera.
4. Inventariar archivos y destinos antes de escribir, con detección de colisiones que diferencien solo mayúsculas, espacio disponible y destinos preexistentes. Copiar cada archivo nuevo a un temporal en su directorio de destino, cerrar, comprobar tamaño y SHA-256 y luego renombrar. Registrar la operación en un manifiesto reanudable. Si el destino ya contiene bytes idénticos, marcarlo verificado. Ante un conflicto con guardados, estados o configuración activa, conservar ambas versiones y dejar la migración pendiente. La ruta antigua sigue accesible para recuperación controlada. Los logs históricos conflictivos quedan en el respaldo con registro en el manifiesto.
5. Verificar todos los destinos requeridos y el inventario de archivos que se conservarán solo en el respaldo. Como último paso, renombrar el árbol original completo dentro de la misma SD a `retrou/trash/n64/`. Si ya existe un respaldo, elegir otro nombre bajo `trash`. Sellar el manifiesto antes de trasladar el árbol y mostrar la ruta del respaldo. Retirar la pantalla de espera y reactivar los mandos cuando termine la operación.
6. Si falla una copia, verificación, escritura del manifiesto o traslado a `trash`, informar de la etapa y conservar `retrou/n64`. Permitir reintentar de forma segura al próximo arranque. Una copia interrumpida se verifica o se vuelve a copiar. Una interrupción tras el traslado final se reconcilia por el manifiesto y el respaldo registrado. No limpiar automáticamente el contenido de `trash`.

## 4. Pruebas y recuperación

- PC y Cemu con una SD de ensayo. Probar ausencia de la carpeta, migración completa, destino idéntico, destino distinto, archivos desconocidos, poco espacio, lectura o escritura denegada, y reintento tras interrumpir copia o traslado. Revisar que los mandos no actúan durante la espera y que un segundo arranque no vuelve a mostrar el aviso.
- Wii U con copia de seguridad de una SD real. Comprobar aviso, espera visible, guardado y recuperación de Zelda, carga y guardado de un estado de Banjo-Kazooie, caché en la ruta nueva y respaldo completo en `trash`. Cerrar y abrir de nuevo para verificar persistencia.
- Recuperación. Trabajar desde una copia del respaldo. El manifiesto identifica origen, destino y hash. Restaurar solo lo necesario y comprobar si el usuario creó partidas nuevas después de migrar. Para volver a una versión de RetroU que espera las rutas antiguas, recuperar una copia de `trash/n64` en `retrou/n64` sin superponer datos recientes.

**Aceptación:** el arranque sin `retrou/n64` funciona, los datos migrados se leen desde sus destinos y el árbol original se conserva íntegro en `trash` después de una migración verificada. Ante un fallo o conflicto de datos activos, el origen se conserva y la app informa que falta completar la migración.
