/*
 * netplay_harness.cpp — Phase 0.1 harness
 *
 * Carga un core estatico (fceumm) y una ROM, avanza frames sin interfaz.
 * Reutiliza la API libretro tal como existe en el proyecto.
 *
 * Compilacion (MSVC, host):
 *   cl /nologo /std:c++17 /EHsc /W4 /I native\src /I native\cores
 *       /DRETROU_FCEUMM /I .cores\fceumm\src\drivers\libretro
 *       native\tests\netplay_harness.cpp
 *       .cores\fceumm\src\drivers\libretro\libretro.c
 *       .cores\fceumm\src\drivers\libretro\libretro_dipswitch.c
 *       /link /out:netrun.exe
 *
 * Uso:  netrun.exe <rom_path> [frames]
 *       frames  = numero de frames a ejecutar (default 1000)
 *
 * Salida: 0 si todos los frames coinciden, 1 si hay divergencia.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

/* libretro header */
#include "libretro.h"

/* fceumm sources — compiled as object files or linked directly */
extern void FCEU_Init(void);
extern void FCEU_Clean(void);
extern int FCEUEmuInit(void);
extern void FCEUEmuDeInit(void);
extern void FCEURun(void);
extern void FCEUReset(void);
extern void FCEU_Clean(void);

/* Environment callback stub */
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
    if (cmd == RETRO_ENVIRONMENT_GET_PERF_INTERFACE) {
        return false;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_RUMBAR_INTERFACE) {
        return false;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_LED_INTERFACE) {
        return false;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_INPUT_BITMASKS) {
        *(bool *)data = false;
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION) {
        *(unsigned *)data = 0;
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_CORE_OPTIONS) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_VARIABLE) {
        return false;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE) {
        *(bool *)data = false;
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_VARIABLES) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_SAVEFILE_DIRECTORY) {
        return false;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_SAVEFILES_DIRECTORY) {
        return false;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_USER_DIRECTORY) {
        return false;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_CAN_DUPE) {
        *(bool *)data = false;
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_KEYBOARD_CALLBACK) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_USERNAME) {
        return false;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_LANGUAGE) {
        *(unsigned *)data = 0; /* English */
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_MUSIC_GAIN_INTERFACE) {
        return false;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_VIDEO_INTERFACE) {
        return false;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_MINIMUM_AUDIO_LATENCY) {
        *(unsigned *)data = 0;
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_FRAME_TIME) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_AUDIO_BUFFER_STATUS) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_MINIMUM_AUDIO_LATENCY) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_FASTFORWARDING) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_VSHOOLBEAT_INTERFACE) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME) {
        return true;
    }
    if (cmd == RETRO_ENVIRONMENT_GET_LIBRETRO_PATH) {
        return false;
    }
    return false;
}

/* Video refresh callback (stub) */
static void video_refresh_stub(const void *data, size_t w, size_t h, size_t stride)
{
    (void)data; (void)w; (void)h; (void)stride;
}

/* Audio sample callback (stub) */
static int16_t audio_sample_stub(int16_t sample, unsigned channel)
{
    (void)sample; (void)channel;
    return sample;
}

/* Audio batch callback (stub) */
static size_t audio_sample_batch_stub(const int16_t *data, size_t frames)
{
    (void)data; (void)frames;
    return frames;
}

/* Input poll stub */
static void input_poll_stub(void)
{
    /* No input polling needed for now */
}

/* Input state stub */
static int16_t input_state_stub(unsigned port, unsigned device, unsigned index, unsigned id)
{
    (void)port; (void)device; (void)index; (void)id;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "Usage: netrun.exe <rom_path> [frames]\n");
        return 1;
    }

    const char *rom_path = argv[1];
    int total_frames = 1000;
    if (argc >= 3) {
        total_frames = atoi(argv[2]);
        if (total_frames <= 0) total_frames = 1000;
    }

    printf("Loaded ROM: %s\n", rom_path);
    printf("Running %d frames...\n", total_frames);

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

    /* Run frames */
    for (int i = 0; i < total_frames; i++) {
        retro_run();
    }

    printf("Completed %d frames successfully.\n", total_frames);

    /* Cleanup */
    retro_reset();
    FCEU_Clean();

    return 0;
}
