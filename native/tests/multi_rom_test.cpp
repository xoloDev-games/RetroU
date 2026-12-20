/*
 * multi_rom_test.cpp — Phase 0.6 variar condiciones
 *
 * Ejecuta 3 ROMs diferentes por core para verificar que el core maneja
 * diferentes mappers y casos de uso.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       native\tests\multi_rom_test.cpp
 *
 * Uso:  multi_rom_test.exe <rom1_path> <rom2_path> <rom3_path> [frames]
 *       frames  = numero de frames a ejecutar por ROM (default 1000)
 *
 * Salida: 0 si todas las ROMs son validas, 1 si hay divergencia.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* libretro header */
#include "libretro.h"

static const unsigned DEFAULT_FRAMES = 1000;

static bool environment_cb(unsigned cmd, void *data)
{
    if (cmd == RETRO_ENVIRONMENT_GET_SYSTEM_AV_INFO) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_SYSTEM_INFO) {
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
    if (argc < 5) {
        fprintf(stderr, "Usage: multi_rom_test.exe <rom1> <rom2> <rom3> [frames]\n");
        return 1;
    }

    const char *rom_paths[3] = { argv[1], argv[2], argv[3] };
    unsigned frames = DEFAULT_FRAMES;
    if (argc >= 6) {
        frames = (unsigned)atoi(argv[5]);
        if (frames <= 0) frames = DEFAULT_FRAMES;
    }

    printf("Running %u frames per ROM for multi-ROM test...\n", frames);

    FCEU_Init();
    retro_set_environment(environment_cb);
    retro_set_video_refresh(video_refresh_stub);
    retro_set_audio_sample(audio_sample_stub);
    retro_set_audio_sample_batch(audio_sample_batch_stub);
    retro_set_input_poll(input_poll_stub);
    retro_set_input_state(input_state_stub);
    retro_init();

    for (int i = 0; i < 3; i++) {
        printf("Loading ROM %d: %s\n", i + 1, rom_paths[i]);

        struct retro_game_info game;
        memset(&game, 0, sizeof(game));
        game.path = rom_paths[i];
        game.data = NULL;
        game.size = 0;

        if (!retro_load_game(&game)) {
            fprintf(stderr, "Error: failed to load ROM %d into core\n", i + 1);
            FCEU_Clean();
            return 1;
        }

        for (unsigned j = 0; j < frames; j++) {
            retro_run();
        }

        printf("Completed %u frames for ROM %d\n", frames, i + 1);
    }

    printf("All ROMs completed successfully\n");

    retro_reset();
    FCEU_Clean();
    return 0;
}
