# Validación de RetroU v0.4.0

El usuario confirma todas las pruebas Atari multicore y N64 OK el 2026-12-03, en continuidad con Wii U WUHB/Aroma. Los 14 binarios del release coinciden por SHA-256 con el paquete v0.4.0-atari.1 aprobado; actualizar documentación/paquete no recompila ni cambia esos ejecutables.

| IDs | Resultado |
|---|---|
| AT-MC-1..8 | OK del usuario: instalación, catálogo, cambio de core, mandos, datos/estados, BIOS, assets y regresiones |
| N64-18 / NAV-14 y pruebas N64 previas | OK del usuario; conservan su alcance, sin certificar la nueva incidencia de vídeo |
| N64-20 | Nueva incidencia de aspecto/escalado; corrección autorizada solo después de publicar v0.4.0 |
| REL-4 | Descartado por el usuario; RPX incluido sin prueba física ni nuevo pendiente por ese formato |

Diez suites host y build de siete pares WUHB/RPX previamente verificados; fuentes, licencias, C-BIOS y archivos ZIP/hashes se comprueban de nuevo al liberar. Suite detallada: atari-multicore-validation.md. No se inventan juegos, duraciones ni métricas del reporte genérico del usuario.
