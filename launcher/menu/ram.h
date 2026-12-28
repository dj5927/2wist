// Device-wide RAM for the dashboard. MemAvailable includes reclaimable cache.
#ifndef TWIST_RAM_H
#define TWIST_RAM_H
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static inline long ram_field(const char *s, const char *key) {
    const size_t len = strlen(key);
    while (*s) {
        const char *end = strchr(s, '\n');
        if (!end) break;  // an incomplete line at the read boundary
        if (!strncmp(s, key, len)) {
            long value;
            int n = 0;
            if (sscanf(s + len, " %ld kB%n", &value, &n) == 1 && n && s + len + n == end)
                return value;
            return -1;
        }
        s = end + 1;
    }
    return -1;
}

static inline void ram_sample(int fd, long *used, long *total) {
    char buf[1024];
    *used = *total = -1;
    ssize_t n = fd < 0 ? -1 : pread(fd, buf, sizeof buf - 1, 0);
    if (n <= 0) return;
    buf[n] = 0;
    long all = ram_field(buf, "MemTotal:"), avail = ram_field(buf, "MemAvailable:");
    if (all <= 0 || avail < 0 || avail > all) return;
    *total = all;
    *used = all - avail;
}
#endif
