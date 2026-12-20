# Suite completa de hardware — v0.2.1-bios.1

Fecha: 2026-12-02. **45 pruebas de hardware pendientes y una revisión documental (LIC-1).** Los OK anteriores de esta ronda fueron Cemu/WUHB: no sustituyen pruebas en Wii U. Esta guía cubre las seis apps actuales; PS1, SEGA/Saturn y Dreamcast no forman parte de esta compilación.

## Preparación

1. Respaldar `retrou/config/`, `retrou/saves/`, `retrou/snap/` y las BIOS propias. No borrar partidas para probar.
2. Instalar el ZIP local `RetroU-v0.2.1-bios.1.zip` en la raíz de la SD. Contiene seis WUHB, seis RPX, C-BIOS MSX y documentación. No contiene BIOS originales ni juegos.
3. Probar **WUHB con Aroma** y registrar después los resultados **RPX con Tiramisu/Homebrew Launcher**. Anotar formato y entorno en cada resultado; una prueba de Cemu sigue siendo distinta.
4. Usar ROMsets propios compatibles: Neo Geo, un Pocket monocromo y uno Color, un CPS de cada placa; CD, disco/cinta MSX y multijugador solo si se dispone de contenido compatible. Si falta material, marcar pendiente/no probado, no OK.
5. Para aislar la descarga de BIOS, desactivar temporalmente la auto-descarga de imágenes. `BIOS al iniciar` es independiente y viene activado. La comprobación se realiza después del escaneo, en segundo plano, antes de las descargas de imágenes en la misma cola. No impide abrir Ajustes/biblioteca.
6. BIOS FBNeo instaladas en `retrou/config/fbneo/system/fbneo/`: `ngp.zip`, `neogeo.zip`, `neocdz.zip`. También se reconocen ZIP válidos en `system/` o junto al juego. Para simular ausencia, mover temporalmente **todas las copias aplicables** a `retrou/respaldo-pruebas/`, fuera de las rutas de búsqueda; conservarlas.

## Descarga y validación de BIOS

| ID | Procedimiento en Wii U | Resultado esperado |
|---|---|---|
| BIOS-1 | Con juegos Pocket/Neo Geo/CD detectados, conexión disponible y sus BIOS ausentes, arrancar FBNeo y navegar mientras descarga. Reiniciar con las BIOS ya instaladas. Repetir con solo CPS o biblioteca vacía. | Descarga solo las familias necesarias, una vez por sesión y sin bloquear UI. Pocket trae ambos CRC 6232df8d/6eeb6f40. El segundo arranque conserva BIOS válidas sin solicitarlas otra vez. CPS/biblioteca vacía no descargan BIOS. |
| BIOS-2 | Ajustes → Assets: recorrer las siete filas con D-pad/stick/touch. Desactivar «BIOS al iniciar», reiniciar y usar «Descargar BIOS faltantes (A)». Pulsar A repetidamente mientras está en cola; solicitar también portadas/fondos. Cancelar con X y reintentar cuando termine la cancelación. | Preferencia persistente, descarga manual funciona con auto desactivado; progreso/estado visibles, un solo trabajo BIOS activo/en cola, sin trabajos concurrentes. X cancela la tanda/cola sin cerrar la app. Reintento posterior funciona. |
| BIOS-3 | Respaldar BIOS válidas. Probar sin red; después una copia incompleta/corrupta y volver a conectar. Cancelar durante la descarga, cerrar con HOME durante una tanda y reiniciar. Revisar `.download` y `.bak.n`. | UI/HOME siguen respondiendo. Fallos no sustituyen originales ni instalan HTML/ZIP corruptos; temporales se limpian. Reemplazos correctos conservan la BIOS inválida anterior como `.bak.n`, sin sobrescribir respaldos. Conservar una BIOS válida recomprimida/con nombres distintos no fuerza descarga. Los hashes remotos incorrectos se cubren además con fixtures host; no cambiar URLs de producción para probar. |

