# RC64-F05 — Integración de RetroCore64

RetroN64U conserva el frontend y las rutas de datos de RetroU. El motor se compila desde `native/cores/retrocore64` y se enlaza estáticamente. La copia está fijada a `22479474ad05d4d52031a2156fc1a677b6a8ed0b`. Los archivos `REVISION` y `UPSTREAM.md` registran su procedencia. La app usa `sd:/retrou/roms/n64/` y `sd:/retrou/n64/`; el log del motor permanece en `sd:/retrou/n64/retrou_n64.log`.

El build anterior clonaba Our64 y aplicaba `our64-retrou.patch`. La rama sustituye ese camino, su Makefile y su antigua prueba de enlace. RetroCore64 incorpora fuentes adaptadas de Not64, GLideN64/GX2 y los servicios Wii U, con los avisos correspondientes. Sus tres scripts locales siguen generando las variantes de AX, vídeo y GLideN64 a partir de esas fuentes. El empaquetador recoge el SDK CafeGLSL y el motor desde los archivos versionados de RetroU.

## Compilar solo N64

```sh
bash native/build-retrou-n64.sh
```

Este comando usa devkitPro, WUT, portlibs y Python con Pillow, configura `native/build-n64` y prepara los dos archivos en `dist/wiiu/apps/RetroN64U/`. Con Python de Windows se puede pasar `-DPython3_EXECUTABLE=/c/.../python.exe`. El build conjunto mantiene `stage_apps` y su salida habitual de `native/build`.

## Verificación

Release compiló desde un árbol de trabajo limpio de dependencias, sin carpeta `.cores` y con las variables de Our64 apuntando a ubicaciones inexistentes. Se cotejaron 186 comandos de compilación, el enlace estático de RetroCore64, los 162 miembros del archivo del motor, las importaciones Wii U del RPX y el RPX incluido byte por byte en la WUHB.

La segunda compilación, sobre el mismo directorio, también terminó y produjo los mismos hashes. En MSYS2 con Unix Makefiles, CMake rastrea dependencias sin los depfiles con rutas de unidad que genera devkitPPC. La suite host `runtime_transition_test.cpp` pasó.

| Archivo | Bytes | SHA-256 |
|---|---:|---|
| `RetroN64U.wuhb` | 9091992 | `ca56d2344eaeca68651bfcd36357f54030eb24e9d4b930fc5407d018ce9e34a4` |
| `RetroN64U.rpx` | 6652258 | `a9938a7999534db91509139f9a2793afedc73ab7475556aafdccb9d375d60795` |

La validación previa de RetroCore64 independiente cubrió Banjo-Kazooie, GoldenEye, audio, mandos, Rumble y guardados en Zelda. La WUHB integrada requiere su propia prueba en Aroma. Comprobar biblioteca, apertura de Banjo, HOME, guardado y carga de un estado de prueba, salida a biblioteca y apertura de otra ROM. El caso de pantalla negra de 240p Test Suite mantiene su seguimiento separado.
