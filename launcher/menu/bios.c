// See bios.h.
#define _GNU_SOURCE
#include "bios.h"
#include "menu_i.h"
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

enum { MB = 1 << 20, ENTRY = 16 };
static const char *const cards[] = {"/data/roms", "/run/sd2/roms"};

// As LoadBiosVersion() and IsConsoleBIOS() in the core (pcsx2/ps2/BiosTools.cpp)
int bios_good(const char *path) {
    int fd = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK), ok = 0; struct stat st; uint8_t *d = NULL; if (fd < 0) return 0;
    if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size >= 4 * MB && st.st_size <= 8 * MB && (d = malloc(st.st_size))) {
        size_t size = st.st_size, got = 0, p = 0, at = 0; ssize_t r;
        while (got < size && (r = read(fd, d + got, size - got)) > 0) got += r;
        if (got == size) {
            char zone[2] = "", stamp[16] = ""; int version = 0;
            while (p + ENTRY <= size && memcmp(d + p, "RESET", 6)) p += ENTRY;
            for (; p + ENTRY <= size && d[p] && memchr(d + p, 0, 10); p += ENTRY) {
                uint32_t len = d[p + 12] | d[p + 13] << 8 | d[p + 14] << 16 | (uint32_t)d[p + 15] << 24;
                if (!strcmp((char *)d + p, "EXTINFO") && at + 16 + 15 <= size) memcpy(stamp, d + at + 16, 15);
                if (!strcmp((char *)d + p, "ROMVER") && at + 14 <= size) { memcpy(zone, d + at + 4, 2); version = 1; }
                at += ((size_t)len + 15) & ~(size_t)15;
            }
            ok = version && !(zone[0] == 'T' && zone[1] == 'Z') && strcmp(stamp, "20111012-094243");
        }
    }
    free(d); close(fd); return ok;
}
static int is_name(const char *f) {                                     // as bios_next() in gopts.h, without the shadow files of macOS
    const char *ext = strrchr(f, '.'); return *f != '.' && ext && !strcasecmp(ext, ".bin") && !strpbrk(f, "\r\n\"") && strlen(f) < 240;
}
static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
static void names(struct list *l, const char *dir) {
    DIR *d = opendir(dir); struct dirent *e; if (!d) return;
    while ((e = readdir(d))) if (is_name(e->d_name)) list_add(l, e->d_name);
    closedir(d); if (l->n) qsort(l->s, l->n, sizeof *l->s, by_name);
}
static int below(const char *dir, const char *want, char *o, size_t n) { // the folder `want` in dir, in any case of letters
    DIR *d = opendir(dir); struct dirent *e; int ok = 0; struct stat st; if (!d) return 0;
    while (!ok && (e = readdir(d))) ok = !strcasecmp(e->d_name, want) && snprintf(o, n, "%s/%s", dir, e->d_name) < (int)n && !stat(o, &st) && S_ISDIR(st.st_mode);
    closedir(d); return ok;
}
static int drop_folder(int card, char *o, size_t n) {
    char roms[400], ps2[700]; snprintf(roms, sizeof roms, "%s%s", root, cards[card]);
    return below(roms, "ps2", ps2, sizeof ps2) && below(ps2, "bios", o, n);
}
static void core_folder(char *o, size_t n) { snprintf(o, n, "%s/system/pcsx2/bios", home); }

