/*
 * netplay.cpp - Fase 1 implementacion del modulo aislado
 *
 * Interfaz minima de transporte: send, recv, peer.
 * El netcode no sabe si hay TCP o UDP debajo.
 *
 * Compilacion (Wii U, toolchain):
 *   powerpc-eabi-gcc -c -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay.cpp -o netplay.o
 */

#include "netplay.hpp"
#include <string.h>

/*
 * Estado interno del modulo.
 */
static struct {
    bool initialized;
    netplay_config config;
    netplay_state state;
    int input_delay;
    bool host_connected;
    bool guest_connected;
} netplay;

/*
 * Inicializar el modulo de netplay.
 */
bool netplay_init(const netplay_config *config)
{
    if (!config) {
        return false;
    }

    if (netplay.initialized) {
        netplay_cleanup();
    }

    memcpy(&netplay.config, config, sizeof(netplay_config));
    netplay.input_delay = config->input_delay;
    netplay.state = NETPLAY_STATE_OFF;
    netplay.host_connected = false;
    netplay.guest_connected = false;
    netplay.initialized = true;

    return true;
}

/*
 * Limpiar el modulo de netplay.
 */
void netplay_cleanup(void)
{
    netplay.initialized = false;
    netplay.state = NETPLAY_STATE_OFF;
    netplay.host_connected = false;
    netplay.guest_connected = false;
    memset(&netplay.config, 0, sizeof(netplay_config));
}

/*
 * Enviar datos a un par.
 */
bool netplay_send(netplay_peer_id peer, const uint8_t *data, size_t len)
{
    if (!netplay.initialized) {
        return false;
    }

    if (!data || len == 0) {
        return false;
    }

    /*
     * TODO: Implementar envio real de datos.
     * En esta fase, se registra el envio pero no se envian datos.
     */
    (void)peer;
    (void)data;
    (void)len;

    return true;
}

/*
 * Recibir datos de un par.
 */
size_t netplay_recv(netplay_peer_id *peer, uint8_t *buffer, size_t max_len)
{
    if (!netplay.initialized) {
        return 0;
    }

    if (!buffer || max_len == 0) {
        return 0;
    }

    /*
     * TODO: Implementar recepcion real de datos.
     * En esta fase, se registra la recepcion pero no se reciben datos.
     */
    (void)peer;
    (void)buffer;
    (void)max_len;

    return 0;
}

/*
 * Obtener el estado de la sesion.
 */
netplay_state netplay_get_state(void)
{
    if (!netplay.initialized) {
        return NETPLAY_STATE_OFF;
    }

    return netplay.state;
}

/*
 * Establecer el estado de la sesion.
 */
void netplay_set_state(netplay_state state)
{
    if (!netplay.initialized) {
        return;
    }

    netplay.input_delay = delay;
}

/*
 * Obtener el identificador del par local.
 */
netplay_peer_id netplay_get_local_peer_id(void)
{
    if (!netplay.initialized) {
        return NETPLAY_PEER_NONE;
    }

    return netplay.config.peer_id;
}

/*
 * Comprobar si hay datos pendientes de recibir.
 */
bool netplay_has_data(void)
{
    if (!netplay.initialized) {
        return false;
    }

    /*
     * TODO: Implementar comprobacion real de datos pendientes.
     */
    return false;
}

/*
 * Obtener el numero de pares conectados.
 */
int netplay_get_peer_count(void)
{
    if (!netplay.initialized) {
        return 0;
    }

    int count = 0;
    if (netplay.host_connected) {
        count++;
    }
    if (netplay.guest_connected) {
        count++;
    }

    return count;
}

/*
 * Comprobar si un par esta conectado.
 */
bool netplay_peer_is_connected(netplay_peer_id peer)
{
    if (!netplay.initialized) {
        return false;
    }

    if (peer == NETPLAY_PEER_HOST) {
        return netplay.host_connected;
    }
    if (peer == NETPLAY_PEER_GUEST) {
        return netplay.guest_connected;
    }

    return false;
}

/*
 * Obtener el retraso de entrada actual en frames.
 */
int netplay_get_input_delay(void)
{
    if (!netplay.initialized) {
        return 0;
    }

    return netplay.input_delay;
}

/*
 * Establecer el retraso de entrada actual en frames.
 */
void netplay_set_input_delay(int delay)
{
    if (!netplay.initialized) {
        return;
    }

    if (delay < 0) {
        delay = 0;
    }
    if (delay > 10) {
        delay = 10;
    }

    netplay.input_delay = delay;
}
