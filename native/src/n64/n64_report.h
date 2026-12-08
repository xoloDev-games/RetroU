#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* The caller owns the paths and must keep them valid until n64_report_close(). */
int n64_report_open(const char *config, const char *logs, const char *shaders);
void n64_report_close(void);

#ifdef __cplusplus
}
#endif
