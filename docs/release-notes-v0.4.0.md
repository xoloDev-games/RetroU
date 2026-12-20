# RetroU v0.4.0 — Atari multicore

Una sola aplicación RetroU Atari reúne Atari 2600, 5200 y 7800 con Stella 2014, a5200 y ProSystem. La categoría Todos/sistemas permite recorrer el catálogo y abrir una ROM selecciona su motor automáticamente; se cierra/desinicializa el anterior y solo hay un motor activo.

- Se conserva la instalación `wiiu/apps/RetroAtari2600U/` y los datos anteriores de 2600.
- Configuración, SRAM y estados nuevos separados por sistema/motor/ROM; los estados identifican el motor para impedir cargas cruzadas.
- Entrada analógica y teclado 5200, dos botones/switches 7800, perfiles y mapas por juego; diagramas nativos adecuados.
- Assets por sistema; Altirra 5200 OS libre integrada como alternativa de BIOS, con avisos de Avery Lee y compatibilidad sujeta al core. BIOS originales propias opcionales; no se distribuyen.
- Siete WUHB/RPX, fuentes correspondientes de nueve motores, avisos, C-BIOS MSX, manifiesto y SHA-256.

Descomprimir en la raíz de la SD combinando `wiiu/` y `retrou/` y conservando datos. ROMs sin comprimir: `retrou/roms/atari2600/` (.a26/.bin/.mvc), `atari5200/` (.a52/.bin), `atari7800/` (.a78/.bin). Extraer ZIP/7z. Guía completa incluida con rutas de BIOS.

El usuario confirmó AT-MC-1..8 y las pruebas N64 en Wii U WUHB/Aroma el 2026-12-03. RPX/Tiramisu se genera, pero sus pruebas físicas fueron descartadas y no se declaran aprobadas.

**Incidencia conocida N64-20:** los ajustes de aspecto y escalado N64 no se reflejan en el vídeo del motor. Por petición del usuario se publica esta versión antes de corregirlo; esa corrección quedará en una rama posterior y requerirá su propia prueba.

Dirigido/publicado por xoloDev-games, con asistencia de IA (OpenAI Codex). Aportaciones propias MIT; condiciones ajenas conservadas, incluidas GPL de Atari y restricciones no comerciales de Snes9x/FBNeo. Fuentes/licencias completas incluidas. No contiene juegos ni BIOS originales. Sin netplay ni nuevos sistemas SEGA.
