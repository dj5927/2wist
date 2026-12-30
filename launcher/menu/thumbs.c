// Small covers. See thumbs.h.
#define _GNU_SOURCE
#include "thumbs.h"
#include "cover.h"
#include "menu_i.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

enum { PLACES = 40, WANTS = 32 };                                       // more places than wants: what is in sight is never thrown out
struct ask { int place; char path[COVER_PATH]; };
struct told { int place, ok; };
struct place { char path[COVER_PATH]; int there; uint32_t used; picture p; };
static struct place places[PLACES]; static uint32_t tick;
static struct { char busy[COVER_PATH]; } *sh; static size_t sh_size; static int W, H;       // shared: the file being read, then the pictures
static char wants[WANTS][COVER_PATH]; static int n_wants, n_seen, asked = -1, deaths;       // the first n_seen wants are in sight; asked = the place that is being filled
static pid_t child; static int to = -1, from = -1;
#define PIXELS(i) ((uint32_t *)(void *)((uint8_t *)sh + 4096) + (size_t)(i) * W * H)

static void work(int in, int out) {
    struct ask a;
    while (read(in, &a, sizeof a) == (ssize_t)sizeof a) {
        a.path[COVER_PATH - 1] = 0; alarm(20); strcpy(sh->busy, a.path);
        struct told t = {a.place, cover_small(a.path, PIXELS(a.place), W, H)};
        *sh->busy = 0; alarm(0); if (write(out, &t, sizeof t) != (ssize_t)sizeof t) break;
    }
    _exit(0);
}
static int start(void) {
    int in[2], out[2]; if (deaths > 20) return 0;
    if (pipe2(in, O_CLOEXEC)) return 0;
    if (pipe2(out, O_CLOEXEC)) { close(in[0]); close(in[1]); return 0; }
    pid_t me = getpid(); child = fork();
    if (!child) {
        prctl(PR_SET_PDEATHSIG, SIGKILL); if (getppid() != me) _exit(0);
        prctl(PR_SET_NAME, "2wist:small"); signal(SIGTERM, SIG_DFL); signal(SIGINT, SIG_IGN); signal(SIGHUP, SIG_DFL); signal(SIGUSR1, SIG_IGN);
        cover_helper(in[0], out[1]); if (setpriority(PRIO_PROCESS, 0, 5)) {}
        work(in[0], out[1]);
    }
    close(in[0]); close(out[1]);
    if (child < 0) { child = 0; close(in[1]); close(out[0]); return 0; }
    to = in[1]; from = out[0]; fcntl(to, F_SETFL, O_NONBLOCK); fcntl(from, F_SETFL, O_NONBLOCK); return 1;
}
static void ended(void) {
    if (to >= 0) close(to);
    if (from >= 0) close(from);
    to = from = asked = -1; if (child > 0) { kill(child, SIGKILL); while (waitpid(child, NULL, 0) < 0 && errno == EINTR) {} }
    child = 0;
}
void thumbs_close(void) { ended(); if (sh) munmap(sh, sh_size); sh = NULL; W = H = n_wants = n_seen = deaths = 0; memset(places, 0, sizeof places); }
void thumbs_begin(int w, int h) {
    n_wants = n_seen = 0; if (sh && w == W && h == H) return;
    int d = deaths; thumbs_close(); deaths = d; if (w < 8 || h < 8) return;
    size_t n = 4096 + (size_t)w * h * 4 * PLACES; void *p = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); if (p == MAP_FAILED) return;
    sh = p; sh_size = n; W = w; H = h; for (int i = 0; i < PLACES; i++) places[i].p = (picture){w, h, PIXELS(i)};
}
static struct place *find(const char *path) { for (int i = 0; i < PLACES; i++) if (*places[i].path && !strcmp(places[i].path, path)) return &places[i]; return NULL; }
const picture *thumb(const char *path, int ahead) {
    if (!sh || !*path) return NULL;
    struct place *p = find(path); if (p && p->there) { p->used = ++tick; return &p->p; }
    if (n_wants < WANTS) { snprintf(wants[n_wants++], COVER_PATH, "%s", path); if (!ahead) n_seen = n_wants; }
    return NULL;
}
void thumbs_go(void) {
    if (!sh || asked >= 0) return;
    for (int i = 0; i < n_wants; i++) {
        struct place *p = &places[0], *is = find(wants[i]); if (!*wants[i] || (is && is->there)) continue;
        for (int k = 1; k < PLACES; k++) if (places[k].used < p->used) p = &places[k];
        if (to < 0 && !start()) return;
        struct ask a = {.place = (int)(p - places)}; memcpy(a.path, wants[i], COVER_PATH);
        if (write(to, &a, sizeof a) != (ssize_t)sizeof a) return;
        memcpy(p->path, a.path, COVER_PATH); p->there = 0; p->used = ++tick; asked = a.place; return;
    }
}
int thumbs_fd(void) { return from; }
int thumbs_busy(void) { return asked >= 0; }
int thumbs_read(void) {
    struct told t = {0, 0}; if (from < 0) return 0;
    ssize_t n = read(from, &t, sizeof t); if (n < 0 && (errno == EAGAIN || errno == EINTR)) return 0;
    struct place *p = asked >= 0 ? &places[asked] : NULL;
    if (n != (ssize_t)sizeof t) { t.ok = 0; deaths++; ended(); }         // it died over this file
    asked = -1; if (!p) return 0;
    int seen = !*p->path;                                               // forgotten while it was being made: look again
    for (int i = 0; i < n_wants; i++) if (!strcmp(wants[i], p->path)) { seen |= i < n_seen; if (!t.ok) *wants[i] = 0; }        // a broken one is not asked for again
    if (*p->path && t.ok) p->there = 1;
    else { if (*p->path) { seen = 1; fprintf(stderr, "2wist-menu: this cover cannot be read: %s\n", p->path); cover_bad(p->path); } *p->path = 0; p->there = 0; p->used = 0; }
    thumbs_go(); return seen;
}
void thumbs_forget(const char *path) { for (int i = 0; i < PLACES; i++) if (!path || !strcmp(places[i].path, path)) { *places[i].path = 0; places[i].there = 0; if (i != asked) places[i].used = 0; } }