## Catálogo, carga y estabilidad FBNeo

| ID | Procedimiento | Resultado esperado |
|---|---|---|
| FB-ZIP-1 | Pocket con nombres ZIP descriptivos; cambiar opciones/favorito, reiniciar y abrir/cerrar dos veces. | Driver identificado por tamaño/CRC sin renombrar el original; preferencias persisten. Alias temporal abreviado se limpia. Pocket Tennis CRC89410850 no se acepta como el esperado 4b1eed05. |
| FB-CAT-1 | Separar ROMsets en neogeo/pocket/cps; dejar un archivo ajeno en una raíz incorrecta y un archivo desconocido, usando copias de prueba. | Solo cuentan archivos compatibles con su raíz. No hay juegos duplicados entre categorías, ni BIOS/pistas listadas. En la misma colección auditada: 63 Neo Geo, 10 Pocket, 47 CPS, total 120; otras colecciones tienen otros conteos. |
| FB-LOAD-1 | Con auto BIOS desactivado, intentar Pocket sin BIOS y un CPS-2 sin clave; después abrir un juego completo. | Mensaje «ROMset incompleto», detalle de archivos/CRC en log y retorno a biblioteca. Sin pantalla de error tratada como ROM activa ni guardado de SRAM inválida. El juego válido posterior carga. |
| FB-AUD-1 | Reiniciar FBNeo con frecuencia Auto; jugar CPS-3 unos 30 min y repetir con la preferencia manual si se usa. | Audio estable y cola acotada; guardar `FBNeo timing`, FPS y título. No prometer velocidad completa sin medir; registrar cualquier bajada sostenida. |
| FB-COLOR-1 | Revisar colores de Metal Slug y CPS; guardar estado y comparar su miniatura. | Colores correctos tanto en juego como en miniatura, sin tinte azul/verde ni canales intercambiados. |
| FB-NAV-1 | Cards, Lista y Carrusel: recorrer Todos/Neo Geo/Pocket/CPS circularmente. ZL/ZR en todas; L/R también cambia sistema en Cards. | Selección y lista correctas; L/R conserva su función alfabética en Lista/Carrusel, sin mezclas de familias. |
| ROM-3 | Revisar colección organizada, SFA2 europeo completo, Puzzle Bobble y respaldo de avsp/avspu. | Juegos reconocidos; originales preservados fuera de biblioteca. Los 45 arcade ajenos permanecen conservados y excluidos del registro reducido. Padres y clones necesarios no se borran como duplicados. |

## Neo Geo y CPS

| ID | Procedimiento | Resultado esperado |
|---|---|---|
| NEO-1 | Abrir dos AES/MVS compatibles, salir y alternarlos; revisar opciones de BIOS/modo admitidas. | Carga, color e input correctos. BIOS estándar válida; variantes opcionales seleccionadas deben estar presentes en el romset propio. |
| NEO-2 | Abrir CD/CDZ compatible con sus pistas; probar CDDA y cambio de disco si el juego/core lo permite. | Medio y audio correctos, sin pistas duplicadas en biblioteca; BIOS CD distinta de arcade. |
| NEO-3 | Con ngp.zip completo, abrir Pocket monocromo y Color/Mazy; cerrar y repetir. | Ambos cartuchos ejecutan y reciben input; no faltan BIOS ni aparece doble prefijo ngp_. No basta que figuren en biblioteca. |
| NEO-4 | Remapear acciones reales, ordenar mandos y desconectar/reconectar Pro; repetir según puertos del juego. | Puertos/acciones corresponden al driver, Pocket de un jugador; HOME no llega al core. |
| NEO-5 | Descargar portadas, fondos e información de las familias; favoritos y nombres ZIP intactos. | Recursos de la plataforma correcta, sin renombrar archivos para obtener arte. Recursos inexistentes se informan como tales. |
| NEO-6 | SRAM/NVRAM disponible, cuatro estados/miniaturas, HOME, cerrar ROM, segunda ROM y cerrar app. | Persistencia de la ROM correcta y audio estable; menú pausa y bloquea input del juego; regreso al sistema sin freeze. |
| CPS-1 | Abrir un CPS-1, CPS-2 y CPS-3 compatibles. Probar avsp europeo y SFA2 reparados. | Driver/placa correctos. avspu/megaman2 todavía necesitan sus claves si faltan: no confundir error de romset con BIOS del sistema. |
| CPS-2 | Configurar seis botones, Start/moneda, orden y puertos que admita el juego. | Acciones independientes y etiquetas reales; sin botones perdidos ni input filtrado al abrir HOME. |
| CPS-3 | Portadas/fondos y etiquetas por placa; probar orientación si se dispone de un juego vertical. | Recursos, aspecto, orientación y miniatura correctos. |
| CPS-4 | Cuatro slots con miniatura y NVRAM disponible; cerrar/reabrir y probar títulos de otra plataforma. | Estados/persistencia correctos, sin colisiones de nombres o partidas entre sistemas. |
| CPS-5 | 30 min por placa; pausas HOME y tres ciclos de abrir/cerrar alternando Neo Geo/Pocket/CPS. | Audio y controles estables, sin bloqueo. Anotar FPS/lentitud especialmente en CPS-3 y adjuntar métricas. |

