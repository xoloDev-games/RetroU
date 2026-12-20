#include "n64_report.h"
#include "../retrou_log_rotation.h"

#include <coreinit/mutex.h>
#include <coreinit/time.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static const char *s_config, *s_logs, *s_shaders;

#if defined(RETROU_VR4300_DIAGNOSTIC) || defined(RETROU_RSP_SYNC_DIAGNOSTIC)
static OSMutex s_lock;
static int s_ready;
static FILE *s_file;

#ifdef RETROU_PROFILE_GX2
static char s_capture[64 * 1024];
static size_t s_capture_length;
static unsigned s_capture_dropped;
static bool s_capturing;

void n64_report_capture_begin(void)
{
    OSLockMutex(&s_lock);
    s_capture_length = 0;
    s_capture_dropped = 0;
    s_capturing = true;
    OSUnlockMutex(&s_lock);
}

void n64_report_capture_end(void)
{
    OSLockMutex(&s_lock);
    s_capturing = false;
    const size_t written = fwrite(s_capture, 1, s_capture_length, s_file);
    fprintf(s_file, "RETRO-RDP engine_log=memory bytes=%zu written=%zu dropped=%u\n",
            s_capture_length, written, s_capture_dropped);
    OSUnlockMutex(&s_lock);
}
#endif

int n64_report_open(const char *config, const char *logs, const char *shaders)
{
    char path[512];
#ifdef RETROU_VR4300_DIAGNOSTIC
    const char *name = "vr4300-test.log";
#elif defined(RETROU_PROFILE_GFX_WAIT_CAP)
    const char *name = "retrordp-waitcap.log";
#elif defined(RETROU_PROFILE_GX2)
    const char *name = "retrordp-profile.log";
#else
    const char *name = "multicore-profile.log";
#endif
    int length = snprintf(path, sizeof(path), "%s/%s", logs, name);
    if (length < 0 || (size_t)length >= sizeof(path)) return -1;
    if (!s_ready) {
        OSInitMutex(&s_lock);
        s_ready = 1;
    }
    OSLockMutex(&s_lock);
    if (s_file) {
        fclose(s_file);
        s_file = NULL;
    }
    retrou_rotate_log(path);
    s_file = fopen(path, "a");
    s_config = s_file ? config : NULL;
    s_logs = s_file ? logs : NULL;
    s_shaders = s_file ? shaders : NULL;
    if (s_file)
        setvbuf(s_file, NULL, _IONBF, 0);
    OSUnlockMutex(&s_lock);
    return s_file ? 0 : -1;
}

void n64_report_close(void)
{
    if (!s_ready)
        return;
    OSLockMutex(&s_lock);
    if (s_file) {
        fclose(s_file);
        s_file = NULL;
    }
    s_config = s_logs = s_shaders = NULL;
    OSUnlockMutex(&s_lock);
}

void report_line(const char *fmt, ...)
{
    if (!s_ready || !fmt)
        return;
    char line[768];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    OSLockMutex(&s_lock);
    if (s_file) {
#ifdef RETROU_PROFILE_GX2
        if (s_capturing) {
            const size_t length = strlen(line);
            if (length + 1 <= sizeof(s_capture) - s_capture_length) {
                memcpy(s_capture + s_capture_length, line, length);
                s_capture_length += length;
                s_capture[s_capture_length++] = '\n';
            } else {
                ++s_capture_dropped;
            }
            OSUnlockMutex(&s_lock);
            return;
        }
#endif
        fputs(line, s_file);
        fputc('\n', s_file);
    }
    OSUnlockMutex(&s_lock);
}

bool report_save(void)
{
    if (!s_ready)
        return false;
    OSLockMutex(&s_lock);
#ifdef RETROU_PROFILE_GX2
    if (s_capturing) {
        OSUnlockMutex(&s_lock);
        return false;
    }
#endif
    const bool saved = s_file && fflush(s_file) == 0;
    OSUnlockMutex(&s_lock);
    return saved;
}
#else
int n64_report_open(const char *config, const char *logs, const char *shaders)
{
    (void)logs;
    s_config = config;
    s_shaders = shaders;
    return 0;
}

void n64_report_close(void)
{
    s_config = s_shaders = NULL;
}

void report_line(const char *fmt, ...) { (void)fmt; }
bool report_save(void) { return false; }
#endif

const char *report_sd_root(void)
{
    return s_config;
}

const char *report_log_directory(void) { return s_logs; }
const char *report_shader_directory(void) { return s_shaders; }
int report_rotate_log(const char *path) { return retrou_rotate_log(path); }

double report_now_us(void)
{
    return (double)OSTicksToMicroseconds(OSGetSystemTime());
}