void bios_folder(void) {
    for (int i = 0; i < 2; i++) {
        char roms[400], ps2[700], o[1000]; struct stat st; snprintf(roms, sizeof roms, "%s%s", root, cards[i]);
        if (stat(roms, &st) || !S_ISDIR(st.st_mode)) continue;
        if (!below(roms, "ps2", ps2, sizeof ps2)) { snprintf(ps2, sizeof ps2, "%s/ps2", roms); if (mkdir(ps2, 0777)) continue; }
        if (!below(ps2, "bios", o, sizeof o)) { snprintf(o, sizeof o, "%s/bios", ps2); mkdir(o, 0777); }
    }
}
static int copy(const char *from, const char *dir, const char *to) {    // whole or not at all
    char tmp[700], b[65536]; snprintf(tmp, sizeof tmp, "%s/.2wist-bios.new", dir); unlink(tmp);
    int in = open(from, O_RDONLY | O_CLOEXEC), out = in < 0 ? -1 : open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666), ok = out >= 0; ssize_t r = 0;
    while (ok && (r = read(in, b, sizeof b)) > 0) for (ssize_t k = 0; ok && k < r; ) { ssize_t w = write(out, b + k, r - k); if (w <= 0) ok = 0; else k += w; }
    if (r < 0 || (out >= 0 && fsync(out))) ok = 0;
    if (in >= 0) close(in);
    if (out >= 0 && close(out)) ok = 0;
    if (ok && (!bios_good(tmp) || rename(tmp, to))) ok = 0;
    if (!ok) unlink(tmp);
    return ok;
}
static int bring(const char *from, const char *dir, const char *file) {  // 1 = it is there now. A file that is already there is never replaced
    char to[1000]; struct stat st;
    for (int i = 1; i < 10; i++) {
        if (i == 1) snprintf(to, sizeof to, "%s/%s", dir, file);
        else snprintf(to, sizeof to, "%s/%.*s-%d.bin", dir, (int)(strlen(file) - 4), file, i);
        if (lstat(to, &st)) return copy(from, dir, to);
        if (bios_good(to)) return 1;
    }
    return 0;
}
enum bios_state bios_find(char *name, size_t n) {
    char dir[400], from[1000], p[1300], bad[256] = "", stuck[256] = "", good[256] = ""; struct list l = {0};
    core_folder(dir, sizeof dir);
    for (int c = 0; c < 2; c++) if (drop_folder(c, from, sizeof from)) {
        names(&l, from);
        for (int i = 0; i < l.n; i++) {
            snprintf(p, sizeof p, "%s/%s", from, l.s[i]);
            if (!bios_good(p)) { if (!*bad) snprintf(bad, sizeof bad, "%s", l.s[i]); continue; }
            char up[400]; snprintf(up, sizeof up, "%s/system", home); mkdir(up, 0777); snprintf(up, sizeof up, "%s/system/pcsx2", home); mkdir(up, 0777); mkdir(dir, 0777);
            char *to = bring(p, dir, l.s[i]) ? good : stuck; if (!*to) snprintf(to, 256, "%s", l.s[i]);
        }
        list_free(&l); l = (struct list){0};
    }
    names(&l, dir);
    for (int i = 0; i < l.n && !*good; i++) {
        snprintf(p, sizeof p, "%s/%s", dir, l.s[i]); char *to = bios_good(p) ? good : bad; if (!*to) snprintf(to, 256, "%s", l.s[i]);
    }
    list_free(&l);
    snprintf(name, n, "%s", *good ? good : *stuck ? stuck : bad);
    return *good ? BIOS_READY : *stuck ? BIOS_NO_COPY : *bad ? BIOS_BAD : BIOS_NONE;
}
uint64_t bios_look(void) {
    uint64_t h = 1469598103934665603u; char dir[1000], p[1300];
#define MIX(v) (h = (h ^ (uint64_t)(v)) * 1099511628211u)
    for (int c = 0; c < 3; c++) {
        struct list l = {0}; struct stat st;
        if (c == 2) core_folder(dir, sizeof dir); else if (!drop_folder(c, dir, sizeof dir)) continue;
        names(&l, dir);
        for (int i = 0; i < l.n; i++) {
            snprintf(p, sizeof p, "%s/%s", dir, l.s[i]); if (stat(p, &st)) continue;
            for (const char *s = l.s[i]; *s; s++) MIX((uint8_t)*s);
            MIX(c + 1); MIX(st.st_size); MIX(st.st_mtim.tv_sec); MIX(st.st_mtim.tv_nsec);
        }
        list_free(&l);
    }
    return h;
}
