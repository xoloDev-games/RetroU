# Pruebas pendientes — v0.2.2-fixes.1

La ronda anterior fue confirmada por el usuario en **Wii U física, WUHB con Aroma**, el 2026-12-02. Las excepciones fueron MSX-1..8 y Resident Evil 2 en N64-15. Esta tanda corrige además los fallos nuevos de vídeo, Assets y controles. No se da por probado el código nuevo en hardware. Los RPX de esta ronda siguen pendientes.

Extraer el ZIP principal en la raíz de la SD, combinando carpetas y conservando datos. C-BIOS viene dentro del mismo ZIP. Las BIOS originales se comprueban/descargan en la propia consola; no están empaquetadas. No borrar configuraciones para probar la actualización. Conservar logs tras cada fallo.

| ID | Pasos | Resultado esperado |
|---|---|---|
| BIOS-4 | MSX con red: iniciar la app y esperar la comprobación; probar también Assets → Descargar BIOS faltantes. Repetir sin red y cancelar con X; después reintentar. | Perfiles MSX/MSX2/MSX2+/MSXturboR y referencias completas en `retrou/config/msx/system/Machines`, bases en `Databases`. C-BIOS y configuraciones personalizadas conservadas. Un fallo no instala un perfil nuevo incompleto; la biblioteca sigue respondiendo. |
| UI-16 | FBNeo y MSX: abrir Assets durante comprobación, descarga, error y finalización; recorrer sus siete opciones. | Estado BIOS, progreso, cancelación y ayuda legibles, sin textos encimados. Mando y touch seleccionan las filas correctas. |
| FB-VIDEO-1 | En una misma sesión: Neo Geo → Pocket → CPS-2 → CPS-3 → Neo Geo. Cerrar ROM entre cambios; repetir comenzando por Pocket y después por CPS. Reabrir también dos juegos del mismo sistema. | Imagen, colores y proporción correctos en cada cambio; sin líneas, píxeles corruptos ni bloqueo. Audio/input conservados. |
| NAV-13 | Durante una ROM de cada una de las seis apps, HOME → Ajustes; volver al juego. | La opción dice «Ajustes». Solo abre las opciones de la ROM activa; no expone ajustes generales ni deja pasar botones al juego. En biblioteca, + mantiene el acceso a ajustes generales y «Este juego». |
| CTRL-14 | En cada app: HOME → Ajustes → Controles. Comparar con Ajustes principales; asignar mandos, cambiar orden, intentar repetir A con un mando ya unido y mapear botones. Usar A/Y/X/−, L/R y perfiles (+); guardar, cerrar y reabrir. | Mismas tarjetas y flujo de orden/editor, puertos admitidos por core/juego. El orden termina al unirse todos los mandos conectados admitidos. Ningún mando se reasigna al repetir A. A reemplaza/intercambia, Y añade, X desasigna, − reinicia, perfiles y mapas persisten. Las excepciones de esta ROM no alteran generales ni otra ROM. N64 permite volver al juego/biblioteca y salir con HOME sin bloqueo. |
| CTRL-15 | FBNeo, juego de lucha de seis botones: seleccionar Puño ×3 y Patada ×3 en el editor; asignar ZL/ZR u otros botones con A, añadir con Y y desasignar con X. Mantener y soltar en partida; guardar perfil/mapa y reiniciar. | Se ven tres puntos verdes sobre los tres puños o las tres patadas. Funcionan como cualquier acción asignable, sin secuencia ni autofire: el core activa simultáneamente el combo y lo suelta. Asignación persistente; perfiles anteriores siguen cargando, con combos inicialmente sin mapear. Efecto de estas macros según el juego compatible con FBNeo. |
| N64-16 | Resident Evil 2 (USA) (Rev 1), GamePad: disparar la pistola, recibir daño por agarre; abrir HOME mientras vibra y cerrar ROM. Repetir un juego que ya vibraba correctamente. | Pulsos perceptibles; parada inmediata al pausar, desactivar vibración, desconectar o salir. Si falla, conservar `retrou/n64/retrou_n64.log` y `retrou/retrou_n64.log`; anotar si fue tras cargar un estado. |
| N64-15 | Repetir vibración por puerto y excepción por ROM, con GamePad/Pro si se tienen disponibles. | Ajustes heredados/por-ROM correctos, sin motor sostenido al pausar/salir. La confirmación previa general se conserva; falta validar los pulsos nuevos. |

## MSX: repetir las ocho pruebas pendientes

Completar BIOS-4 antes de los casos con firmware original. Conservar juegos y BIOS obtenidos legítimamente; no se necesita crear archivos manuales por ROM.

| ID | Pasos | Resultado esperado |
|---|---|---|
| MSX-1 | Cartuchos de MSX/MSX2 y, si se dispone, MSX2+/turboR; Auto y preset explícito por ROM. Probar también un perfil incompleto sin permitir descarga. | Arranque compatible; mensaje de archivo faltante en lugar de bloqueo. C-BIOS sigue disponible para cartuchos con Auto. |
| MSX-2 | DSK, CAS y lista M3U compatible; cambiar disco con el menú. | Medios cargan con el firmware adecuado; lista sin pistas/discos duplicados. Las cintas pueden requerir comandos de teclado según juego. |
| MSX-3 | Teclado virtual, joystick y teclas X/Y/R por ROM; mantener/soltar y volver del menú. | Navegación y entrada correctas, sin teclas retenidas ni input filtrado durante pausa. |
| MSX-4 | Guardado persistente y cuatro estados con miniatura; cerrar/reabrir. | Partida y estados recuperables, miniaturas correctas. |
| MSX-5 | Descargar portadas/fondos/información y recorrer biblioteca. | Assets disponibles aplicados; fallos individuales no bloquean ni destruyen archivos existentes. |
| MSX-6 | Jugar al menos 30 minutos; incluir Mazy, HOME, reapertura y salida al sistema. | Audio/input estables, sin bloqueo ni tecla retenida. Registrar duración y título. |
| MSX-7 | Comprobar instalación del ZIP con las tres máquinas C-BIOS y bases; usar Auto para cartuchos. | C-BIOS funciona como alternativa libre. No atribuirle soporte de BASIC/disco/cinta/turboR. |
| MSX-8 | Descargas automáticas/manuales de BIOS y assets, navegar mientras avanzan y cancelar/reintentar. | Biblioteca, barra de progreso y sonidos siguen activos; puede salir con HOME sin congelar. |

## Distribución

**REL-4:** validar las seis WUHB actualizadas con Aroma y los seis RPX con Tiramisu/HBL por separado: arranque, una ROM, HOME/menú rápido, cerrar ROM, abrir otra y salir al menú Wii U. Los resultados WUHB no confirman RPX. No hace falta repetir como fallidas las pruebas anteriores que ya se aprobaron: la suite anterior queda como registro y referencia para cualquier regresión adicional.


Confirmación posterior del usuario, 2026-12-02: «Todas las pruebas OK». Se conserva el entorno explícito previo Wii U WUHB/Aroma; RPX sin confirmación por formato. La mejora adicional N64-17 se valida por separado en hardware-suite-v0.2.2-fixes.2.md.
