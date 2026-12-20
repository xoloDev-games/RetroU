/*
 * netplay_delay.hpp - Fase 1.7 retardo configurable de entrada
 *
 * Retardo de entrada en frames para compensar la latencia de red.
 * El valor se lee de video.conf y se aplica al bucle de sesión.
 *
 * Configuración (Wii U, toolchain):
 *   powerpc-eabi-gcc -c -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay_delay.cpp -o netplay_delay.o
 */

#ifndef RETROU_NETPLAY_DELAY_HPP
#define RETROU_NETPLAY_DELAY_HPP

#include <stdint.h>

/*
 * Retardo de entrada por defecto (en frames).
 */
#define NETPLAY_DEFAULT_DELAY 2

/*
 * Retardo minimo (0 = sin retardo).
 */
#define NETPLAY_MIN_DELAY 0

/*
 * Retardo maximo (10 frames).
 */
#define NETPLAY_MAX_DELAY 10

/*
 * Obtener el retardo de entrada actual en frames.
 *
 * Devuelve el retardo en frames (0 a 10).
 */
int netplay_delay_get_input_delay(void);

/*
 * Establecer el retardo de entrada actual en frames.
 *
 * delay: nuevo retardo en frames (0 a 10).
 */
void netplay_delay_set_input_delay(int delay);

/*
 * Esperar el retardo de entrada actual.
 *
 * Esta funcion se llama en cada frame para compensar la latencia de red.
 */
void netplay_delay_wait(void);

#endif /* NETPLAY_DELAY_HPP */
