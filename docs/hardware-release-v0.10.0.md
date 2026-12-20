# Validación v0.10.0

Entorno de las pruebas del usuario: Wii U física con WUHB/Aroma. RPX/Tiramisu
se compila y se incluye, pero su prueba física sigue descartada (REL-4).

## Confirmado por el usuario en v0.9.0

| ID | Resultado | Fecha |
|---|---|---|
| RST-1 | «Reiniciar» en las seis apps Libretro | 2026-12-16 |
| RST-2 | «Reiniciar» en RetroU64 | 2026-12-16 |
| REG-RST | Regresión del menú rápido en las siete apps | 2026-12-16 |
| UPDATE-STABLE | Sección Ajustes → SISTEMA y resto de la app | 2026-12-16 |
| GBA-GB-1 | GB, GBC y filtro de plataformas | 2026-12-17 |
| GBA-SAVE-1 | La SRAM de GBA persiste tras cerrar y reabrir | 2026-12-17 |
| GBA-PERF-1 | Perfil de rendimiento de 20 minutos (Banjo-Pilot) | 2026-12-17 |

## Fallo del actualizador de v0.9.0 — 2026-12-17

El usuario intentó actualizar desde la consola. `retrou/logs/system/update.log`:

```text
instalacion_fallida Timeout was reached HTTP=200
actualizacion_restaurada
instalacion_fallida ZIP corrupto o sin espacio en la SD
```

Diagnóstico local reproducible con el ZIP real v0.9.0:

- `CURLOPT_TIMEOUT` de 900 s cortó la descarga de ~138 MiB.
- `extract()` trataba como error un `Z_BUF_ERROR` sin entrada cuando
  `inflate` llenaba la salida de 32 KiB al consumir la entrada en la misma
  llamada (primer archivo `RetroNESU.wuhb`). No era falta de espacio.
- Tras corregir el bucle, `install()` desde el ZIP real completa sus 87
  archivos en el arnés host.
- También se corrigió que cancelar la copia de un archivo individual no se
  detectaba si el archivo cabía en un único bloque.

## v0.10.0 — pendiente de confirmación en Wii U

Cambios compilados (siete apps) y suite host completa en verde, con pruebas
nuevas para el caso límite deflate, assets individuales, `installFile`,
`applyApps` y selección de apps.

| ID | Cambio | Estado |
|---|---|---|
| VOL-1 | Volumen del juego hasta 180 % con saturación y aviso | 🔧 pendiente Wii U |
| VER-UI | Versión `v0.10.0` en la esquina inferior derecha de Ajustes | 🔧 pendiente Wii U |
| ROM-NORM-1 | Búsqueda sin tildes/signos, alias de metadata y preferencia regional | 🔧 pendiente Wii U |
| CTRL-ORDER-1 | X confirma orden parcial, B cancela y restaura | 🔧 pendiente Wii U |
| CTRL-IMG-1 | Ilustraciones de mandos en las tarjetas de Controles | 🔧 pendiente Wii U |
| UPDATE-PKG-1 | Extracción ZIP y timeout corregidos | 🔧 pendiente Wii U |
| UPDATE-ASSETS-1 | Assets WUHB/RPX individuales, menú de actualización y selector de apps | 🔧 pendiente Wii U |
| UPDATE-UPGRADE | Copia manual de v0.10.0 desde v0.9.0; después red | 🔧 pendiente usuario |

El paquete de prueba previo `v0.10.0-test.1` se generó en local con los 14
archivos individuales y los hashes coinciden con el ZIP.
