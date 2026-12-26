#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Release bridge allocations after the N64 graphics thread stops. */
void n64_video_release();

typedef struct {
    int selected;
    int page; /* 0: main, 1: save, 2: load, 3: controls, 4: loading, 5: game options, 9: cheats, 10: restarting */
    int slot;
    int state_error;
    int thumbnail_generation;
    char toast[128];
    int cheat_count, cheat_selected, cheat_error;
    char cheat_lines[6][160];
    int control_port;
    int control_row;
    int capture;
    int map_device;
    float pad_spots[18][3];
    int capture_seconds;
    int devices[4];
    unsigned connected_devices;
    int order_joined, order_needed, profile_slot;
    char device_labels[4][64];
    char status[96], rumble_label[64];
    char rom_title[96];
    int online_mode; /* 0 local, 1 host, 2 guest */
    char item_labels[8][64];
    char online_title[64];
    char online_lines[8][128];
    int online_line_count;
    int online_selected;
    char online_hint[96];
    char control_lines[18][96];
    const uint16_t *slot_thumbnails[4];
    int output_mode;
    uint8_t background_top[4];
    uint8_t background[4];
    uint8_t accent[4];
} N64MenuView;

/* Synchronous graphics-thread calls while the N64 CPU is paused at a VI. */
int n64_video_menu_show(const N64MenuView *view);
/* UI-thread safe; presentation reads one coherent aspect/scale pair per frame. */
void n64_video_set_options(int aspect, int scale);
void n64_video_set_quality(int filter, int edges, int sharpness, int anisotropy, int crt);
unsigned n64_video_quality(void);
void n64_video_menu_hide(void);
/* Serialize UI submissions with engine graphics reset/state restore. */
void n64_video_state_restore_begin(void);
void n64_video_state_restore_end(void);
void n64_video_capture_thumb(uint16_t *pixels); /* 160 x 120 RGB565 */

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
void n64_video_begin_loading(void);
void n64_video_end_loading(void);
#ifdef __cplusplus
}
#endif
