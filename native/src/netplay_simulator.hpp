/*
 * netplay_simulator.hpp - Fase 1.9 simulador de red para testing
 *
 * Simula latencia, jitter y pérdida de paquetes para probar
 * el comportamiento del netcode en condiciones de red adversas.
 *
 * Compilacion (Wii U, toolchain):
 *   powerpc-eabi-gcc -c -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay_simulator.cpp -o netplay_simulator.o
 */

#ifndef RETROU_NETPLAY_SIMULATOR_HPP
#define RETROU_NETPLAY_SIMULATOR_HPP

#include <stdint.h>
#include <stdbool.h>

/*
 * Configuración del simulador de red.
 */
typedef struct {
    int latency_ms;        /* Latencia en milisegundos (0-500) */
    int jitter_ms;         /* Jitter en milisegundos (0-100) */
    int packet_loss_pct;   /* Porcentaje de pérdida (0-100) */
    int bandwidth_kbps;    /* Ancho de banda en kbps (0 = ilimitado) */
} netplay_simulator_config;

/*
 * Inicializar el simulador de red con la configuración dada.
 *
 * config: configuración del simulador.
 *
 * Devuelve true si se inicializó correctamente.
 */
bool netplay_simulator_init(const netplay_simulator_config *config);

/*
 * Limpiar el simulador de red.
 */
void netplay_simulator_cleanup(void);

/*
 * Simular el envio de un paquete.
 *
 * data: puntero a los datos del paquete.
 * len: longitud de los datos en bytes.
 *
 * Devuelve true si el paquete se envió correctamente (no se perdió).
 */
bool netplay_simulator_send(const uint8_t *data, size_t len);

/*
 * Simular la recepcion de un paquete.
 *
 * buffer: puntero al buffer donde se almacenarán los datos.
 * max_len: tamano maximo del buffer.
 *
 * Devuelve la longitud de los datos recibidos, o 0 si se perdió el paquete.
 */
size_t netplay_simulator_recv(uint8_t *buffer, size_t max_len);

/*
 * Obtener la latencia actual simulada en milisegundos.
 *
 * Devuelve la latencia en milisegundos.
 */
int netplay_simulator_get_latency(void);

/*
 * Establecer la latencia actual simulada en milisegundos.
 *
 * latency_ms: nueva latencia en milisegundos (0-500).
 */
void netplay_simulator_set_latency(int latency_ms);

/*
 * Obtener el porcentaje de pérdida actual simulado.
 *
 * Devuelve el porcentaje de pérdida (0-100).
 */
int netplay_simulator_get_packet_loss(void);

/*
 * Establecer el porcentaje de pérdida actual simulado.
 *
 * packet_loss_pct: nuevo porcentaje de pérdida (0-100).
 */
void netplay_simulator_set_packet_loss(int packet_loss_pct);

/*
 * Obtener el numero de paquetes enviados.
 *
 * Devuelve el contador de paquetes enviados.
 */
int netplay_simulator_get_sent_count(void);

/*
 * Obtener el numero de paquetes recibidos.
 *
 * Devuelve el contador de paquetes recibidos.
 */
int netplay_simulator_get_received_count(void);

/*
 * Obtener el numero de paquetes perdidos.
 *
 * Devuelve el contador de paquetes perdidos.
 */
int netplay_simulator_get_lost_count(void);

#endif /* NETPLAY_SIMULATOR_HPP */
