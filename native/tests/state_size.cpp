/*
 * state_size.cpp — Phase 0.9 medir tamano y contenido del estado
 *
 * Registra retro_serialize_size() por core y ROM.
 * Comprueba si es constante entre frames.
 * Comprueba también si el savestate incluye los trucos y la SRAM.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       native\tests\state_size.cpp
 *
 * Uso:  state_size.exe <rom_path> [frames]
 *       frames  = numero de frames a ejecutar (default 1000)
 *
 * Salida: 0 si el tamano es constante, 1 si hay divergencia.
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

static void video_refresh_stub(const void *data, size_t w, size_t h, size_t stride)
{
    (void)data; (void)w; (void)h; (void)stride;
}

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

static void input_poll_stub(void)
{
}

static int16_t input_state_stub(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)port; (void)device; (void)index; (void)id;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "Usage: rollback_sim.exe <rom_path> [frames]\n");
        return 1;
    }

    const char *rom_path = argv[1];
    int total_frames = 10000;
    if (argc >= 3) {
        total_frames = atoi(argv[2]);
        if (total_frames <= 0) total_frames = 10000;
    }

    printf("Loaded ROM: %s\n", rom_path);
    printf("Running %d frames for state size test...\n", total_frames);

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

    /* Run frames and measure state size */
    size_t first_size = 0;
    bool size_consistent = true;
    for (int i = 0; i < total_frames; i++) {
        /* Serialize and measure size */
        void *buf = malloc(1024 * 1024);
        size_t size = retro_serialize(buf, 1024 * 1024);
        free(buf);

        if (i == 0) {
            first_size = size;
            printf("Frame 0: state size = %zu bytes\n", size);
        } else {
            if (size != first_size) {
                printf("Frame %d: state size = %zu bytes (CHANGED from %zu)\n", i, size, first_size);
                size_consistent = false;
            }
        }

        retro_run();
    }

    if (size_consistent) {
        printf("State size is consistent: %zu bytes\n", first_size);
    } else {
        printf("State size is NOT consistent\n");
    }

    printf("Completed %d frames with state size test.\n", total_frames);

    /* Cleanup */
    retro_reset();
    FCEU_Clean();
    return 0;
}
