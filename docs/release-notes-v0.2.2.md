# RetroU v0.2.2 — MSX, FBNeo y mejoras de las seis apps

Release de xoloDev-games que integra en main toda la ampliación MSX/FBNeo y las correcciones posteriores a v0.2.0. Desarrollado con asistencia de IA (OpenAI Codex), dirigido y probado por el mantenedor.

## Aplicaciones y novedades

- Seis apps independientes: NES, SNES, GBA, N64, MSX y FBNeo; cada una con WUHB para Aroma y RPX para Homebrew Launcher/Tiramisu.
- MSX con blueMSX: MSX1/2/2+/turboR según BIOS y contenido, presets, teclado virtual y opciones por juego. C-BIOS libre integrada para cartuchos compatibles.
- FBNeo: Neo Geo AES/MVS y CD/CDZ, Pocket/Color y CPS-1/2/3; categorías Todos/Neo Geo/Pocket/CPS y ROMs separadas por familia.
- Ajustes por ROM, controles del menú rápido alineados con los principales y macros Puño ×3/Patada ×3 asignables en FBNeo.
- Vibración N64 por jugador y por ROM, incluidos pulsos breves como los de Resident Evil 2.
- Splash centrados, ilustraciones MSX/FBNeo, carga de carátulas en segundo plano y navegación más fluida.

## Correcciones

- Descargas de portadas, fondos e información sin bloquear la interfaz; conservación de recursos existentes ante fallos.
- Comprobación y descarga automática/manual de BIOS en MSX/FBNeo, con hashes, cancelación, respaldos y diagnóstico.
- Clasificación FBNeo por carpeta, identificación de Pocket ZIP y mensajes de archivos/romsets incompletos con retorno a biblioteca.
- Colores FBNeo y cambio entre Neo Geo/Pocket/CPS sin corrupción de texturas; ajustes de audio CPS-3/FBNeo.
- Guardado de opciones por ROM, controles durante pausa y persistencia de asignaciones.
- N64 conserva el menú al guardar/cargar; las seis apps muestran confirmación temporal por ranura y errores reales de estados.

## Instalación y contenido

Descargar **RetroU-v0.2.2.zip**, descomprimir y copiar su contenido directamente a la raíz de la SD, combinando carpetas. Quedan `wiiu/apps/` y `retrou/`. Conservar configuración, ROMs y partidas existentes.

ROMs: `sd:/retrou/roms/nes/`, `snes/`, `gba/`, `n64/`, `msx/`, `neogeo/`, `pocket/` y `cps/`. Las subcarpetas por familia FBNeo son organizativas; los juegos directamente en sus raíces siguen admitidos. MSX requiere extraer ZIP/7z; Pocket/CPS necesitan romsets compatibles con esta revisión FBNeo. Ver la tabla completa de extensiones y BIOS en [la guía de uso](https://github.com/xoloDev-games/RetroU/blob/v0.2.2/docs/expansion-usage.md).

C-BIOS 0.23 libre ya está en `retrou/config/msx/system/Machines/` y `Databases/`. Para funciones no cubiertas por C-BIOS se recomiendan BIOS propias compatibles; las definiciones apuntan normalmente a `Machines/Shared Roms/`. BIOS FBNeo: `retrou/config/fbneo/system/fbneo/`. No se incluyen juegos ni BIOS originales de fabricantes en los archivos del release.

Se adjuntan ZIP de fuentes correspondientes, licencias/créditos, manifiesto de compilación y SHA256SUMS. Las aportaciones propias son MIT; los motores conservan sus licencias y restricciones, incluidas las de Snes9x y FBNeo. No se solicitan donaciones desde el proyecto.

## Validación y pendiente

El usuario confirmó la ronda y los estados en Wii U física con WUHB/Aroma. Los seis RPX están compilados e incluidos, pero **REL-4: validación de esta ronda en RPX/Tiramisu sigue pendiente**. Nueve suites host verificadas; no sustituyen las pruebas físicas. Ver [registro de validación](https://github.com/xoloDev-games/RetroU/blob/v0.2.2/docs/hardware-release-v0.2.2.md).

Netplay, PS1, SEGA, Saturn y Dreamcast no están incluidos.
