# Validación v0.9.0

Entorno de las pruebas del usuario: Wii U física con WUHB/Aroma. RPX/Tiramisu
se compila y se incluye, pero su prueba física sigue descartada (REL-4).

## Confirmado por el usuario

| ID | Resultado | Fecha |
|---|---|---|
| RST-1 | «Reiniciar» en las seis apps Libretro | 2026-12-16 |
| RST-2 | «Reiniciar» en RetroU64 | 2026-12-16 |
| REG-RST | Regresión del menú rápido en las siete apps | 2026-12-16 |
| UPDATE-STABLE | Sección Ajustes → SISTEMA y resto de la app | 2026-12-16 |
| GBA-GB-1 | GB, GBC y filtro de plataformas | 2026-12-17 |
| GBA-SAVE-1 | La SRAM de GBA persiste tras cerrar y reabrir | 2026-12-17 |
| GBA-PERF-1 | Perfil de rendimiento de 20 minutos (Banjo-Pilot) | 2026-12-17 |

## Perfil de GBA

Medido en consola con test.4, 20 minutos de Banjo-Pilot:

- `run_avg` 9,50 ms; p95 de `run_max` 25,4 ms; un pico de 433 ms al arrancar.
- Subida de frame ≤2,7 ms y presentación ≤7,0 ms en 243 ventanas.
- Callback de audio 1,4 ms de media; `audio_drops` 0; cola máxima 101 ms.
- 25 fotogramas de 25–27 ms en 244 ventanas, atribuidos a la emulación.

## Cambios de esta versión medidos solo en local

`mgba_idle_optimization` por defecto en «Detect and Remove», vídeo bilineal por
defecto en instalaciones nuevas y estado de la cola de audio para todos los
motores. Compilado y con la suite host completa en verde; su efecto en consola
se valora en la próxima sesión.

## Pendiente

- Instalación real del actualizador: se prueba con esta publicación.
- RPX en Tiramisu: descartado por decisión del usuario.
