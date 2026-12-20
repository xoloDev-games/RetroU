# RetroU v0.6.0 · Nuevo motor de Nintendo 64

- RetroU64 reemplaza el motor anterior en la aplicación N64. Integra CPU y recompilador PowerPC derivados de Not64, gráficos GLideN64 con backend GX2 y audio AX para Wii U.
- Se conserva la biblioteca y el menú rápido de RetroU. La migración de datos anteriores crea un respaldo en `sd:/retrou/trash/`.
- La WUHB normal conserva el log de la interfaz en `sd:/retrou/logs/n64/retrou_rpx.log`. Los registros detallados del motor se reservan para diagnósticos de desarrollo.
- GoldenEye y Mario Kart 64 se probaron en Wii U con Aroma. El log confirmó HOME, operaciones de estado, cambio de ROM y cierre limpio. Los defectos gráficos heredados de Banjo-Kazooie y Mario Kart 64 siguen en seguimiento.

El ZIP incluye siete WUHB para Aroma, siete RPX para Tiramisu, C-BIOS libre para MSX, créditos y licencias. Descomprime en la raíz de la SD y combina `wiiu/` y `retrou/`; conserva tus partidas y BIOS propias. Las ROMs de N64 van en `sd:/retrou/roms/n64/` con extensiones `.z64`, `.n64` o `.v64`.

Las pruebas de escritorio pasaron. La regresión física de las otras seis apps de este conjunto está pendiente y los RPX se distribuyen sin validación física en esta versión.

[Guía de instalación y compilación](https://github.com/xoloDev-games/RetroU/blob/v0.6.0/docs/release.md) · [Créditos](https://github.com/xoloDev-games/RetroU/blob/v0.6.0/CREDITS.md) · [Licencias](https://github.com/xoloDev-games/RetroU/blob/v0.6.0/LICENSES.md)
