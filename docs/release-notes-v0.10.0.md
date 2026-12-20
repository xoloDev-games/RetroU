# RetroU v0.10.0

- **Volumen del juego hasta 180 %.** «Sonido del juego» sube de 10 en 10 hasta
  180 %. Por encima del 100 % se avisa en pantalla de que puede recortar; el
  escalado satura a 16 bits con signo en lugar de desbordar. El volumen del
  menú sigue limitado al 100 %.
- **Versión visible.** Ajustes muestra `v0.10.0` en la esquina inferior derecha.
- **Búsqueda y títulos.** La biblioteca busca sin mayúsculas, tildes ni signos
  en todas las apps (`pokemon` encuentra «Pokémon», `mario kart` encuentra
  «Mario-Kart»). Los alias de metadata (año/desarrollador) se aplican a todos
  los sistemas y la coincidencia de portadas prefiere la región del título
  (España, Francia, Alemania, Italia… y catálogos con «(USA, Europe)»).
- **Orden de mandos.** En «Cambiar orden», `X` confirma el orden actual aunque
  falten puertos por asignar y `B` cancela y restaura el orden original.
- **Ilustraciones por tipo de mando.** Las tarjetas de Controles muestran el
  mando real: GamePad, Wii U Pro, Classic, Wii Remote o Wii Remote + Nunchuk.
- **Actualizador.**
  - Corregido el falso «ZIP corrupto» al extraer (un bloque deflate que llena
    la salida al agotar la entrada) y eliminado el límite total de 15 minutos
    de descarga.
  - El release publica, junto al ZIP completo, los **14 WUHB/RPX
    individuales**. SISTEMA permite actualizar todo con el ZIP, actualizar todo
    archivo por archivo (solo los formatos instalados) o elegir aplicaciones de
    una lista, incluidas las que no estén instaladas (como WUHB para Aroma).
  - Cada asset individual se valida contra su SHA-256, tamaño y URL oficial;
    la instalación individual usa el mismo diario transaccional y recuperación.

**Importante desde v0.9.0:** el actualizador que lleva v0.9.0 es anterior a
estas correcciones y no puede actualizarse a sí mismo por red. Para pasar a
v0.10.0 hay que copiar una vez el paquete a la SD (ZIP completo o los WUHB
individuales). A partir de v0.10.0 el actualizador funciona por red.

Validación: compiladas las siete apps y suite host completa en verde, con
pruebas nuevas del caso límite de extracción, los assets individuales,
`installFile`, `applyApps` y la selección de apps. La prueba en Wii U de
v0.10.0 queda pendiente de confirmación del usuario; lo confirmado de v0.9.0 se
detalla en `docs/hardware-release-v0.10.0.md`.

Extraer `RetroU-v0.10.0.zip` sobre la raíz de la SD conservando los datos.
RPX se incluye para Tiramisu; su prueba física sigue descartada (REL-4).
