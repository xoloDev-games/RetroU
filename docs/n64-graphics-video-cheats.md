# RetroU64 · Compatibilidad gráfica, vídeo y trucos

Base: RetroU v0.6.0. Mantener cada bloque en un commit y una prueba de Wii U/Aroma identificables.

## Compatibilidad gráfica

### Descarga e instalación manual

RetroU64 solicita el catálogo al arrancar si faltan tanto el archivo
descargado como el manual. La operación usa la cola de Assets y su
progreso. Se puede repetir con Ajustes → Assets → Actualizar perfiles
gráficos. El resultado aparece en la cuenta de fallos de la descarga y
en el log de la interfaz como `n64_profiles_download_ok` o
`n64_profiles_download_failed`.

El origen es `gonetz/GLideN64`, revisión
`a04081ad6a966a9413bea63a55f502e0dc98bb18`, archivo
`ini/GLideN64.custom.ini`. La descarga verifica su SHA-256 antes de
instalar `sd:/retrou/config/n64/GLideN64.downloaded.ini`. Un error
conserva el archivo anterior. Se carga al abrir la siguiente ROM.

Para instalarlo manualmente, copia ese INI a la misma ruta y nombre.
Los ajustes propios van en
`sd:/retrou/config/n64/GLideN64.custom.ini`. Este archivo tiene prioridad
sobre los ajustes de fábrica de Wii U y el catálogo descargado.

Ejemplo de excepción manual para Banjo-Kazooie:

```ini
[BANJO-KAZOOIE]
frameBufferEmulation\copyToRDRAM=1
```

Las secciones se identifican por el nombre interno del encabezado de
la ROM, convertido a mayúsculas. Los espacios se escriben `%20`, los
apóstrofos `%27` y el carácter `&` como `%26`. El nombre del archivo
de la ROM en la biblioteca no determina la sección.

Si un hack conserva el nombre interno original, comparte ese perfil.
Si necesita ajustes distintos, su encabezado debe identificar un nombre
interno distinto para permitir otra sección. Conviene trabajar sobre una
copia del hack y comprobar sus requisitos antes de modificar el encabezado.
RetroU64 permite copiar las claves gráficas admitidas del INI oficial y
ajustarlas en la sección correspondiente.

Pruebas de Aroma: comprobar descarga sin INI local, actualización manual,
conservación del INI propio y del catálogo anterior sin conexión, y apertura
de Banjo y Mario Kart tras finalizar la descarga.

La candidata `native/build/n64-graphics-factory/` incorpora los ajustes
de Banjo-Kazooie y Mario Kart 64 del INI versionado como valores de
fábrica. Los ajustes presentes en el INI de la SD tienen prioridad.
Probar la transición de piezas de Banjo al pulsar Start y los menús de
Mario Kart, comparando también la fluidez. Las opciones de escalado y
suavizado siguen pendientes.

El menú rápido muestra Trucos antes de Salir del juego. El usuario
confirmó la corrección de activación boot2 en Wii U/Aroma.

- Incluir los perfiles de GLideN64 de una revisión fijada. Conservar las excepciones locales y evaluar ajustes de Wii U por juego.
- Usar la cola de Assets para actualizar perfiles en biblioteca. Validar tamaño, formato y revisión antes de reemplazar la caché. Conservar el último archivo válido y los ajustes propios si falla la descarga.
- Probar en Banjo-Kazooie la transición con piezas visibles y en Mario Kart 64 las pantallas con uniones de texturas. Comparar calidad y fluidez con v0.6.0 antes de extender los cambios a más juegos.

