// Updates of 2wist itself. update.py does the work in a process of its own and tells the list one line for each step; this file starts it,
// reads its lines and remembers what the page (update_page.c) shows. The list only asks for a newer version; the player starts the rest.
#define _GNU_SOURCE
#include "menu_i.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

struct update update;
static pid_t pid; static int from = -1; static char line[200];

static int first_line(const char *name, char *o, size_t n) {
    char p[480]; snprintf(p, sizeof p, "%s/%s", home, name); *o = 0; FILE *f = fopen(p, "r"); if (!f) return 0;
    if (!fgets(o, n, f)) *o = 0;
    fclose(f); o[strcspn(o, "\r\n")] = 0; return *o != 0;
}
static int there(const char *name) { char p[480]; snprintf(p, sizeof p, "%s/updates/%s", home, name); return !access(p, F_OK); }
static void gone(const char *name) { char p[480]; snprintf(p, sizeof p, "%s/updates/%s", home, name); unlink(p); }
void update_open(void) {
    char p[480]; memset(&update, 0, sizeof update); first_line("VERSION", update.now, sizeof update.now);
    snprintf(p, sizeof p, "%s/updates/previous/menu/2wist-menu", home);
    if (access(p, F_OK) || !first_line("updates/previous/VERSION", update.old, sizeof update.old)) *update.old = 0;
    update.undone = there("undone");
}
void update_shown(void) { if (there("pending") && there("ready")) { gone("pending"); gone("tried"); gone("ready"); sync(); } }       // this version works: the way back stays, but only by hand
void update_seen(void) { if (update.undone) { update.undone = 0; gone("undone"); } }

static void ended(void) {
    if (from >= 0) close(from);
    from = -1; *line = 0; if (pid > 0) { kill(-pid, SIGKILL); while (waitpid(pid, NULL, 0) < 0 && errno == EINTR) {} }
    pid = 0;
}
static int start(enum update_state s, const char *what, const char *a, const char *b, const char *c) {
    int p[2]; if (update_busy()) return 0;
    if (pipe2(p, O_CLOEXEC)) return 0;
    char script[480]; snprintf(script, sizeof script, "%s/update.py", app); pid_t me = getpid(); pid = fork();
    if (!pid) {
        setpgid(0, 0); prctl(PR_SET_PDEATHSIG, SIGKILL); if (getppid() != me) _exit(0);
        signal(SIGTERM, SIG_DFL); signal(SIGINT, SIG_IGN); signal(SIGHUP, SIG_DFL); signal(SIGUSR1, SIG_IGN); signal(SIGPIPE, SIG_DFL); if (setpriority(PRIO_PROCESS, 0, 10)) {}
        int null = open("/dev/null", O_RDONLY); dup2(null, 0); dup2(p[1], 1);
        for (int i = 3; i < 256; i++) close(i);                         // the panels and pads belong to the list
        setenv("TWIST_HOME", home, 1); execlp("python3", "python3", "-I", script, what, a, b, c, (char *)NULL);
        if (write(1, "error system\n", 13)) {}
        _exit(127);
    }
    close(p[1]); from = p[0]; if (pid < 0) { pid = 0; ended(); return 0; }
    setpgid(pid, pid); fcntl(from, F_SETFL, O_NONBLOCK); update.state = s; update.percent = 0; *update.why = 0; return 1;
}
int update_busy(void) { return update.state == UPDATE_CHECK || (update.state >= UPDATE_GET && update.state <= UPDATE_RESTART); }
int update_check(int automatic) { update.quiet = automatic; return start(UPDATE_CHECK, "check", automatic ? "auto" : NULL, NULL, NULL); }
int update_install(void) { update.back = 0; return *update.tag && start(UPDATE_GET, "install", update.tag, update.size, update.sha); }
int update_restore(void) { char tag[40]; snprintf(tag, sizeof tag, "v%s", update.old); update.back = 1; return *update.old && start(UPDATE_VERIFY, "restore", tag, NULL, NULL); }
void update_stop(void) {                                                // the parts are changing places: a moment that is waited for
    if (!update_busy()) return;
    if (update.state >= UPDATE_INSTALL) { int s; while (pid > 0 && waitpid(pid, &s, 0) < 0 && errno == EINTR) {} pid = 0; ended(); return; }
    update.state = *update.tag ? UPDATE_FOUND : UPDATE_OFF; ended();
}
int update_fd(void) { return from; }
static void answer(void) {
    char a[24] = "", b[40] = "", c[24] = "", d[72] = ""; sscanf(line, "%23s %39s %23s %71s", a, b, c, d);
    if (!strcmp(a, "available")) { snprintf(update.tag, sizeof update.tag, "%s", b); snprintf(update.size, sizeof update.size, "%s", c); snprintf(update.sha, sizeof update.sha, "%s", d); update.state = UPDATE_FOUND; }
    else if (!strcmp(a, "current")) { *update.tag = 0; update.state = UPDATE_CURRENT; }
    else if (!strcmp(a, "progress")) update.percent = atoi(b);
    else if (!strcmp(a, "verify")) update.state = UPDATE_VERIFY;
    else if (!strcmp(a, "install")) update.state = UPDATE_INSTALL;
    else if (!strcmp(a, "restart")) update.state = UPDATE_RESTART;
    else if (!strcmp(a, "error")) { snprintf(update.why, sizeof update.why, "%s", b); update.state = update.quiet && update.state == UPDATE_CHECK ? UPDATE_OFF : UPDATE_ERROR; }       // nobody asked: nobody is told
}
int update_read(void) {
    char b[256]; ssize_t n = read(from, b, sizeof b); size_t l = strlen(line); if (n < 0 && (errno == EAGAIN || errno == EINTR)) return 0;
    if (n <= 0) {
        if (update.state != UPDATE_RESTART && update_busy()) { snprintf(update.why, sizeof update.why, "invalid"); update.state = update.quiet && update.state == UPDATE_CHECK ? UPDATE_OFF : UPDATE_ERROR; }
        ended(); return 1;
    }
    for (ssize_t i = 0; i < n; i++) {
        if (b[i] != '\n') { if (l + 1 < sizeof line) { line[l++] = b[i]; line[l] = 0; } continue; }
        answer(); l = 0; *line = 0;
    }
    return 1;
}
const char *update_error(void) {                                        // for ui_text
    static const char *const t[][2] = {
        {"network", "인터넷에 연결할 수 없습니다"}, {"signature", "서명이 맞지 않아 설치하지 않았습니다"}, {"crypto", "이 기기에서 서명을 확인할 수 없습니다"},
        {"space", "카드에 공간이 부족합니다"}, {"storage", "카드에 저장할 수 없습니다"}, {"busy", "잠시 후 다시 시도하세요"}, {"changed", "잠시 후 다시 시도하세요"},
        {"system", "이 기기의 시스템에서는 쓸 수 없습니다"}, {"tile", "이번에는 ZIP으로 직접 설치해야 합니다"}};
    for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (!strcmp(update.why, t[i][0])) return t[i][1];
    return "파일이 올바르지 않아 설치하지 않았습니다";
}