## MSX y configuración por ROM

| ID | Procedimiento | Resultado esperado |
|---|---|---|
| MSX-1 | Cartuchos MSX/MSX2 y presets disponibles MSX2+/turboR con sus BIOS propias cuando hagan falta. | Máquina compatible; C-BIOS funciona con los cartuchos que soporte, sin afirmar compatibilidad BASIC/cintas/discos completa. Diagnóstico claro de firmware faltante. |
| MSX-2 | Discos, cintas y M3U propios compatibles; cambiar medios si está disponible. | Medios correctos, pistas/listas sin entradas duplicadas ni bloqueo. |
| MSX-3 | Teclado virtual, joystick, teclas configuradas por ROM; abrir/cerrar HOME. | Input correcto y sin teclas sostenidas después de cerrar teclado/menú. |
| MSX-4 | SRAM/medios persistentes y cuatro estados con miniaturas; cerrar y reabrir. | Datos persistentes y slots correctos por ROM. |
| MSX-5 | Carátulas/fondos de MSX/MSX2 y cambio de vistas. | Recursos de la plataforma/título correctos. |
| MSX-6 | Jugar 30 min, HOME, volver a biblioteca, abrir otro juego y cerrar app. | Audio estable, core pausado en menú, reapertura y salida sin congelamiento. |
| MSX-7 | SD de instalación nueva con Machines/Databases C-BIOS incluidas. | Arranque de cartucho compatible sin copiar paquetes adicionales; firmware propio se instala en su máquina/ruta documentada, no se sustituye por C-BIOS. |
| MSX-8 | Descargas manuales/automáticas MSX mientras se navega y se entra/sale de Ajustes. | UI, sonidos, progreso y entradas siguen respondiendo; HOME puede salir. |
| CFG-ROM-1 | En las seis apps, cambiar un general, añadir excepción en ROM A y abrir ROM B; restaurar herencia. | Excepción solo en A; B hereda generales; sin contaminar mapas/imagen de otras ROMs. |
| CFG-ROM-2 | Plus desde biblioteca con distintas ROMs seleccionadas. | Ajustes generales existentes y «Este juego» apuntan a la selección correcta. |
| CFG-ROM-3 | HOME durante ROM → configuración del juego y controles. | Solo configuración de la ROM activa; el juego está pausado y no recibe la navegación del menú. |
| CFG-ROM-4 | Cambiar opción que requiere reinicio y usar «Reiniciar y aplicar». | Opción aplicada al reiniciar esa ROM; sin freeze, input duplicado ni mezcla de parámetros. |
| CFG-ROM-5 | Guardar opciones/remapeo, reiniciar app y restaurar ajustes del juego. | Persistencia y restauración correctas; no borra favoritos, mapas históricos ni partidas. |

