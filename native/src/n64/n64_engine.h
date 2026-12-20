#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* Called on the N64 CPU thread at every VI. Return nonzero to end play. */
    int (*on_vi)(void *user, unsigned vi, uint32_t ports[4]);
    /* Rumble changes can arrive on the CPU thread. */
    void (*on_rumble)(void *user, int port, int enabled);
    /* Startup progress is published without filesystem access. */
    void (*on_stage)(void *user, unsigned stage);
    void *user;
} N64EngineHost;

typedef struct {
    const char *mount, *config, *saves, *states, *shaders, *logs;
} N64EnginePaths;

#ifdef RETROU_PROFILE_AUTORUN
/* Observe physical A for the diagnostic without sending it to the ROM. */
void n64_profile_mark_button(int held);
#endif

/* Run on a worker pinned to OSGetCodegenCore(), after RetroU releases GX2.
 * The directories and strings must remain valid until this call returns. */
int n64_engine_play(const char *rom_path, const N64EnginePaths *paths, const N64EngineHost *host);
/* Safe to call from RetroU's UI/ProcUI thread. */
void n64_engine_request_stop(void);
/* Configure before startup or from the emulation thread at a VI boundary. */
void n64_engine_set_rumble(int port, int allowed);

typedef struct { uint32_t address; uint16_t value; } N64CheatCode;
/* Publish between games or while the emulation thread is paused in HOME. */
void n64_engine_set_cheats(const N64CheatCode *codes, unsigned count);

#ifdef __cplusplus
}
#endif
