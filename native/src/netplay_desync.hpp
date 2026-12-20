/*
 * netplay_desync.hpp - Fase 1.8 deteccion de desincronizacion
 *
 * Interfaz minima para detectar desync entre clientes mediante
 * comparacion de hashes de estado en intervalos regulares.
 *
 * Compilacion (Wii U, toolchain):
 *   powerpc-eabi-gcc -c -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay_desync.cpp -o netplay_desync.o
 */

#ifndef RETROU_NETPLAY_DESYNC_HPP
#define RETROU_NETPLAY_DESYNC_HPP

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/*
 * Intervalo de verificacion de desync (en frames).
 */
#define NETPLAY_DESYNC_CHECK_INTERVAL 600

/*
 * Estructura de estado para comparacion de hashes.
 */
typedef struct {
    uint32_t state_hash;
    uint32_t input_hash;
    int frame_count;
} netplay_desync_state;

/*
 * Calcular el hash de estado actual.
 *
 * Devuelve el hash FNV-1a del estado del core.
 */
uint32_t netplay_desync_calculate_state_hash(const void *state, size_t size);

/*
 * Calcular el hash de entrada actual.
 *
 * Devuelve el hash FNV-1a de las entradas de todos los jugadores.
 */
uint32_t netplay_desync_input_hash(const uint8_t *inputs, int num_players);

/*
 * Comparar hashes con el estado remoto.
 *
 * local_hash: hash del estado local.
 * remote_hash: hash recibido del otro jugador.
 *
 * Devuelve true si hay desync.
 */
bool netplay_desync_check(uint32_t local_hash, uint32_t remote_hash);

/*
 * Registrar el estado local para comparacion.
 *
 * state: estructura de estado a registrar.
 */
void netplay_desync_register_state(const netplay_desync_state *state);

/*
 * Obtener el ultimo estado registrado.
 *
 * Devuelve un puntero al ultimo estado registrado.
 */
const netplay_desync_state *netplay_desync_get_last_state(void);

/*
 * Limpiar el estado registrado.
 */
void netplay_desync_cleanup(void);

#endif /* NETPLAY_DESYNC_HPP */
