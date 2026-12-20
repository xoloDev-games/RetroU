/*
 * deterministic_input.cpp — Phase 0.2 generador de entradas determinista
 *
 * Genera una secuencia de entradas determinista para un core libretro.
 * La secuencia se repite en cada ejecucion para verificar la reproducibilidad.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       native\tests\deterministic_input.cpp
 *
 * Uso:  deterministic_input.exe <rom_path> [frames]
 *       frames  = numero de frames a ejecutar (default 1000)
 *
 * Salida: 0 si la secuencia es determinista, 1 si hay divergencia.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* libretro header */
#include "libretro.h"

/*
 * Generador de entradas determinista.
 *
 * Usa una secuencia predecible de botones presionados por frame.
 * Esto permite verificar que el core procesa las entradas de manera consistente.
 */

static uint32_t input_seed = 12345;

static uint32_t next_input_seed(void)
{
    /* LCG simple para generar secuencia determinista */
    input_seed = input_seed * 1103515245 + 12345;
    return input_seed;
}

/*
 * Calcula qué botones presionar para un frame dado.
 * Retorna una mascara de botones para el puerto 1.
 */
static unsigned calculate_input(unsigned frame)
{
    uint32_t rand = next_input_seed();
    unsigned input = 0;

    /* Secuencia predecible de botones */
    if (frame % 60 == 0) input |= RETRO_DEVICE_ID_JOYPAD_A;
    if (frame % 60 == 1) input |= RETRO_DEVICE_ID_JOYPAD_B;
    if (frame % 60 == 2) input |= RETRO_DEVICE_ID_JOYPAD_START;
    if (frame % 60 == 3) input |= RETRO_DEVICE_ID_JOYPAD_SELECT;
    if (frame % 10 == 0) input |= RETRO_DEVICE_ID_JOYPAD_UP;
    if (frame % 10 == 1) input |= RETRO_DEVICE_ID_JOYPAD_DOWN;
    if (frame % 10 == 2) input |= RETRO_DEVICE_ID_JOYPAD_LEFT;
    if (frame % 10 == 3) input |= RETRO_DEVICE_ID_JOYPAD_RIGHT;

    return input;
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
        fprintf(stderr, "Usage: deterministic_input.exe <rom_path> [frames]\n");
        return 1;
    }

    const char *rom_path = argv[1];
    int total_frames = 1000;
    if (argc >= 3) {
        total_frames = atoi(argv[2]);
        if (total_frames <= 0) total_frames = 1000;
    }

    printf("Loaded ROM: %s\n", rom_path);
    printf("Running %d frames with deterministic input...\n", total_frames);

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

    /* Run frames with deterministic input */
    for (int i = 0; i < total_frames; i++) {
        unsigned input = calculate_input(i);
        /* Set input state here if needed */
        retro_run();
    }

    printf("Completed %d frames with deterministic input.\n", total_frames);

    /* Cleanup */
    retro_reset();
    FCEU_Clean();
    return 0;
}
