# RetroU v0.10.1

Corrección del actualizador: **la aplicación desde la que se actualiza no puede
reemplazar su propio archivo** porque Aroma lo mantiene en uso. En v0.10.0 ese
intento terminaba con «No se pudo reemplazar aplicación; se restaurará el
respaldo» y detenía la instalación (todos los demás archivos ya instalados
quedaban bien). Ahora:

- La aplicación en uso se omite, tanto al actualizar todo con el ZIP como
  archivo por archivo o al elegir aplicaciones; el resto se instala y se avisa
  en pantalla («La app en uso no se actualizó: hazlo desde otra app.»).
- En «Elegir aplicaciones…» su fila aparece marcada como «en uso, se omite» y
  no se preselecciona.
- Para actualizar esa aplicación, abre el actualizador desde otra aplicación
  que ya tenga v0.10.1 y actualiza todo (archivo por archivo o ZIP): la actual
  se omite y la otra se actualiza. También se puede copiar su WUHB a mano.
- El diario registra `app_en_uso_omitida`.

**Cómo pasar de v0.10.0 a v0.10.1:** el v0.10.0 que tienes aún no sabe omitirse
a sí mismo. Ejecuta el actualizador desde RetroU GBA v0.10.0 → «Elegir
aplicaciones…», **desmarca RetroU GBA** y pulsa `X` para instalar las demás.
Luego abre otra app ya en v0.10.1 → SISTEMA → «Actualizar todo · archivo por
archivo»: se omitirá la app actual y se actualizará RetroU GBA.

Incluye todo lo de v0.10.0: volumen del juego hasta 180 %, versión visible,
búsqueda sin tildes ni signos, orden de mandos con X/B, ilustraciones por tipo
de mando y actualizador con ZIP o archivos individuales. Confirmado en Wii U:
la comprobación de versión más reciente y la instalación archivo por archivo
de las demás apps. Pendiente de confirmar en consola: esta corrección y el
resto de novedades de v0.10.x.

Extraer `RetroU-v0.10.1.zip` sobre la raíz de la SD conservando los datos.
RPX se incluye para Tiramisu; su prueba física sigue descartada (REL-4).
