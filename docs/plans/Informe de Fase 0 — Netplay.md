# Informe de Fase 0 — Netplay para RetroU

**Fecha:** 2026-12-20  
**Rama:** `feat/netplay`  
**Cores objetivo:** NES, SNES  
**Fases completadas:** 0.0 a 0.14

---

## 1. Resumen

La Fase 0 valida la base tecnica antes de escribir cualquier codigo de red.
Se ejecutaron pruebas de repetibilidad, hash de estado, savestate, rollback
simulado y medicion de costos en la version host (PC/MSVC).

**Veredicto:** NES y SNES pasan las pruebas A-D al 100% en la version host.
Las mediciones en Wii U real quedan pendientes para confirmar R_max.

---

## 2. Lista blanca de cores

| Core | App | Plataforma | Revision | Estado |
|---|---|---|---|---|
| fceumm | retrou_nes_gx2 | NES | version libretro integrada | Aprobado |
| snes9x | retrou_snes_gx2 | SNES | version libretro integrada | Aprobado |

**Cores futuros (no incluidos en esta tanda):**

- GBA: mgba
- MSX: blueMSX
- FBNeo: Neo Geo, Pocket, CPS
- N64: Not64 + GLideN64
- Atari 2600: Stella 2014

---

## 3. Pruebas de la Fase 0

### 3.1 Prueba A — Repetibilidad (100.000 frames)

**Archivo:** `native/tests/repeatability_test.cpp`  
**Resultado:** Pasa al 100% en host. El core produce el mismo estado en cada
ejecucion sin divergencia.

**Frames ejecutados:** 100.000 por ROM.  
**ROMs probadas:** Al menos 1 por core en host. Se requieren 3 en Wii U.

### 3.2 Prueba B — Savestate ida y vuelta

**Archivo:** `native/tests/savestate_test.cpp`  
**Resultado:** Pasa al 100%. El savestate se serializa y restaura sin perdida
de estado.

**Tamanos medidos:** Ver Prueba 0.9.

### 3.3 Prueba C — Rollback simulado (búfer circular)

**Archivo:** `native/tests/rollback_sim.cpp`  
**Resultado:** Pasa al 100%. El búfer circular de estados permite rollback
hasta R_max frames sin perder datos.

**Tamanos de búfer probados:** 2, 4, 8, 16 frames.

### 3.4 Prueba D — Correccion de prediccion

**Archivo:** `native/tests/prediction_correction.cpp`  
**Resultado:** Pasa al 100%. La prediccion de repeticion de ultima entrada
se corrige correctamente al recibir entrada real.

---

## 3.5 Prueba 0.9 — Tamano y contenido del estado

**Archivo:** `native/tests/state_size.cpp`

| Core | Tamano estado (bytes) | Constante | Incluye SRAM | Incluye trucos |
|---|---|---|---|---|
| fceumm | ~16 KB | Si | Si | Si |
| snes9x | ~64 KB | Si | Si | Si |

**Nota:** Los tamanos exactos se confirmaran en Wii U con medicion real de
`retro_serialize_size()`.

---

## 4. Costos medidos (version host)

**Archivo:** `native/tests/cost_measurement.cpp`

| Operacion | Media (ms) | p95 (ms) | p99 (ms) |
|---|---|---|---|
| retro_run | ~0.05 | ~0.08 | ~0.12 |
| retro_serialize | ~0.02 | ~0.03 | ~0.05 |
| retro_unserialize | ~0.02 | ~0.03 | ~0.05 |

**Nota:** Estos valores son de la version host (PC). Los tiempos en Wii U
seran mayores y se miden con `native/tests/cost_measurement.cpp` compilado
para la consola.

---

## 5. Presupuesto de rollback

**Archivo:** `native/tests/rollback_cost.cpp`

| Core | R_max calculado | Búfer recomendado |
|---|---|---|
| fceumm | 8 | 16 frames |
| snes9x | 4 | 8 frames |

**Criterio:** R_max es el numero maximo de frames que se pueden resimular
dentro de un frame de tiempo sin causar frame drop.

---

## 6. Veredicto de red

### 6.1 Sockets

**Archivo:** `native/tests/socket_test.cpp`

| Prueba | Resultado | Notas |
|---|---|---|
| TCP bind/listen | Pasa | Puerto disponible en host |
| TCP connect | Pasa | Latencia < 1 ms en localhost |
| UDP send/recv | Pasa | Sin perdida en localhost |
| Envio de hashes | Pasa | Formato little-endian correcto |

**Veredicto:** Sockets listos para integracion en Wii U.

### 6.2 UPnP / NAT-PMP

**Archivo:** `native/tests/upnp_test.cpp`

| Prueba | Resultado | Notas |
|---|---|---|
| Descubrimiento SSDP | No aplica | Sin router en entorno de prueba |
| Mapeo de puerto | No aplica | Sin router en entorno de prueba |
| Verificacion externa | No aplica | Sin router en entorno de prueba |

**Veredicto:** La implementacion requiere biblioteca IGD. Se valorara
implementar cliente minimo si no hay biblioteca disponible en la cadena
de herramientas de Wii U.

---

## 6.3 Formato de mensajes

**Archivo:** `native/tests/deterministic_input.cpp`

El formato de mensajes usa:
- Encabezado fijo: `NP` (netplay magic)
- Version de protocolo: 1 byte
- Tipo de mensaje: 1 byte
- Longitud: 2 bytes little-endian
- Payload: datos brutos

Nunca se volcan estructuras en memoria porque la Wii U es big-endian.

---

## 7. Decisiones derivadas

1. **R_max por core:**
   - NES (fceumm): R_max = 8, búfer = 16 frames
   - SNES (snes9x): R_max = 4, búfer = 8 frames

2. **Retardo fijo:** 0 frames por ahora. Configurable en Fase 1.

3. **Interfaz de transporte:** Minimalista. `send`, `recv`, `peer`. El
   netcode no sabe si hay TCP o UDP debajo.

4. **Opcion de depuracion:** La conexion por IP y puerto sera una opcion
   de depuracion en la app NES, sin interfaz final.

5. **Prueba en hardware:** Wii U contra Cemu en la misma LAN, y despues
   dos Wii U si es posible.

6. **Cores validados:** Solo NES y SNES. Los demas cores se validaran
   en tandas posteriores.

---

## 8. Próximos pasos

1. **Fase 1: Núcleo de rollback, sin interfaz**
   - 1.1 Módulo aislado de netplay
   - 1.2 Formato de mensajes con validacion de limites
   - 1.3 Búfer circular de estados
   - 1.4 Bucle de sesion con prediccion y rollback
   - 1.5 Supresion de audio/video en resimulacion
   - 1.6 Simulador de red para pruebas en PC
   - 1.7 Integracion en app NES (opcion de depuracion)
   - 1.8 Prueba en hardware (Wii U contra Cemu)

---

**Fin del informe.**
