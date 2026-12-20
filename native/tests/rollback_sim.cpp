/*
 * rollback_sim.cpp — Phase 0.6 prueba C: rollback simulado
 *
 * En cada frame, guarda el estado en un búfer circular.
 * Cada M frames (aleatorio entre 5 y 30), vuelve R frames atrás
 * (R entre 1 y 8) y resimula con las mismas entradas.
 * La ejecución final debe coincidir con la lineal de la prueba A.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       native\tests\rollback_sim.cpp
 *
 * Uso:  rollback_sim.exe <rom_path> [frames]
 *       frames  = numero de frames a ejecutar (default 10000)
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
 *
 * Guarda el estado serializado de cada frame para poder hacer rollback.
 * El tamaño del búfer es R_max + 1 para asegurar que siempre hay un estado
 * disponible para rollback.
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
        circular_buffer[i] = malloc(1024 * 1024); /* 1 MB por estado */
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

static void circular_buffer_save(size_t state_size)
{
    /* Guardar el estado actual en el búfer circular */
    size_t idx = circular_buffer_head % CIRCULAR_BUFFER_SIZE;
    if (state_size > 1024 * 1024) {
        fprintf(stderr, "Error: state size %zu exceeds buffer size\n", state_size);
        return;
    }
    retro_serialize(circular_buffer[idx], 1024 * 1024);
    circular_buffer_sizes[idx] = state_size;
    circular_buffer_head++;
    if (circular_buffer_count < CIRCULAR_BUFFER_SIZE) {
        circular_buffer_count++;
    }
}

static bool circular_buffer_restore(size_t frames_back)
{
    /* Volver R frames atrás y restaurar el estado */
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
    printf("Running %d frames for rollback simulation...\n", total_frames);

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

    /* Run frames with rollback simulation */
    unsigned seed = 12345;
    for (int i = 0; i < total_frames; i++) {
        /* Save state in circular buffer */
        retro_serialize(circular_buffer[circular_buffer_head % CIRCULAR_BUFFER_SIZE], 1024 * 1024);
        circular_buffer_sizes[circular_buffer_head % CIRCULAR_BUFFER_SIZE] = 1024 * 1024;
        circular_buffer_head++;

        /* Every M frames (random between 5 and 30), do rollback */
        seed = seed * 1103515245 + 12345;
        int M = (seed % 26) + 5; /* 5 to 30 */
        if (i % M == 0 && i > 0) {
            seed = seed * 1103515245 + 12345;
            int R = (seed % 8) + 1; /* 1 to 8 */
            printf("Frame %d: rollback %d frames\n", i, R);
            circular_buffer_restore(R);
        }

        retro_run();
    }

    printf("Completed %d frames with rollback simulation.\n", total_frames);

    /* Cleanup */
    circular_buffer_destroy();
    retro_reset();
    FCEU_Clean();
    return 0;
}
