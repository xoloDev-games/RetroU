# Actualizador estable

La sección **Ajustes → SISTEMA** comprueba si hay una versión nueva de RetroU,
la descarga y la instala sobre la SD. Solo acepta releases **estables**: los
borradores y pre-releases se ignoran.

## Uso

1. Abre **Ajustes** con `Plus` y entra en **SISTEMA**.
2. `A` en «Buscar actualización». La consulta se hace al entrar en la sección;
   el arranque de la app no usa la red.
3. Si hay versión nueva, `A` arma la instalación y un segundo `A` la confirma.
   `B` cancela la confirmación.
4. `X` cancela una comprobación, descarga o instalación en curso.
5. Al terminar, cierra y vuelve a abrir la aplicación para usar la versión
   nueva.

La barra muestra bytes descargados y, durante la instalación, el archivo que se
está sustituyendo. La versión instalada se guarda por aplicación en
`sd:/retrou/config/installed-versions.conf`.

## Qué hace por debajo

- Consulta `releases/latest` del repositorio oficial y exige que el release no
  sea borrador ni pre-release.
- Solo acepta el ZIP `RetroU-<versión>.zip` descargado desde la URL oficial del
  proyecto y compara su SHA-256 con el que publica GitHub.
- Verifica el ZIP completo antes de escribir nada: rutas permitidas
  (`wiiu/apps/<App>/`, `licenses/`, `retrou/config/msx/system/`), sin enlaces
  simbólicos ni rutas que salgan de la SD, y CRC/tamaño por archivo.
- Instala con diario transaccional: cada archivo se escribe como `.retrou-new`,
  se renombra el original a `.retrou-old` y solo entonces se coloca el nuevo.
- Si se interrumpe, la próxima vez que se abra la aplicación se restaura el
  estado anterior desde `sd:/retrou/updates/transaction.conf`. El detalle queda
  en `sd:/retrou/logs/system/update.log`.
- Portadas, partidas, configuración y BIOS propios no se tocan. `icon.png`,
  `meta.xml` y `licenses/` solo se copian si faltan.

## Límites conocidos

- No se comprueba el espacio libre en la SD antes de descargar. El ZIP ronda
  140 MiB y la instalación necesita espacio temporal adicional.
- La aplicación que se está actualizando se sustituye en la SD mientras se
  ejecuta; el cambio se aplica al reabrirla. No hay relanzamiento automático.
- El diario se repara al arrancar la aplicación, no desde un servicio externo.
- Solo se actualizan las aplicaciones que ya existen en la SD; no se añaden
  aplicaciones nuevas.
