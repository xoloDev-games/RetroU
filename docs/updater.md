# Actualizador estable

La sección **Ajustes → SISTEMA** comprueba si hay una versión nueva de RetroU,
la descarga y la instala sobre la SD. Solo acepta releases **estables**: los
borradores y pre-releases se ignoran.

## Uso

1. Abre **Ajustes** con `Plus` y entra en **SISTEMA**. La consulta se hace al
   entrar en la sección; el arranque de la app no usa la red.
2. Si hay versión nueva, el panel ofrece:
   - **Actualizar todo · paquete ZIP completo**: un solo archivo
     `RetroU-<versión>.zip`.
   - **Actualizar todo · archivo por archivo**: descarga solo los WUHB/RPX de
     las aplicaciones instaladas, con el formato que ya tenga cada una.
   - **Elegir aplicaciones…**: lista las siete apps con casilla `[ ]`/`[X]`.
     `A` marca o desmarca, `X` instala las marcadas y `B` vuelve. Sirve también
     para una app que no esté instalada: se instala como WUHB (Aroma).
   - **Buscar actualización**.
3. Arriba/abajo elige una opción y `A` acepta. Las dos opciones de instalación
   piden una segunda `A` para confirmar; `B` cancela la confirmación.
4. `X` cancela una comprobación, descarga o instalación en curso.
5. Al terminar, cierra y vuelve a abrir la aplicación.

La barra muestra bytes descargados. La versión instalada se guarda por
aplicación en `sd:/retrou/config/installed-versions.conf`.

## Archivos del release

Cada release publica, además del paquete completo:

```text
RetroU-<versión>.zip          ZIP completo (wiiu/, retrou/, licencias…)
RetroU-<versión>-sources.zip  fuentes correspondientes
RetroNESU.wuhb / RetroNESU.rpx
RetroSNESU.wuhb / RetroSNESU.rpx
… una pareja WUHB/RPX por aplicación (siete apps)
SHA256SUMS.txt / build-manifest.json
```

El actualizador exige que cada asset venga de la URL oficial del mismo release
y que su tamaño y SHA-256 coincidan con los que publica GitHub.

## Qué hace por debajo

- Verifica el SHA-256 completo antes de escribir nada. En el modo ZIP valida
  además estructura, rutas permitidas (`wiiu/apps/<App>/`, `licenses/`,
  `retrou/config/msx/system/`), ausencia de enlaces o rutas fuera de la SD y
  CRC/tamaño de cada archivo.
- Instala con diario transaccional: cada archivo se escribe como `.retrou-new`,
  se renombra el original a `.retrou-old` y solo entonces se coloca el nuevo.
  El modo archivo por archivo usa el mismo diario (una entrada por app).
- Si se interrumpe, al abrir la aplicación se restaura el estado anterior desde
  `sd:/retrou/updates/transaction.conf`. El detalle queda en
  `sd:/retrou/logs/system/update.log`.
- La descarga no tiene límite de tiempo total; solo se corta si la velocidad
  sostenida baja de 1 KiB/s durante 30 s. El ZIP ronda 140 MiB.
- Portadas, partidas, configuración y BIOS propios no se tocan. `icon.png`,
  `meta.xml` y `licenses/` solo se copian al instalar desde el ZIP y si faltan.

## Límites conocidos

- La aplicación desde la que se ejecuta el actualizador no puede reemplazar su
  propio archivo: Aroma lo mantiene en uso. Desde v0.10.1 se omite (en el
  selector aparece «en uso, se omite») y se actualiza el resto; para
  actualizarla, abre SISTEMA desde otra aplicación ya actualizada o copia su
  WUHB a mano.
- v0.10.0 todavía intentaba actualizar la app en uso y fallaba con «No se pudo
  reemplazar aplicación». Para pasar de v0.10.0 a v0.10.1, en «Elegir
  aplicaciones…» desmarca la app actual, instala las demás y luego actualiza
  esa desde otra.
- No se comprueba el espacio libre en la SD antes de descargar.
- La aplicación se sustituye en la SD mientras se ejecuta; el cambio se aplica
  al reabrirla. No hay relanzamiento automático.
- El diario se repara al arrancar la aplicación, no desde un servicio externo.
- El modo archivo por archivo no copia `icon.png`, `meta.xml` ni `licenses/`:
  para una app no instalada solo crea su WUHB (el WUHB lleva icono propio).
  Si se quiere el paquete con todos los archivos opcionales, usar el ZIP.
- **v0.9.0 no puede actualizarse por red a v0.10.0**: el actualizador que lleva
  incluye dos defectos corregidos en v0.10.0 (límite total de 15 minutos y un
  falso «ZIP corrupto» al extraer). Para pasar a v0.10.0 hay que copiar una vez
  el ZIP (o los WUHB/RPX individuales) a la SD; a partir de v0.10.0 el
  actualizador ya funciona por red.
