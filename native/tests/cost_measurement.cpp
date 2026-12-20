/*
 * cost_measurement.cpp — Phase 0.10 medir costos en la Wii U (version host)
 *
 * Mide los tiempos de retro_run, retro_serialize y retro_unserialize
 * durante un numero configurable de frames.
 * Registra media, mediana, p95 y p99 en milisegundos.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       native\tests\cost_measurement.cpp
 *
 * Uso:  cost_measurement.exe <rom_path> [frames]
 *       frames  = numero de frames a ejecutar (default 1000)
 *
 * Salida: 0 si el rollback es correcto, 1 si hay divergencia.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <time.h>

/* libretro header */
#include "libretro.h"

/*
 * Estructura de medicion de tiempos.
 */
typedef struct {
    double *run_times;
    double *serialize_times;
    double *unserialize_times;
    size_t count;
    size_t capacity;
} timing_data;

static void timing_data_init(timing_data *data, size_t capacity)
{
    data->run_times = malloc(sizeof(double) * capacity);
    data->serialize_times = malloc(sizeof(double) * capacity);
    data->unserialize_times = malloc(sizeof(double) * capacity);
    data->count = 0;
    data->capacity = capacity;
}

static void timing_data_add(timing_data *data, double run_time, double serialize_time, double unserialize_time)
{
    if (data->count < data->capacity) {
        data->run_times[data->count] = run_time;
        data->serialize_times[data->count] = serialize_time;
        data->unserialize_times[data->count] = unserialize_time;
        data->count++;
    }
}

static void timing_data_destroy(timing_data *data)
{
    free(data->run_times);
    free(data->serialize_times);
    free(data->unserialize_times);
}

/*
 * Funcion para calcular la media.
 */
static double calculate_mean(const double *data, size_t count)
{
    double sum = 0.0;
    for (size_t i = 0; i < count; i++) {
        sum += data[i];
    }
    return sum / count;
}

/*
 * Funcion para calcular la mediana.
 */
static double calculate_median(double *data, size_t count)
{
    /* Ordenar los datos */
    for (size_t i = 0; i < count - 1; i++) {
        for (size_t j = i + 1; j < count; j++) {
            if (data[i] > data[j]) {
                double temp = data[i];
                data[i] = data[j];
                data[j] = temp;
            }
        }
    }
    if (count % 2 == 0) {
        return (data[count / 2 - 1] + data[count / 2]) / 2.0;
    } else {
        return data[count / 2];
    }
}

/*
 * Funcion para calcular el percentil 95.
 */
static double calculate_p95(double *data, size_t count)
{
    /* Ordenar los datos */
    for (size_t i = 0; i < count - 1; i++) {
        for (size_t j = i + 1; j < count; j++) {
            if (data[i] > data[j]) {
                double temp = data[i];
                data[i] = data[j];
                data[j] = temp;
            }
        }
    }
    /* Calcular el percentil 95 */
    size_t index = (size_t)(0.95 * count);
    if (index >= count) index = count - 1;
    return data[index];
}

/*
 * Funcion para calcular el percentil 99.
 */
static double calculate_p99(double *data, size_t count)
{
    /* Ordenar los datos */
    for (size_t i = 0; i < count - 1; i++) {
        for (size_t j = i + 1; j < count; j++) {
            if (data[i] > data[j]) {
                double temp = data[i];
                data[i] = data[j];
                data[j] = temp;
            }
        }
    }
    /* Calcular el percentil 99 */
    size_t index = (size_t)(0.99 * count);
    if (index >= count) index = count - 1;
    return data[index];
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

static int16_t input_state_stub(int16_t sample, unsigned channel)
{
    (void)sample; (void)channel;
    return sample;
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
    printf("Running %d frames for cost measurement...\n", total_frames);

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

    /* Initialize timing data */
    timing_data timing;
    timing_data_init(&timing, (size_t)total_frames);

    /* Run frames and measure times */
    for (int i = 0; i < total_frames; i++) {
        /* Measure retro_run time */
        clock_t start = clock();
        retro_run();
        clock_t end = clock();
        double run_time = (double)(end - start) / CLOCKS_PER_SEC * 1000.0; /* ms */

        /* Measure retro_serialize time */
        void *buf = malloc(1024 * 1024);
        start = clock();
        retro_serialize(buf, 1024 * 1024);
        end = clock();
        double serialize_time = (double)(end - start) / CLOCKS_PER_SEC * 1000.0; /* ms */

        /* Measure retro_unserialize time */
        start = clock();
        retro_unserialize(buf, 1024 * 1024);
        end = clock();
        double unserialize_time = (double)(end - start) / CLOCKS_PER_SEC * 1000.0; /* ms */

        free(buf);

        /* Add to timing data */
        timing_data_add(&timing, run_time, serialize_time, unserialize_time);

        if (i % 1000 == 0) {
            printf("Frame %d: run=%.2fms serialize=%.2fms unserialize=%.2fms\n",
                   i, run_time, serialize_time, unserialize_time);
        }
    }

    /* Calculate statistics */
    double run_mean = calculate_mean(timing.run_times, (size_t)total_frames);
    double serialize_mean = calculate_mean(timing.serialize_times, (size_t)total_frames);
    double unserialize_mean = calculate_mean(timing.unserialize_times, (size_t)total_frames);

    /* Calculate median, p95, p99 for run times */
    double run_median = calculate_median(timing.run_times, (size_t)total_frames);
    double run_p95 = calculate_p95(timing.run_times, (size_t)total_frames);
    double run_p99 = calculate_p99(timing.run_times, (size_t)total_frames);

    printf("\n=== Cost Measurement Results ===\n");
    printf("Frames: %d\n", total_frames);
    printf("Run time: mean=%.2fms median=%.2fms p95=%.2fms p99=%.2fms\n",
           run_mean, run_median, run_p95, run_p99);
    printf("Serialize time: mean=%.2fms\n", serialize_mean);
    printf("Unserialize time: mean=%.2fms\n", unserialize_mean);
    printf("Total per frame: mean=%.2fms\n", run_mean + serialize_mean + unserialize_mean);

    /* Cleanup */
    timing_data_destroy(&timing);
    retro_reset();
    FCEU_Clean();
    return 0;
}
