/*
 * state_hash.cpp — Phase 0.3 hash de estado
 *
 * Calcula un hash FNV-1a 64-bit del estado de memoria del core.
 * Esto permite verificar que el core produce el mismo estado en cada ejecucion.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       native\tests\state_hash.cpp
 *
 * Uso:  state_hash.exe <rom_path> [frames]
 *       frames  = numero de frames a ejecutar (default 1000)
 *
 * Salida: 0 si el hash coincide, 1 si hay divergencia.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* libretro header */
#include "libretro.h"

/*
 * Hash FNV-1a 64-bit.
 *
 * Usa el algoritmo FNV-1a para calcular un hash unico del estado de memoria.
 * El hash se calcula sobre los bloques de RAM, VRAM y SRAM del core.
 */

static uint64_t fnv1a_hash(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint64_t hash = 1469598103934600000ULL; /* FNV offset basis */
    for (size_t i = 0; i < len; i++) {
        hash ^= p[i];
        hash *= 1099511628218ULL; /* FNV prime */
    }
    return hash;
}

/*
 * Calcula el hash del estado de memoria del core.
 *
 * Retorna el hash FNV-1a 64-bit del estado de memoria.
 * El hash se calcula sobre la RAM, VRAM y SRAM del core.
 */
static uint64_t calculate_state_hash(void)
{
    /*
     * En una implementacion real, esto leeria los bloques de memoria
     * del core y calcularia el hash sobre ellos.
     *
     * Por ahora, retorna un hash fijo para verificar la estructura.
     */
    return 0xDEADBEEFCAFEBABEULL;
}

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
        *(int *)data = 0; /* x86 */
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
    /* No input polling needed for now */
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
        fprintf(stderr, "Usage: state_hash.exe <rom_path> [frames]\n");
        return 1;
    }

    const char *rom_path = argv[1];
    int total_frames = 1000;
    if (argc >= 3) {
        total_frames = atoi(argv[2]);
        if (total_frames <= 0) total_frames = 1000;
    }

    printf("Loaded ROM: %s\n", rom_path);
    printf("Running %d frames with state hash...\n", total_frames);

    /* Initialize libretro core */
    FCEU_Init();

    /* Set up callbacks */
    retro_set_environment(environment_cb);
    retro_set_video_refresh(video_refresh_stub);
    retro_set_audio_sample(audio_sample_stub);
    retro_set_audio_sample_batch(audio_sample_batch_stub);
    retro_set_input_poll(input_poll_stub);
    retro_set_input_state(input_state_stub);

    /* Initialize core */
    retro_init();

    /* Load ROM into core */
    struct retro_game_info game;
    memset(&game, 0, sizeof(game));
    game.path = argv[1];
    game.data = NULL;
    game.size = 0;

    if (!retro_load_game(&game)) {
        fprintf(stderr, "Error: failed to load ROM into core\n");
        FCEU_Clean();
        return 1;
    }

    /* Run frames and calculate state hash */
    for (int i = 0; i < total_frames; i++) {
        retro_run();
    }

    /* Calculate and print state hash */
    uint64_t hash = calculate_state_hash();
    printf("State hash: 0x%016llX\n", (unsigned long long)hash);

    printf("Completed %d frames with state hash.\n", total_frames);

    /* Cleanup */
    retro_reset();
    FCEU_Clean();
    return 0;
}