## Regresión y distribución

| ID | Procedimiento | Resultado esperado |
|---|---|---|
| N64-15 | Juego con Rumble Pak, GamePad/Pro compatibles: vibración por puerto, excepción por ROM, pausa, desconexión y salida. | Vibración física donde corresponda; parada al pausar/reasignar/salir; no inventar soporte en mandos sin vibración. |
| BOOT-4 | Arrancar FBNeo en frío y después de salir de otra app. | Splash/biblioteca y entrada funcionan, sin bloqueo previo a main. |
| BOOT-5 | GBA: biblioteca grande, Ajustes y juego después de arrancar. | Sin cierre tras audio_ready ni fallo de escaneo. |
| AS-9 | GBA/SNES/MSX: descargas auto y manuales, navegar/cancelar/salir según opciones disponibles. | Sin congelar UI/audio ni dejar barra detenida permanentemente; archivos previos válidos conservados ante fallos. |
| AS-10 | FBNeo: portadas, fondos y metadata para Neo Geo/Pocket/CPS; repetir después de descargar BIOS. | Descargas disponibles correctas; campos inexistentes no se inventan. Cola de BIOS e imágenes funciona sin bloquear. |
| UI-14 | Revisar splash en TV y GamePad en las seis apps. | Composición centrada, sin desplazamiento a la derecha. |
| UI-15 | MSX Yamaha y arcade F700 de FBNeo en icono/splash/editor de controles. | Imágenes y marcadores de acciones correctos y legibles. |
| NAV-12 | Navegar rápido, mantener D-pad/stick, letras, paginación y vistas en bibliotecas grandes. | Navegación fluida sin lecturas/decodificaciones de portadas bloqueando el hilo UI. Registrar FPS y cualquier caída. |
| REG-FB-1 | En NES/SNES/GBA/N64/MSX/FBNeo: abrir juego, input/audio, HOME, cerrar, segunda ROM y salir al sistema. | Sin regresión; solo FBNeo presenta las dos filas de BIOS. Las otras cinco apps mantienen su interfaz y configuración. |
| DOC-3 | Instalar ZIP en SD de prueba; seguir rutas/formatos/BIOS de la documentación sin ayuda externa. | Seis apps y C-BIOS en sus rutas; datos del usuario preservados. Ninguna BIOS original viene incorporada en el ZIP. |
| REL-4 | Repetir arranque/carga/HOME/segunda ROM/salida con los seis WUHB Aroma y los seis RPX Tiramisu/HBL. | Registrar ambos formatos por separado; no trasladar el OK de WUHB a RPX ni de Cemu a Wii U. |

**LIC-1 (documental):** comprobar LICENSES/CREDITS/fuentes correspondientes, C-BIOS y procedencia de los archivos descargados. La licencia MIT de RetroBIOS cubre su software/metadata, no las BIOS de fabricantes. No hay archivos originales de BIOS ni solicitudes de donación del proyecto dentro del paquete.

## Reporte y logs

Anotar por ID: `OK / error / parcial / no probado`, WUHB o RPX, juego/región, mando(s), minutos y acción que falla. No marcar OK cuando falta contenido para probar. Probar primero BIOS-1/2/3 y NEO-3/CPS-1; continuar después con guardados y sesiones largas.

Conservar `retrou_scan.log`, `retrou_ui.log` y `retrou_rpx.log` con sus rotaciones `.1` y `.2` en `retrou/logs/fbneo/`, o sus equivalentes en la carpeta de la app probada. En `retrou/logs/n64/` incluir también `retrou_n64.log` y `retrou64_gx2.log`. Las líneas `BIOS:` indican archivo validado/instalado/fallo; `FBNeo timing` distingue ejecución, espera y cola. Adjuntar logs del intento fallido antes de acumular nuevos arranques que los roten.
