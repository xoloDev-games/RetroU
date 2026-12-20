/*
 * netplay_simulator.cpp - Fase 1.9 simulador de red para testing
 *
 * Simula latencia, jitter y pérdida de paquetes para probar
 * el comportamiento del netcode en condiciones de red adversas.
 *
 * Compilacion (Wii U, toolchain):
 *   powerpc-eabi-gcc -mrvx -mabi=elf -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay_simulator.cpp -o netplay_simulator.o
 */

#include "netplay_simulator.hpp"
#include <string.h>
#include <stdlib.h>

/*
 * Estado del simulador de red.
 */
static struct {
    bool initialized;
    netplay_simulator_config config;
    int sent_count;
    int received_count;
    int lost_count;
    uint8_t packet_buffer[4096];
    size_t packet_len;
    bool packet_available;
} simulator;

/*
 * Inicializar el simulador de red con la configuración dada.
 */
bool netplay_simulator_init(const netplay_simulator_config *config)
{
    if (!config) {
        return false;
    }

    if (simulator.initialized) {
        netplay_simulator_cleanup();
    }

    memcpy(&simulator.config, config, sizeof(netplay_simulator_config));
    simulator.sent_count = 0;
    simulator.received_count = 0;
    simulator.lost_count = 0;
    simulator.packet_len = 0;
    simulator.packet_available = false;
    simulator.initialized = true;

    return true;
}

/*
 * Limpiar el simulador de red.
 */
void netplay_simulator_cleanup(void)
{
    simulator.initialized = false;
    simulator.sent_count = 0;
    simulator.received_count = 0;
    simulator.lost_count = 0;
    simulator.packet_len = 0;
    simulator.packet_available = false;
    memset(&simulator.config, 0, sizeof(netplay_simulator_config));
}

/*
 * Simular el envio de un paquete.
 */
bool netplay_simulator_send(const uint8_t *data, size_t len)
{
    if (!simulator.initialized || !data || len == 0) {
        return false;
    }

    if (len > sizeof(simulator.packet_buffer)) {
        return false;
    }

    /* Simular pérdida de paquetes */
    if (simulator.config.packet_loss_pct > 0) {
        int rand_val = rand() % 100;
        if (rand_val < simulator.config.packet_loss_pct) {
            simulator.lost_count++;
            return false;
        }
    }

    /* Copiar datos al buffer */
    memcpy(simulator.packet_buffer, data, len);
    simulator.packet_len = len;
    simulator.packet_available = true;
    simulator.sent_count++;

    return true;
}

/*
 * Simular la recepcion de un paquete.
 */
size_t netplay_simulator_recv(uint8_t *buffer, size_t max_len)
{
    if (!simulator.initialized || !buffer || max_len == 0) {
        return 0;
    }

    if (!simulator.packet_available) {
        return 0;
    }

    /* Copiar datos del buffer */
    size_t copy_len = simulator.packet_len < max_len ? simulator.packet_len : max_len;
    memcpy(buffer, simulator.packet_buffer, copy_len);

    simulator.packet_available = false;
    simulator.received_count++;

    return copy_len;
}

/*
 * Obtener la latencia actual simulada en milisegundos.
 */
int netplay_simulator_get_latency(void)
{
    if (!simulator.initialized) {
        return 0;
    }

    return simulator.config.latency_ms;
}

/*
 * Establecer la latencia actual simulada en milisegundos.
 */
void netplay_simulator_set_latency(int latency_ms)
{
    if (!simulator.initialized) {
        return;
    }

    if (latency_ms < 0) {
        latency_ms = 0;
    }
    if (latency_ms > 500) {
        latency_ms = 500;
    }

    simulator.config.latency_ms = latency_ms;
}

/*
 * Obtener el porcentaje de pérdida actual simulado.
 */
int netplay_simulator_get_packet_loss(void)
{
    if (!simulator.initialized) {
        return 0;
    }

    return simulator.config.packet_loss_pct;
}

/*
 * Establecer el porcentaje de pérdida actual simulado.
 */
void netplay_simulator_set_packet_loss(int packet_loss_pct)
{
    if (!simulator.initialized) {
        return;
    }

    if (packet_loss_pct < 0) {
        packet_loss_pct = 0;
    }
    if (packet_loss_pct > 100) {
        packet_loss_pct = 100;
    }

    simulator.config.packet_loss_pct = packet_loss_pct;
}

/*
 * Obtener el numero de paquetes enviados.
 */
int netplay_simulator_get_sent_count(void)
{
    if (!simulator.initialized) {
        return 0;
    }

    return simulator.sent_count;
}

/*
 * Obtener el numero de paquetes recibidos.
 */
int netplay_simulator_get_received_count(void)
{
    if (!simulator.initialized) {
        return 0;
    }

    return simulator.received_count;
}

/*
 * Obtener el numero de paquetes perdidos.
 */
int netplay_simulator_get_lost_count(void)
{
    if (!simulator.initialized) {
        return 0;
    }

    return simulator.lost_count;
}
