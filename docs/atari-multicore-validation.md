# Atari multicore — pruebas WUHB/Aroma confirmadas

El usuario confirmó AT-MC-1..8 y las pruebas N64 en Wii U WUHB/Aroma el 2026-12-03. La nueva incidencia N64-20 de aspecto/escalado se corrige después del release, por instrucción expresa. No se solicitan RPX/Tiramisu ni se opera Cemu.

| ID | Pasos | Resultado esperado |
|---|---|---|
| AT-MC-1 | Instalar el paquete combinando carpetas; abrir RetroU Atari. | Una sola app Atari, splash centrado y tres motores incluidos; las otras seis apps y C-BIOS siguen disponibles. |
| AT-MC-2 | Copiar ROMs propias en atari2600/atari5200/atari7800, probar mayúsculas/subcarpetas y Todos/categorías, tres vistas, letras/páginas y touch. | Conteos correctos; formatos ajenos, ZIP, BIOS y cabeceras cruzadas se omiten. Un BIN sin cabecera sigue dependiendo de su carpeta. |
| AT-MC-3 | Abrir/cerrar en secuencia 2600→5200→7800→2600 y al revés, repitiendo diez cambios; probar dos ROMs del mismo sistema y una ROM inválida. | Cambia core sin cerrar app, un motor activo, no hay imagen corrupta, bloqueo ni audio residual; el error permite volver a biblioteca y abrir una válida. |
| AT-MC-4 | Dos mandos, orden/reconexión/remapeo/perfiles en cada sistema; analógico, disparos, Start/Pausa y teclado 5200; dos disparos/switches 7800; paleta/teclado 2600 de la ronda previa. | Acciones y diagramas correctos, límites P1 del core 5200 documentados; mapas por core/ROM persistentes y sin input del menú al juego. |
| AT-MC-5 | Cargar datos y estados 2600 anteriores; guardar/cargar cuatro ranuras en los nuevos sistemas, abrir Ajustes durante la partida antes de guardar/salir, cambiar de core y volver. Usar nombres iguales en sistemas distintos. | 2600 conserva su progreso; nuevos datos separados por sistema/motor/ruta; miniaturas/toasts correctos; rechaza estados de otro motor sin bloquearse. |
| AT-MC-6 | 5200 sin BIOS propia con opción heredada, luego BIOS propia y cambio explícito interna/original; reiniciar para aplicar. Probar 7800 sin BIOS y con BIOS propia regional. | Altirra interna arranca cartuchos compatibles, propia opcional en ruta exacta; error claro si se exige una BIOS ausente. No hay BIOS propietarias en ZIP. |
| AT-MC-7 | Descargas automáticas/manuales de portadas/fondos/info en Todos y categorías; navegar rápido, detener/reintentar. | Recursos del sistema correcto, UI responde, conserva cachés 2600 y archivos existentes si falla. Ausencias de catálogo se reportan como fallos. |
| AT-MC-8 | HOME/pausa, ajustes, estados, biblioteca, menú Wii U y Cerrar aplicación tras varios cambios; probar NTSC/PAL y unos 30 minutos de audio. Abrir una ROM y estados en NES/SNES/GBA/N64/MSX/FBNeo. | Pausa/input aislados, salida estable, imagen/audio sin degradación y sin regresiones en las otras apps. |

Adjuntar ROM/región, mando, BIOS elegida, duración y acción exacta si falla; conservar `retrou/retrou_atari2600.log`, `retrou/retrou_atari.log` y el log de UI antes de abrir otra sesión. No retirar la SD para provocar errores. Las comprobaciones host de formatos/estados y el enlace de tres cores no acreditan ejecución física.
