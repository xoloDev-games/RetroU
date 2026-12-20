/* RetroU64: where the graphics core is, for the player's watchdog. Each mark
 * stores the file and line it is on; a hang shows the last one passed. */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
extern volatile const char *retrou64_at_file;
extern volatile int retrou64_at_line;
extern volatile unsigned retrou64_vi_w, retrou64_vi_h; /* the VI size VI_UpdateSize last worked out */
#ifdef __cplusplus
}
#endif
#define RETROU64_AT() (retrou64_at_file = __FILE__, retrou64_at_line = __LINE__)
