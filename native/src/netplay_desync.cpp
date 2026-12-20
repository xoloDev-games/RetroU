/*
 * netplay_desync.cpp - Fase 1.8 deteccion de desincronizacion
 *
 * Deteccion de desync entre clientes mediante comparacion
 * de hashes de estado en intervalos regulares.
 */

#include "netplay_desync.hpp"
#include <string.h>

/*
 * Hash FNV-1a 32-bit.
 */
#define FNV_OFFSET_BASIS 2166136261u
#define FNV_PRIME 16777619u

static uint32_t fnv1a_hash(const uint8_t *data, size_t len)
{
    uint32_t hash = FNV_OFFSET_BASIS;
    size_t i;

    for (i = 0; i < len; i++) {
        hash ^= data[i];
        hash *= FNV_PRIME;
    }

    return hash;
}

/*
 * Estado registrado para comparacion.
 */
static netplay_desync_state last_state = {0, 0, 0};
static bool state_registered = false;

/*
 * Verificar si hay estado registrado.
 */
static bool has_registered_state(void)
{
    return state_registered;
}

/*
 * Calcular el hash de estado actual.
 */
uint32_t netplay_desync_calculate_state_hash(const void *state, size_t size)
{
    return fnv1a_hash((const uint8_t *)state, size);
}

/*
 * Calcular el hash de entrada actual.
 */
uint32_t netplay_desync_input_hash(const uint8_t *inputs, int num_players)
{
    if (!inputs || num_players <= 0) {
        return 0;
    }
    return fnv1a_hash(inputs, (size_t)num_players * sizeof(uint32_t));
}

/*
 * Limpiar el estado registrado.
 */
void netplay_desync_cleanup(void)
{
    last_state.state_hash = 0;
    last_state.input_hash = 0;
    last_state.frame_count = 0;
    state_registered = false;
}

/*
 * Comparar hashes con el estado remoto.
 */
bool netplay_desync_check(uint32_t local_hash, uint32_t remote_hash)
{
    return local_hash != remote_hash;
}

/*
 * Registrar el estado local para comparacion.
 */
void netplay_desync_register_state(const netplay_desync_state *state)
{
    if (state) {
        memcpy(&last_state, state, sizeof(netplay_desync_state));
        state_registered = true;
    }
}

/*
 * Obtener el ultimo estado registrado.
 */
const netplay_desync_state *netplay_desync_get_last_state(void)
{
    if (state_registered) {
        return &last_state;
    }
    return NULL;
}