Fuente: [perfiles de GLideN64](https://github.com/gonetz/GLideN64/blob/master/ini/GLideN64.custom.ini).

## Vídeo a 720p

La candidata `native/build/n64-720p-filters/` usa un lienzo fijo de
960×720 (4:3). La presentación respeta el aspecto y la escala elegidos.
El modo HDMI sigue la configuración del sistema Wii U, y el GamePad usa
su pantalla nativa. El selector de resolución anterior se retiró por
petición del usuario después de que Banjo a 1080p descendiera a unos
10–15 FPS. El valor antiguo de resolución en picture.conf se ignora.

Ajustes generales → Vídeo ofrece tres controles de calidad:

- Antialiasing FXAA, desactivado, suave, medio o alto. Suave conserva
  los umbrales de la versión anterior. Medio y alto reducen el contraste
  mínimo requerido para tratar un borde y suavizan más zonas.
- Nitidez desactivada, baja, media o alta. Se aplica después del FXAA,
  con límites basados en los colores vecinos para reducir halos.
- Escalado bilineal, activado o desactivado. Selecciona interpolación
  lineal en la presentación. FXAA también requiere interpolación lineal
  para sus muestras entre píxeles.
- Filtrado anisotrópico, desactivado, 2× o 4×. Se aplica a texturas de
  geometría 3D según el estado de dibujo y los shaders de GLideN64.
  Ayuda a conservar detalle en superficies vistas en ángulo. Las
  texturas 2D y las rutas de muestreo exacto pueden no mostrar cambios.

Las opciones se guardan en `sd:/retrou/config/n64/picture.conf` y se
aplican al abrir la siguiente ROM. Permanecen únicamente en el menú
general. Se conservan las selecciones previas de filtro y bordes. En
instalaciones sin ajustes, FXAA y bilineal empiezan desactivados y la
nitidez en cero.

### Prueba de Aroma

1. Abrir Mario Kart y comprobar que el selector de resolución desapareció.
2. Comparar FXAA desactivado y activado, cerrando y reabriendo la ROM.
   Revisar los bordes diagonales de los karts y el texto de los menús.
3. Con FXAA activo, probar nitidez baja, media y alta. Comprobar si mejora
   la definición sin introducir halos visibles.
4. Comparar bilineal activado y desactivado. Su efecto depende de la
   escena y del remuestreo, y puede ser pequeño en imágenes alineadas.
5. Confirmar fluidez en Banjo, transición de piezas, GoldenEye, TV y
   GamePad, HOME, estados y reapertura de ROM.
6. Reiniciar la aplicación y comprobar persistencia de las tres opciones.

La candidata `native/build/n64-fxaa-aniso/` incluye ambas ampliaciones.
El valor «Activado» de FXAA se conserva como Suave. La anisotropía
empieza desactivada. Cambiar de nivel requiere cerrar y reabrir la ROM.

Verificación local: las dieciséis variantes del shader FXAA/nitidez
compilaron con CafeGLSL para GX2. La calidad y el coste real necesitan
Wii U. Comparar Suave/Medio/Alto con nitidez baja. Para anisotropía,
probar primero 2× y luego 4× en una carrera de Mario Kart, observando
la pista distante y el audio. Revisar los menús y la transición de Banjo
para detectar cambios no deseados en 2D.

## Trucos

Desde la biblioteca, usa X → Opciones de la ROM → Trucos. Durante la
partida, usa HOME → Trucos. El panel permite descargar, seleccionar
códigos, activar los seleccionados y recordar la activación al iniciar.
Activar desde la biblioteca prepara la próxima sesión. Desactivar
detiene escrituras futuras. Los cambios ya hechos en la partida pueden
persistir hasta restaurar un estado anterior o reiniciar el juego.

La primera fuente es [Project64 y sus colaboradores](https://github.com/project64/project64/tree/1e78614f1621b683e39633068897a8f65b6473d8/Config/Cheats).
Sus archivos incluyen CRC1, CRC2 y región en el encabezado de cada
sección. RetroU64 usa un índice fijado a esa revisión, omite IDs
ambiguos y verifica el SHA-256 del archivo antes de conservarlo en
`sd:/retrou/config/n64/cheats/`. También puedes copiar un `.cht` de
Project64 en esa carpeta con el nombre de su sección, sin corchetes y con
un guion en lugar de dos puntos, por ejemplo `DCBC50D1-09FD1AA3-C-45.cht`.
La selección se restablece si cambia el contenido del archivo.
Para actualizar el índice, ejecutar `python tools/generate_n64_cheat_catalog.py <ZIP> <SHA> native/src/n64/cheat_catalog.hpp` con el ZIP de fuentes de esa revisión.

Se admiten escrituras GameShark de 8 y 16 bits (`80/81/A0/A1`) y
condiciones `D0–D3`. Una entrada con instrucciones fuera de ese
subconjunto se omite completa. Libretro Database queda como fuente
adicional para una ronda posterior.

### Validación en Wii U/Aroma

1. En GoldenEye USA, abre el panel desde X, descarga y verifica que se
   cargue la lista. Repite con una ROM sin entrada y comprueba su aviso.
2. Desde HOME, selecciona un truco observable, activa los trucos y
   vuelve al juego. Desactívalos desde HOME y comprueba el resultado.
3. Guarda la selección con «Activar automáticamente», sal y vuelve a
   abrir la misma ROM. Comprueba que otro juego conserva su propia
   selección y que los estados y el menú rápido siguen funcionando.

El usuario confirmó Mario Kart con activación manual y automática. GoldenEye
seguía atendiendo HOME, pero solo avanzó al cargar un estado, tras lo cual
el truco funcionó. Los logs registran dos restauraciones correctas y cuatro
cierres de ROM con resultado cero. La candidata
`native/build/n64-cheats-boot/` espera a la primera tarea gráfica para
empezar a escribir los códigos. El efecto de esa espera queda pendiente
de verificar desde el arranque de GoldenEye en Wii U.

En el siguiente intento GoldenEye arrancó, pero el truco tampoco se
aplicó tras restaurar el estado. La condición empleaba un contador de
diagnóstico sin llamadas en el motor integrado. La candidata
`native/build/n64-cheats-boot2/` usa el contador real de tareas
publicadas y toma su referencia al abrir cada ROM. Pendiente comprobar
arranque y efecto del código en Wii U. La configuración leída conservaba
munición infinita seleccionada y activación automática desmarcada.


### Vídeo y CRT — 2026-12-08

N64 ofrece «Por defecto» en Ajustes → Vídeo. Restaura FXAA Medio, nitidez Media, bilineal desactivado, anisotropía 2× y CRT desactivado. Conserva aspecto, escala y salida de pantalla. Las instalaciones nuevas usan esa calidad; las configuraciones existentes se conservan hasta restaurarlas. CRT está disponible en las siete apps, solo sobre el juego, con líneas de barrido y viñeta ligera. Se guarda por app en `config/<sistema>/screen.conf`. No cambia partidas ni aparece en el menú rápido.

Compilación de siete pares WUHB/RPX, suite host y 16 variantes de shader CRT verificadas localmente; los nuevos valores, CRT y anisotropía requieren prueba visual en Wii U.
