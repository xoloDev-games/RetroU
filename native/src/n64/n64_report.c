#include "n64_report.h"
#include "../retrou_log_rotation.h"

#include <coreinit/mutex.h>
#include <coreinit/time.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static OSMutex s_lock;
static int s_ready;
static FILE *s_file;
static const char *s_config, *s_logs, *s_shaders;

int n64_report_open(const char *config, const char *logs, const char *shaders)
{
    char path[512];
    int length = snprintf(path, sizeof(path), "%s/retrou_n64.log", logs);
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
    const bool saved = s_file && fflush(s_file) == 0;
    OSUnlockMutex(&s_lock);
    return saved;
}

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
