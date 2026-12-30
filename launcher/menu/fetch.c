// Covers from the net: only when the player starts it or has switched it on. A process of its own goes through the numbers one after
// the other, with the system's curl. It tells the list with one line for each: "+" there, "-" the site does not have it, "?" not this
// time, and at the end "N" no connection, "C" no curl, "R" cannot save. Everything is on the card before the list hears of it, so that
// the list itself never waits for the card. Nothing but the game's number leaves the handheld.
#define _GNU_SOURCE
#include "cover.h"
#include "menu_i.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

enum { COVER_MAX = 3 << 20, TIME_LIMIT = 10 };                          // bytes, seconds
int fetch_state, fetch_all, fetch_n, fetch_got;
static pid_t pid; static int from = -1; static char line[64];

static int curl(const char *url, const char *file, int *code) {         // curl's own exit code, or -1
    int p[2], st = 0; char b[32] = ""; size_t n = 0; if (pipe2(p, O_CLOEXEC)) return -1;
    pid_t c = fork();
    if (!c) {
        prctl(PR_SET_PDEATHSIG, SIGKILL); struct rlimit r = {COVER_MAX, COVER_MAX}; setrlimit(RLIMIT_FSIZE, &r);
        char tl[12], fs[16]; snprintf(tl, sizeof tl, "%d", TIME_LIMIT); snprintf(fs, sizeof fs, "%d", COVER_MAX);
        int null = open("/dev/null", O_RDWR); dup2(null, 0); dup2(p[1], 1); dup2(null, 2);
        execlp("curl", "curl", "-q", "-g", "-s", "--proto", !strncmp(url, "http:", 5) ? "=http" : "=https", "--max-time", tl, "--max-filesize", fs, "-o", file, "-w", "%{http_code}", url, (char *)NULL);
        _exit(127);
    }
    close(p[1]); for (ssize_t k; c > 0 && n < sizeof b - 1 && ((k = read(p[0], b + n, sizeof b - 1 - n)) > 0 || (k < 0 && errno == EINTR)); ) if (k > 0) n += k;
    close(p[0]); while (c > 0 && waitpid(c, &st, 0) < 0 && errno == EINTR) {}
    *code = atoi(b); return c > 0 && WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
static void tell(int out, char what, const char *number) { char l[32]; int n = snprintf(l, sizeof l, "%c%s\n", what, number); if (write(out, l, n) != n) _exit(0); }
static int jpeg_begin(const char *path) { uint8_t b[2] = {0}; int fd = open(path, O_RDONLY | O_CLOEXEC), ok = fd >= 0 && read(fd, b, 2) == 2 && b[0] == 0xff && b[1] == 0xd8; if (fd >= 0) close(fd); return ok; }
static void work(const struct list *l, int out) {
    const char *site = getenv("TWIST_COVERS"); char dir[400], part[440], file[440], url[600]; int bad = 0, met = 0; if (!site || !*site) site = "https://raw.githubusercontent.com/xlenore/ps2-covers/main/covers/default";
    snprintf(dir, sizeof dir, "%s/covers", home); mkdir(dir, 0755); snprintf(dir, sizeof dir, "%s/covers/got", home); mkdir(dir, 0755); snprintf(part, sizeof part, "%s/new.part", dir);
    for (int i = 0; i < l->n; i++) {
        int code = 0, fd = open(part, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644); if (fd < 0) { tell(out, 'R', ""); return; }
        close(fd); snprintf(url, sizeof url, "%s/%s.jpg", site, l->s[i]); int e = curl(url, part, &code);
        if (e == 127) { unlink(part); tell(out, 'C', ""); return; }
        if (e == 23) { unlink(part); tell(out, 'R', ""); return; }      // curl could not write
        if (!e && code == 404) { bad = 0; met = 1; cover_none_save(l->s[i]); tell(out, '-', l->s[i]); continue; }
        if (!e && code == 200 && picture_file_ok(part)) {
            snprintf(file, sizeof file, "%s/%s.jpg", dir, l->s[i]); fd = open(part, O_RDONLY | O_CLOEXEC); int ok = fd >= 0 && !fsync(fd); if (fd >= 0) close(fd);
            if (!ok || rename(part, file)) { unlink(part); tell(out, 'R', ""); return; }
            bad = 0; met = 1; tell(out, '+', l->s[i]); continue;
        }
        // No good picture. A broken one, or one that is too large (63), is still an answer of the site; a sign-in page or an error is not
        int theirs = e == 63 || (code == 200 && jpeg_begin(part)); if (theirs) met = 1;
        if (theirs && (!e || e == 63)) bad = 0; else if (++bad >= 2) { unlink(part); tell(out, 'N', ""); return; }     // twice in a row: no net, or something else in its place
        tell(out, '?', l->s[i]);
    }
    unlink(part); if (!met) tell(out, 'N', "");
    int fd = open(dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC); if (fd >= 0) { if (fsync(fd)) {} close(fd); }
}
static void ended(void) {
    if (from >= 0) close(from);
    from = -1; *line = 0; if (pid > 0) { kill(-pid, SIGKILL); kill(pid, SIGKILL); while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {} }
    pid = 0;
}
int fetch_start(int automatic) {
    struct list l = {0}; int p[2]; if (fetch_state == FETCH_BUSY) return 1;
    for (int i = 0; i < n_games; i++) if (cover_missing(&games[i]) && !(automatic && cover_dropped(games[i].number)) && list_find(&l, games[i].number) < 0) list_add(&l, games[i].number);
    if (!l.n) return 0;
    if (pipe2(p, O_CLOEXEC)) { list_free(&l); return 0; }
    fetch_all = l.n; fetch_n = fetch_got = 0; pid_t me = getpid(); pid = fork();
    if (!pid) {
        setpgid(0, 0); prctl(PR_SET_PDEATHSIG, SIGKILL); if (getppid() != me) _exit(0);
        prctl(PR_SET_NAME, "2wist:covers"); signal(SIGTERM, SIG_DFL); signal(SIGINT, SIG_IGN); signal(SIGHUP, SIG_DFL); signal(SIGUSR1, SIG_IGN); signal(SIGPIPE, SIG_IGN); if (setpriority(PRIO_PROCESS, 0, 15)) {}
        for (int i = 3; i < 256; i++) if (i != p[1]) close(i);          // the panels and pads belong to the list
        work(&l, p[1]); _exit(0);
    }
    list_free(&l); close(p[1]); from = p[0]; if (pid < 0) { pid = 0; ended(); return 0; }
    setpgid(pid, pid); fcntl(from, F_SETFL, O_NONBLOCK); fetch_state = FETCH_BUSY; return 1;
}
void fetch_stop(void) { if (fetch_state == FETCH_BUSY) fetch_state = FETCH_DONE; ended(); }
int fetch_fd(void) { return from; }
int fetch_read(void) {
    char b[256]; ssize_t n = read(from, b, sizeof b); size_t l = strlen(line); if (n < 0 && (errno == EAGAIN || errno == EINTR)) return 0;
    if (n <= 0) { if (fetch_state == FETCH_BUSY) fetch_state = FETCH_DONE; ended(); return 1; }
    for (ssize_t i = 0; i < n; i++) {
        if (b[i] != '\n') { if (l + 1 < sizeof line) { line[l++] = b[i]; line[l] = 0; } continue; }
        if (*line == '+') { cover_add(line + 1); fetch_got++; } else if (*line == '-') cover_none(line + 1);
        if (strchr("+-?", *line)) fetch_n++;
        if (*line == 'N') fetch_state = FETCH_NO_NET;
        if (*line == 'C') fetch_state = FETCH_NO_CURL;
        if (*line == 'R') fetch_state = FETCH_NO_ROOM;
        l = 0; *line = 0;
    }
    return 1;
}
