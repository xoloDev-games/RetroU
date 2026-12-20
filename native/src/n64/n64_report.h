#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* The caller owns the paths and must keep them valid until n64_report_close(). */
int n64_report_open(const char *config, const char *logs, const char *shaders);
void n64_report_close(void);
#ifdef RETROU_PROFILE_GX2
void n64_report_capture_begin(void);
void n64_report_capture_end(void);
#endif

#ifdef __cplusplus
}
#endif
