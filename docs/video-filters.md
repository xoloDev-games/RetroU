# Filtros de vídeo

## N64 — disponible en v0.7.0

Ajustes generales → Vídeo. Salida interna fija a 720p. «Por defecto» restaura FXAA Medio, nitidez Media, bilineal desactivado, anisotropía 2× y CRT desactivado. No modifica aspecto, escala ni salida de pantalla. Las configuraciones guardadas previamente se respetan hasta restaurarlas. La calidad N64 está en `sd:/retrou/config/n64/picture.conf` y CRT en `screen.conf` de esa misma carpeta.

## NES, SNES, GBA y FBNeo — disponible en v0.8.0

En Ajustes generales → Vídeo:

- Escalado: Nítido (vecino más cercano) o Bilineal.
- Nitidez: Desactivada/Baja/Media/Alta.
- Antialiasing FXAA: opcional; suaviza contornos, incluido el pixel art y el texto del juego.
- Filtro CRT: líneas de barrido y sombreado ligero en los bordes.
- Por defecto: Nítido, nitidez desactivada, FXAA desactivado y CRT desactivado. Conserva aspecto, escala y salida.

Se guarda en `sd:/retrou/config/<sistema>/screen.conf`, claves `sampling` (0 Nítido, 1 Bilineal), `sharpness` (0–3), `fxaa` (0/1), `crt` (0/1). El cambio se ve en la siguiente imagen del juego. FXAA usa muestreo lineal para su búsqueda de bordes aun si se eligió Nítido.

Los efectos no modifican la resolución emulada, las partidas ni el estado del core. Se aplican solo a la textura del juego; portadas, biblioteca y menús conservan su aspecto. No se ofrecen en el menú rápido. MSX y Atari conservan únicamente CRT y su restauración en esta ronda.

## Pruebas WUHB/Aroma

1. En cada app de la ronda, elegir una configuración de aspecto, escala y salida distinta. Cambiar todos los filtros y activar «Por defecto». Verificar los valores de arriba y que los tres ajustes de presentación no cambiaron.
2. Probar Nítido/Bilineal en texto y diagonales, y cada intensidad de nitidez. Comparar FXAA encendido/apagado con menús y gráficos del juego. Verificar que el menú RetroU no se suaviza ni tiene líneas CRT.
3. Combinar FXAA, nitidez Alta y CRT; comprobar rendimiento, sonido, HOME y cierre/reapertura de ROM. La suavidad perceptible y su coste deben medirse en Wii U.
4. Cerrar la app y reabrirla para comprobar persistencia independiente por sistema. Revisar mapas, favoritos, SRAM y estados existentes.
5. En MSX y Atari, comprobar CRT y que no aparecieron los otros filtros. En N64, comprobar que su ruta de presentación y los trucos permanecen operativos.

Compilación de siete pares WUHB/RPX y shader verificados localmente. Suite host previa de v0.7.0 completada sin errores. El usuario confirmó el funcionamiento de los filtros el 2026-12-08.

## Próxima fase

Actualizaciones automáticas desde releases estables de GitHub; excluir pre-releases y borradores. No implementado en esta ronda.

El paquete local `dist/RetroU-video-filters-test.zip` contiene las cuatro WUHB de esta tanda y esta guía. Extraer sobre la raíz de una SD que ya tenga RetroU instalado. La publicación v0.8.0 incluye esta ampliación.
