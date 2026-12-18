# Validación v0.10.1

Entorno de las pruebas del usuario: Wii U física con WUHB/Aroma. RPX/Tiramisu
se compila y se incluye, pero su prueba física sigue descartada (REL-4).

## Confirmado en v0.10.0 — 2026-12-17

El usuario probó el actualizador de v0.10.0 desde RetroU GBA:

- «Buscar actualización» detectó que estaba en la versión más reciente.
- «Actualizar todo / Elegir aplicaciones» descargó e instaló archivo por
  archivo las demás apps (NES, SNES, MSX, N64, FBNeo y Atari; WUHB y RPX).
  `installed-versions.conf` las registra en v0.10.0.
- Banjo-Pilot se jugó sin problemas; perfil GBA: `run_avg` 7,05 ms, p95 de
  `run_max` 25,2 ms en 201 ventanas. `core-options.conf` tiene
  `mgba_idle_optimization = Detect and Remove`.

## Incidencia UPDATE-SELF-1 — 2026-12-17

Log `retrou/logs/system/update.log`:

```text
actualizacion_restaurada
instalacion_fallida No se pudo reemplazar aplicacion; se restaurara el respaldo
```

Ocurrió dos veces al intentar actualizar RetroU GBA desde RetroU GBA. El
`std::rename` del WUHB en ejecución falla porque Aroma lo mantiene en uso.
No es un fallo de los assets individuales ni de la descarga.

Corrección v0.10.1: `Service::apply` y `Service::applyApps` omiten la app en
uso (comparando con `app_`) y actualizan el resto; la UI la marca «en uso, se
omite», no la preselecciona y lo explica al terminar. Pruebas host nuevas:
ZIP que omite la app en uso y actualiza otra; solo-app-en-uso da error claro;
`applyApps` omite la app en uso; el resto de la suite sigue en verde.
Compiladas las siete apps; pendiente de confirmación Wii U.

## Pendientes en Wii U

| ID | Estado |
|---|---|
| VOL-1, VER-UI, ROM-NORM-1, CTRL-ORDER-1, CTRL-IMG-1 | 🔧 sin confirmación del usuario |
| UPDATE-PKG-1, UPDATE-ASSETS-1 | 🔧 descarga e instalación archivo por archivo confirmadas para otras apps; flujo ZIP de punta a punta sin registrar en consola |
| UPDATE-SELF-1 | 🔧 corregido en v0.10.1; pendiente de probar en Wii U |
