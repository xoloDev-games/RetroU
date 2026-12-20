/*
 * netplay_delay.cpp - Fase 1.7 implementacion del retardo configurable
 *
 * Retardo de entrada en frames para compensar la latencia de red.
 * El valor se lee de video.conf y se aplica al bucle de sesion.
 *
 * Compilacion (Wii U, toolchain):
 *   powerpc-eabi-gcc -c -O2 -mrvx -mabi=elf -I src
 *       -I /opt/devkitpro/portlibs/ppc/include
 *       src/netplay_delay.cpp -o netplay_delay.o
 */

#include "netplay_delay.hpp"
#include <string.h>

/*
 * Retardo de entrada actual (en frames).
 */
static int current_delay = NETPLAY_DEFAULT_DELAY;

/*
 * Obtener el retardo de entrada actual en frames.
 */
int netplay_delay_get_input_delay(void)
{
    return current_delay;
}

/*
 * Establecer el retardo de entrada actual en frames.
 */
void netplay_delay_set_input_delay(int delay)
{
    if (delay < NETPLAY_MIN_DELAY) {
        delay = NETPLAY_MIN_DELAY;
    }
    if (delay > NETPLAY_MAX_DELAY) {
        delay = NETPLAY_MAX_DELAY;
    }

    current_delay = delay;
}

/*
 * Esperar el retardo de entrada actual.
 *
 * Esta funcion se llama en cada frame para compensar la latencia de red.
 * En la Wii U, se usa un bucle de espera simple.
 */
void netplay_delay_wait(void)
{
    /*
     * TODO: Implementar espera real en la Wii U.
     * En esta fase, se registra la espera pero no se espera.
     */
    (void)current_delay;
}
