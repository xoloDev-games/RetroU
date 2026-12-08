# RetroU64: limpieza y build del set

Rama codex/retrocore64-integration, sin cambios en main. El motor antes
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

La aceptación física anterior a la limpieza es la referencia, no una prueba
del nuevo binario. No publicar ni integrar a main hasta terminar el plan.

## Verificación local — 2026-12-07

Build conjunto completo de siete pares WUHB/RPX; suite host previa y prueba
de migración completadas. Se conservaron 74 archivos de licencias, créditos
y procedencia. Se retiraron las copias locales y builds obsoletos del motor
anterior y 16 cabeceras de su UI sin uso; la notificación de guardado queda
declarada en saves.h, sin cambiar sus valores. No quedan símbolos ni rutas
de compilación del motor retirado. Los formatos de datos no se modificaron.
