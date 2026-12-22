# Contexto activo

## Tarea actual
- `memory-bank/`, `scripts/gen-deps.py`/`gen-deps.sh` y reglas permanentes en
  `AGENTS.md` integrados; `.context/deps.json` generado y en `.gitignore`.
- Quedan cambios de la ronda anterior sin commitear (ya compilados en las seis
  apps Libretro/Atari, pendientes de staging/docs/validación):
  - usuario compartido persistente entre apps (`config/netplay-user.conf`),
  - corrección de cierre en Cemu al unirse a sala inexistente (evitar
    `getsockopt(SO_ERROR)` en WUT/Cemu; timeout de 5 s),
  - orden del menú rápido (Invitar segundo; Cerrar sala/Salir/Cerrar app al
    final; Trucos después de Ajustes) y limpieza del toast al iniciar ROM.

## Decisiones técnicas recientes
- Protocolo netplay v4: username local, host inicia en solo y guest entra en
  caliente, Invitar en menús de host/guest, máximo 2 jugadores real.
- El username se guarda en `sd:/retrou/config/netplay-user.conf` y se comparte
  entre todas las apps; `netplay.conf` conserva el valor por app como respaldo.
- En WUT/Cemu no se llama `getsockopt(SO_ERROR)` (Cemu hace assert si es != 0);
  el guest usa `getpeername` y el timeout de sesión de 5 s.
- El menú rápido se construye con `CoreMenuItem` dinámico; no usar índices fijos.
- Trucos Libretro (NES/SNES/GBA/GB/GBC/MSX) usan `retro_cheat_set/reset` del
  core; FBNeo y Atari indican «Trucos no disponibles».
- `.context/deps.json` se regenera con tree-sitter y se ignora en git.

## Archivos en progreso
- `memory-bank/*.md` (nuevo)
- `scripts/gen-deps.py`, `scripts/gen-deps.sh` (nuevo)
- `AGENTS.md`, `.gitignore`
- Cambios sin commitear de la ronda anterior:
  `native/src/gx2/gx2_core_test_main.cpp`, `native/src/netplay.cpp`,
  `native/tests/netplay_session_test.cpp`

## Siguientes pasos
- Regenerar `.context/deps.json` tras cualquier cambio de imports/firmas.
- Verificar compilación/staging de las seis apps Libretro/Atari y actualizar
  documentación de validación de la ronda anterior.
- Validar en Wii U/Cemu username compartido, invitación, unión a sala
  inexistente, orden de menús, toasts y trucos.
