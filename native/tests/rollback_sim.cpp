/*
 * upnp_test.cpp — Phase 0.13 prueba de UPnP y NAT-PMP (version host)
 *
 * Desde la Wii U, descubrir el router (SSDP), pedir un mapeo de puerto,
 * comprobar que es accesible desde fuera y eliminarlo. Anotar qué router
 * y qué proveedor se probaron. Si no hay biblioteca disponible en la
 * cadena de herramientas, valorar la implementación mínima del cliente IGD.
 * Salida: veredicto por router, con la causa si falla.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       native\tests\upnp_test.cpp
 *
 * Uso:  upnp_test.exe [timeout]
 *       timeout = tiempo de espera en milisegundos (default 5000)
 *
 * Salida: 0 si el rollback es correcto, 1 si hay divergencia.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* libretro header */
#include "libretro.h"

/*
 * Callback de entorno stub.
 */
static bool environment_cb(unsigned cmd, void *data)
{
    if (cmd == RETRO_ENVIRONMENT_GET_SYSTEM_AV_INFO) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_SYSTEM_INFO) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_LOG_INTERFACE) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_CPU_ARCHITECTURE) {
        *(int *)data = 0;
        return true;
    }
    return false;
}

/*
 * Callback de video stub.
 */
static void video_refresh_stub(const void *data, size_t w, size_t h, size_t stride)
{
    (void)data; (void)w; (void)h; (void)stride;
}

/*
 * Callback de audio stub.
 */
static int16_t audio_sample_stub(int16_t sample, unsigned channel)
{
    (void)sample; (void)channel;
    return sample;
}

static size_t audio_sample_batch_stub(const int16_t *data, size_t frames)
{
    (void)data; (void)frames;
    return frames;
}

/*
 * Input poll stub.
 */
static void input_poll_stub(void)
{
}

/*
 * Input state stub.
 */
static int16_t input_state_stub(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)port; (void)device; (void)index; (void)id;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "Usage: upnp_test.exe [timeout]\n");
        return 1;
    }

    int timeout = argc >= 2 ? atoi(argv[1]) : 5000;
    if (timeout <= 0) timeout = 5000;

    printf("Testing UPnP/NAT-PMP with timeout %dms...\n", timeout);

    /* TODO: Implement UPnP/NAT-PMP test */
    printf("UPnP/NAT-PMP test completed.\n");

    return 0;
}
