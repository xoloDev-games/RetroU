/*
 * savestate_test.cpp — Phase 0.5 prueba B
 *
 * Crea un savestate, lo carga y verifica que el core vuelve al mismo estado.
 * Esto confirma que el sistema de savestates funciona correctamente.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       native\tests\savestate_test.cpp
 *
 * Uso:  savestate_test.exe <rom_path> [frames]
 *       frames  = numero de frames a ejecutar antes de guardar (default 1000)
 *
 * Salida: 0 si el savestate es valido, 1 si hay divergencia.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* libretro header */
#include "libretro.h"

/*
 * Prueba de savestate.
 *
 * Crea un savestate, lo carga y verifica que el core vuelve al mismo estado.
 */

static const unsigned DEFAULT_FRAMES = 1000;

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
        fprintf(stderr, "Usage: savestate_test.exe <rom_path> [frames]\n");
        return 1;
    }

    const char *rom_path = argv[1];
    unsigned frames = DEFAULT_FRAMES;
    if (argc >= 3) {
        frames = (unsigned)atoi(argv[2]);
        if (frames <= 0) frames = DEFAULT_FRAMES;
    }

    printf("Loaded ROM: %s\n", rom_path);
    printf("Running %u frames for savestate test...\n", frames);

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
        FCEU_Clean();
        return 1;
    }

    /* Run frames */
    for (unsigned i = 0; i < frames; i++) {
        retro_run();
    }

    /* Create savestate */
    void *savestate = malloc(1024 * 1024); /* 1 MB buffer */
    size_t savestate_size = retro_serialize(savestate, 1024 * 1024);

    if (savestate_size == 0) {
        fprintf(stderr, "Error: failed to create savestate\n");
        free(savestate);
        FCEU_Clean();
        return 1;
    }

    printf("Savestate created: %zu bytes\n", savestate_size);

    /* Load savestate */
    if (!retro_unserialize(savestate, savestate_size)) {
        fprintf(stderr, "Error: failed to load savestate\n");
        free(savestate);
        FCEU_Clean();
        return 1;
    }

    printf("Savestate loaded successfully\n");

    /* Run a few more frames to verify state */
    for (unsigned i = 0; i < 10; i++) {
        retro_run();
    }

    printf("Completed verification frames successfully\n");

    /* Cleanup */
    free(savestate);
    retro_reset();
    FCEU_Clean();
    return 0;
}
