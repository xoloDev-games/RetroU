# RetroU64: limpieza y build del set

La integración se desarrolló en `codex/retrocore64-integration`. El motor antes
denominado RetroCore64 pasa a llamarse RetroU64. El anterior motor r64 se
retira del árbol de build; las licencias, créditos y procedencia se conservan.
Los nombres de logs históricos se mantienen solo como entradas del migrador.

El checkout activo de la rama vive en `C:/proyectos/RetroU`. Desde esa raíz,
`native/cores/retrou64` contiene las fuentes del motor. Ejecutar
`bash native/build-retrou.sh` en ese repositorio para compilar el set
con el toolchain WUT y los cores Libretro ya construidos. stage_apps prepara
NES, SNES, GBA, N64, MSX, FBNeo y Atari: siete WUHB y siete RPX.
El build CMake predeterminado también depende de stage_apps; stage_wuhb
permanece como comando manual histórico para las tres primeras apps. Los
prototipos antiguos y diagnósticos se mantienen solo como targets explícitos,
fuera de ALL; la compilación de producción genera las siete apps vigentes. La instalación
N64 conserva wiiu/apps/RetroN64U para actualizar sin duplicar la app; su nombre
visible es RetroU64. Sin cambios a ROMs, formatos o rutas de partidas.

## Pendientes de Wii U WUHB/Aroma

- RTU64-CLEAN: abrir RetroU64, jugar, HOME, estados de GoldenEye y Banjo,
  vibración, sonido y cierre/reapertura de ROM. La caché gráfica puede
  regenerarse al cambiar los identificadores internos.
- RTU64-SET: arrancar las otras seis apps y comprobar biblioteca, controles,
  partida, HOME y salida. Validar los nuevos logs por app.
- Mantener el seguimiento separado de 240p Test Suite y los demás casos de
  PENDIENTES.md. RPX se compila; REL-4 permanece descartado.

El usuario autorizó la liberación v0.6.0 tras probar la WUHB normal de
N64. La regresión RTU64-SET sigue registrada como pendiente.

## Candidata de estabilización — 2026-12-08

La WUHB de RetroU64 de este set es la misma que pasó la partida prolongada
con GoldenEye y Mario Kart 64. La evidencia de HOME, estados y cierre se
registra en [RC64-F11](vr4300-precision.md#rc64-f11--wuhb-normal).
La regresión RTU64-SET se concentra en las seis apps restantes, con
WUHB en Aroma. En cada una, abrir una ROM, comprobar imagen, audio y
mando, abrir HOME, volver a la biblioteca y cerrar la aplicación.
Usar un cartucho conocido en MSX con la configuración instalada y un
romset ya validado en FBNeo. Los RPX forman parte del set local.
El ZIP `native/build/RetroU-estabilizacion-Aroma.zip` se verificó por
SHA-256 contra los 14 binarios compilados y conserva exactamente la WUHB
probada de N64. La suite local `native/tests/run-host-tests.cmd` pasó.

## Verificación local — 2026-12-07

Build conjunto completo de siete pares WUHB/RPX; suite host previa y prueba
de migración completadas. Se conservaron 74 archivos de licencias, créditos
y procedencia. Se retiraron las copias locales y builds obsoletos del motor
anterior y 16 cabeceras de su UI sin uso; la notificación de guardado queda
declarada en saves.h, sin cambiar sus valores. No quedan símbolos ni rutas
de compilación del motor retirado. Los formatos de datos no se modificaron.
