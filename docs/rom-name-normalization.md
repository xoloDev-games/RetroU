# Nombres de ROMs — comportamiento y pruebas de v0.5.1

RetroU normaliza nombres de juegos y carpetas al escanear: `á/é/í/ó/ú →
a/e/i/o/u`, `ü → u` y `ñ → n`, conservando mayúsculas/minúsculas. Reconoce
también tildes separadas de su letra. Cambia el nombre físico, no el contenido
ni la extensión del juego. Los nombres ASCII correctos, incluidos los drivers
de FBNeo, se conservan. Las pruebas generales de esta normalización todavía requieren Wii U.

## Resultado confirmado en Wii U — 2026-12-05

El usuario probó Conker latino: con tilde no se ejecuta y aparece el aviso de
revisar el log; una copia del mismo contenido con nombre sin caracteres
especiales sí funciona. N64-21 queda resuelto: el error de nombre se maneja
como excepción y no demuestra una incompatibilidad del hack. No se confirmó
el renombrado automático en esa prueba; usar nombres ASCII es la solución
comprobada. El issue #1 se cierra por instrucción del usuario.

## Colisiones

Se comparan los destinos dentro de cada carpeta sin distinguir mayúsculas y
minúsculas, antes de renombrar sus entradas:

| Nombres presentes | Comportamiento |
|---|---|
| `Día.z64` | Se normaliza a `Dia.z64` |
| `Día.z64` y `Dia.z64` | Conserva `Dia.z64`; deja intacto y omite `Día.z64` |
| `Tú.z64` y `Tü.z64` | Deja ambos intactos y los omite hasta corregirlos manualmente |
| `Niñez/` y `Ninez/` | Conserva `Ninez/`; no fusiona carpetas y omite la conflictiva |

Un toast de siete segundos pide corregir los nombres manualmente en la SD.
El log `sd:/retrou/retrou_<app>.log` detalla cada ruta, el destino propuesto y
el motivo. No añade sufijos, elimina juegos ni escoge arbitrariamente entre
dos candidatos. Reiniciar la app después de corregir los nombres. Esta función
no compara contenidos para deduplicar ROMs.

Si los caracteres no son normalizables, no hay una ruta segura o falla el
registro previo, conserva el archivo y lo omite con aviso. No intenta adivinar
qué letra representa un `_`. Se recomienda usar nombres sencillos sin tildes,
ñ ni otros caracteres especiales, respetando siempre los nombres de romsets
que exige FBNeo; renombrar un set no convierte una revisión incompatible.

## Datos anteriores

Los cambios se registran antes de ejecutarse en
`sd:/retrou/config/<app>/rom-name-changes.conf` (Atari: `config/atari2600/`).
Ese registro se reconcilia con los nombres presentes al reiniciar. Conservarlo
durante estas pruebas.

Se mantienen favoritos y se copian datos anteriores hacia la identidad nueva
cuando existe una correspondencia inequívoca: mapas/opciones por juego, SRAM,
estados, miniaturas, portadas y fondos. Los originales permanecen y un destino
de datos existente tiene prioridad. Una identidad antigua ambigua no se asigna
a otro juego. Not64 mantiene su identidad interna de guardados, independiente
del nombre del archivo.

Dentro de RetroU, las referencias antiguas de medios se resuelven mediante el
registro, incluidas listas y carpetas renombradas. No se reescribe el texto de
los descriptores. Para usar esos medios en otro programa puede ser necesario
actualizar sus referencias manualmente.

## Acceso de Wii U

El SDK puede enumerar `d_a` donde la SD guarda `día`. Un lector propio
FAT16/32 de solo lectura recupera los nombres LFN/SFN de una SD con sectores
de 512 bytes. Las operaciones de renombrado usan el SDK y una ruta comprobada;
no se escriben sectores crudos ni se añade libfat/libmocha como dependencia.
El acceso ASCII ordinario conserva el driver SDK sin bloquear sus operaciones
durante las lecturas del índice FAT.

Si el lector FAT no está disponible se conserva el SDK, y solo se normalizan
rutas que este pueda identificar sin pérdida. Una ruta sin alias seguro se
deja para corrección manual. El log de arranque `rom_paths` indica el estado.
N64 valida antes de liberar los gráficos de biblioteca: un error deja ruta y
errno en el log, sin iniciar el motor ni regresar sin explicación.

## Pruebas pendientes en Wii U con WUHB/Aroma

El agente no ha ejecutado esta ronda física ni ha renombrado archivos en la SD
conectada. RPX se compila, pero su prueba sigue descartada (REL-4).

| ID | Prueba | Resultado esperado |
|---|---|---|
| ROM-3 | Abrir cada app con juegos propios y carpetas con tildes/ñ | Nombres normalizados, contenido intacto y carga normal; registros `rom_paths` y `name_normalized` |
| ROM-5 | Probar `Día` + `Dia`, y `Tú` + `Tü`, con extensión de una ROM válida | Toast; canónico conservado y candidatos omitidos; ningún archivo reemplazado |
| ROM-5 | Repetir con carpetas, corregirlas manualmente y reiniciar | Sin fusiones; desaparece la omisión al resolver el conflicto |
| ROM-4 | Favoritos, mapas/opciones, SRAM, estados/miniaturas y portadas anteriores | Datos recuperados y originales conservados; no reemplaza una partida nueva existente |
| ROM-4 | Reiniciar, guardar/cargar, HOME, salir y probar una ruta inválida | Persistencia estable; error legible antes de ceder gráficos |
| ROM-3/4 | FBNeo con drivers ASCII y medios/listas MSX o Neo Geo CD | Drivers intactos y referencias anteriores resueltas dentro de RetroU |
| N64-21 | Rechazo con aviso si la ruta no es segura; misma ROM con nombre ASCII | ✅ Confirmado por el usuario en Wii U WUHB/Aroma el 2026-12-05 |

Compartir `retrou_n64.log`, sus rotaciones y `n64/retrou_n64.log` para Conker.
Ante un conflicto conservar también el log de la app y el registro de nombres.
La ejecución del hack con nombre ASCII ya fue confirmada; no se infiere una
prueba prolongada ni la aprobación de ROM-3/4/5.
