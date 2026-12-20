#pragma once

#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>

/* Rotate once per new log session. Stop on I/O failure so the newest
 * existing log is still available for append. */
static inline int retrou_rotate_log(const char *path)
{
    struct stat current;
    if (stat(path, &current) != 0) return errno == ENOENT ? 0 : -1;
#if defined(_MSC_VER)
    if ((current.st_mode & _S_IFMT) != _S_IFREG) return -1;
#else
    if (!S_ISREG(current.st_mode)) return -1;
#endif
    char previous[512], oldest[512];
    int n = snprintf(previous, sizeof(previous), "%s.1", path);
    if (n < 0 || (size_t)n >= sizeof(previous)) return -1;
    n = snprintf(oldest, sizeof(oldest), "%s.2", path);
    if (n < 0 || (size_t)n >= sizeof(oldest)) return -1;
    if (remove(oldest) != 0 && errno != ENOENT) return -1;
    if (rename(previous, oldest) != 0 && errno != ENOENT) return -1;
    if (rename(path, previous) != 0 && errno != ENOENT) return -1;
    return 0;
}
