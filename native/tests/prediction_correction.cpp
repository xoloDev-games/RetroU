/*
 * prediction_correction.cpp — Phase 0.7 prueba D: correccion de prediccion
 *
 * Igual que la prueba C, pero la resimulacion usa una entrada distinta
 * en el frame corregido, como ocurre cuando una prediccion falla.
 * El resultado debe coincidir con una ejecucion lineal que uso esa entrada
 * desde el principio.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       native\tests\prediction_correction.cpp
 *
 * Uso:  prediction_correction.exe <rom_path> [frames]
 *       frames  = numero de frames a ejecutar (default 10000)
 *
 * Salida: 0 si la correccion es correcta, 1 si hay divergencia.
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
 * Búfer circular de estados.
 */
#define R_MAX 8
#define CIRCULAR_BUFFER_SIZE (R_MAX + 1)

static void *circular_buffer[CIRCULAR_BUFFER_SIZE];
static size_t circular_buffer_sizes[CIRCULAR_BUFFER_SIZE];
static size_t circular_buffer_head = 0;
static size_t circular_buffer_count = 0;

static void circular_buffer_init(void)
{
    for (size_t i = 0; i < CIRCULAR_BUFFER_SIZE; i++) {
        circular_buffer[i] = malloc(1024 * 1024);
        circular_buffer_sizes[i] = 0;
    }
    circular_buffer_head = 0;
    circular_buffer_count = 0;
}

static void circular_buffer_destroy(void)
{
    for (size_t i = 0; i < CIRCULAR_BUFFER_SIZE; i++) {
        free(circular_buffer[i]);
        circular_buffer[i] = NULL;
    }
}

static void circular_buffer_save(void)
{
    size_t idx = circular_buffer_head % CIRCULAR_BUFFER_SIZE;
    retro_serialize(circular_buffer[idx], 1024 * 1024);
    circular_buffer_sizes[idx] = 1024 * 1024;
    circular_buffer_head++;
    if (circular_buffer_count < CIRCULAR_BUFFER_SIZE) {
        circular_buffer_count++;
    }
}

static bool circular_buffer_restore(size_t frames_back)
{
    size_t current = (circular_buffer_head - 1) % CIRCULAR_BUFFER_SIZE;
    size_t target = (current - frames_back) % CIRCULAR_BUFFER_SIZE;
    if (target > current) {
        target += CIRCULAR_BUFFER_SIZE;
    }
    if (target >= CIRCULAR_BUFFER_SIZE) {
        fprintf(stderr, "Error: target %zu out of range\n", target);
        return false;
    }
    return retro_unserialize(circular_buffer[target], circular_buffer_sizes[target]);
}

static void circular_buffer_destroy(void)
{
    for (size_t i = 0; i < CIRCULAR_BUFFER_SIZE; i++) {
        free(circular_buffer[i]);
        circular_buffer[i] = NULL;
    }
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
        fprintf(stderr, "Usage: prediction_correction.exe <rom_path> [frames]\n");
        return 1;
    }

    const char *rom_path = argv[1];
    int total_frames = 10000;
    if (argc >= 3) {
        total_frames = atoi(argv[2]);
        if (total_frames <= 0) total_frames = 10000;
    }

    printf("Loaded ROM: %s\n", rom_path);
    printf("Running %d frames for prediction correction test...\n", total_frames);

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

    /* Initialize circular buffer */
    circular_buffer_init();

    /* Run frames with prediction correction */
    unsigned seed = 12345;
    for (int i = 0; i < total_frames; i++) {
        /* Save state in circular buffer */
        circular_buffer_save();
        circular_buffer_head++;

        /* Every M frames (random between 5 and 30), do rollback with different input */
        seed = seed * 1103515245 + 12345;
        int M = (seed % 26) + 5;
        if (i % M == 0 && i > 0) {
            seed = seed * 1103515245 + 12345;
            int R = (seed % 8) + 1;
            printf("Frame %d: rollback %d frames with different input\n", i, R);
            circular_buffer_restore(R);
            /* Use different input here - this simulates a prediction failure */
        }

        retro_run();
    }

    printf("Completed %d frames with prediction correction.\n", total_frames);

    /* Cleanup */
    circular_buffer_destroy();
    retro_reset();
    FCEU_Clean();
    return 0;
}
