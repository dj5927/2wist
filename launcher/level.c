// The level of volume or brightness at the top middle of the upper picture, for a moment after it has changed. Part of 2wist.c (#include), drawing in menu/notice.c.
// The system does the changing and writes down what it came to. A thread of its own sleeps until that file is replaced and paints the notice;
// the game's thread only lays it over a new picture while it is to be seen. Nothing is polled, and nothing is done in a frame without a notice.
// The same notice, in words and for longer, says that something could not be saved.
#include <sys/inotify.h>
#include <sys/statvfs.h>
#include "menu/notice.h"
enum { NOTICE_LOST = NOTICE_BRIGHTNESS + 1 };
static struct { pthread_mutex_t m; uint32_t *px; int w, h, fresh, kind, percent; double until; const char *what, *more; } level = {.m = PTHREAD_MUTEX_INITIALIZER};
static struct { pthread_mutex_t m; int what, err, fd; } lost = {.m = PTHREAD_MUTEX_INITIALIZER, .fd = -1};      // waits here until the notice's thread has painted it
static volatile int level_news, level_seen;                             // level_news = there is one that input_poll has not seen; level_seen = one is to be shown
static int level_theme;
static int level_on(void) { return level.until > 0 && now() < level.until; }

// Painted once over black and once over white: the difference is how much of the game shines through the round corners
static void level_paint(int kind, int percent, const char *what, const char *more) {
    int w = FW, h = (int)ceilf(NOTICE_HEIGHT * FW / 1024.f); if (w <= 0 || h > FH) return;
    uint32_t *a = malloc((size_t)w * h * 4), *b = malloc((size_t)w * h * 4); if (!a || !b) { free(a); free(b); return; }
    pthread_mutex_lock(&draw_lock);
    for (int k = 0; k < 2; k++) { canvas c = {.px = k ? b : a, .w = w, .h = h, .s = w / 1024.f, .alpha = 256}; clear(&c, k ? 0xffffff : 0); if (what) notice_words(&c, level_theme, what, more); else notice_level(&c, level_theme, kind, percent); }
    pthread_mutex_unlock(&draw_lock);
    uint32_t *o = malloc((size_t)w * h * 4);
    for (int y = 0; o && y < h; y++) for (int x = 0; x < w; x++) {       // the core draws from the bottom up
        uint32_t p = a[(size_t)y * w + x], q = b[(size_t)y * w + x]; int cover = 255 - (int)((q >> 8 & 255) - (p >> 8 & 255)); cover = cover < 0 ? 0 : cover > 255 ? 255 : cover;
        o[(size_t)(h - 1 - y) * w + x] = (uint32_t)cover << 24 | (p & 255) << 16 | (p & 0xff00) | (p >> 16 & 255);
    }
    free(a); free(b); if (!o) return;
    pthread_mutex_lock(&level.m);
    free(level.px); level.px = o; level.w = w; level.h = h; level.kind = kind; level.percent = percent; level.what = what; level.more = more; level.fresh = 1; level.until = now() + (what ? NOTICE_WORDS_SECONDS : NOTICE_SECONDS);
    level_seen = level_news = 1; pthread_mutex_unlock(&level.m);
}
// err: what the system said, 0 = nothing to say about it, -1 = not known (the core's messages come without it)
static void save_trouble(int what, int err) {
    struct statvfs v; if (err < 0) err = !statvfs(savedir, &v) && (double)v.f_bavail * v.f_frsize < 1 << 20 ? ENOSPC : EIO;
    pthread_mutex_lock(&lost.m); lost.what = what; lost.err = err; uint64_t one = 1; if (lost.fd >= 0 && write(lost.fd, &one, sizeof one) < 0) {} pthread_mutex_unlock(&lost.m);
}
static int lost_paint(void) {                                           // 1 = one is waiting for the game's first picture
    pthread_mutex_lock(&lost.m); int what = lost.what, err = lost.err, wait = what && (!core_up || handoff_fd >= 0); if (!wait) lost.what = LOST_NONE; pthread_mutex_unlock(&lost.m);
    if (what && !wait) level_paint(NOTICE_LOST, 0, ui_text(what == LOST_STATE ? "저장하지 못했습니다" : what == LOST_CARD ? "메모리 카드에 저장하지 못했습니다" : "메모리 카드를 쓸 수 없습니다"),
        !err ? NULL : ui_text(err == ENOSPC ? "SD카드에 공간이 부족합니다" : "SD카드에 쓸 수 없습니다"));
    return wait;
}
static void *level_run(void *arg) {
    (void)arg; prctl(PR_SET_NAME, "2wist:level"); setpriority(PRIO_PROCESS, (int)syscall(SYS_gettid), 5);
    const char *dir = envs("TWIST_LEVELS", NOTICE_DIR); int fd = inotify_init1(IN_CLOEXEC);
    if (fd >= 0 && inotify_add_watch(fd, dir, IN_MOVED_TO | IN_ONLYDIR) < 0) { close(fd); fd = -1; }
    char b[4096] __attribute__((aligned(8)));
    for (;;) {
        struct pollfd p2[2] = {{fd, POLLIN, 0}, {lost.fd, POLLIN, 0}}; int wait = lost_paint();      // a negative one is left out
        if (poll(p2, 2, wait ? 200 : -1) < 0 && errno != EINTR) break;
        uint64_t told; if (p2[1].revents && read(lost.fd, &told, sizeof told) < 0) {}
        if (!p2[0].revents) continue;
        ssize_t n = read(fd, b, sizeof b); int hit = 0; if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { close(fd); fd = -1; continue; }
        for (char *p = b; p < b + n; ) { struct inotify_event *e = (void *)p; hit |= e->len && !strcmp(e->name, "osd"); p += sizeof *e + e->len; }
        int percent, kind = hit ? notice_read(dir, &percent) : NOTICE_NONE; if (kind && !(level.kind == NOTICE_LOST && level_on())) level_paint(kind, percent, NULL, NULL);      // the words stay their time
    }
    return NULL;
}
static void level_start(void) {
    pthread_mutex_lock(&lost.m); lost.fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC); pthread_mutex_unlock(&lost.m);
    if (!bd.on || vk_on) return;                                        // the fonts came with the dashboard
    level_theme = bd.v.theme; pthread_t t; pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 256 * 1024);
    if (!pthread_create(&t, &at, level_run, NULL)) pthread_detach(t);
    pthread_attr_destroy(&at);
}

// While the settings are open the upper panel is ours and no game picture comes
static int level_changed(void) {                                        // since the last look: a new one, or its time is over
    static double drawn; pthread_mutex_lock(&level.m); double v = level_on() ? level.until : 0; int d = v != drawn; drawn = v;
    if (d && v) { if (level.kind == NOTICE_VOLUME) bd.vol = level.percent; else if (level.kind == NOTICE_BRIGHTNESS) bd.bri = level.percent; }
    pthread_mutex_unlock(&level.m); if (d) { pthread_mutex_lock(&bd.m); if (bd.v.paused) { rows_make(); board_wake(); } pthread_mutex_unlock(&bd.m); }
    return d;
}
static void level_over(canvas *c) {
    pthread_mutex_lock(&level.m); int kind = level_on() ? level.kind : NOTICE_NONE, percent = level.percent; const char *what = level.what, *more = level.more; pthread_mutex_unlock(&level.m);
    if (kind == NOTICE_LOST) notice_words(c, level_theme, what, more); else if (kind) notice_level(c, level_theme, kind, percent);
}

// ---------------------------------------------------------------- laying it over the game's picture
static unsigned level_program, level_texture, level_array; static int level_broken;
static void level_draw(int b) {
#define F(ret, n, ...) static ret (*n)(__VA_ARGS__); if (!n) n = (ret (*)(__VA_ARGS__))gl_sym(#n); if (!n) { level_broken = 1; level_seen = 0; return; }
    if (!level_seen || level_broken) return;
    F(void, glGetIntegerv, unsigned, int *) F(unsigned char, glIsEnabled, unsigned) F(unsigned, glCreateShader, unsigned) F(void, glShaderSource, unsigned, int, const char *const *, const int *)
    F(void, glCompileShader, unsigned) F(unsigned, glCreateProgram, void) F(void, glAttachShader, unsigned, unsigned) F(void, glLinkProgram, unsigned) F(void, glGetProgramiv, unsigned, unsigned, int *)
    F(void, glDeleteShader, unsigned) F(void, glUseProgram, unsigned) F(void, glGenVertexArrays, int, unsigned *) F(void, glBindVertexArray, unsigned) F(void, glDrawArrays, unsigned, int, int)
    F(void, glActiveTexture, unsigned) F(void, glBindSampler, unsigned, unsigned) F(void, glBindBuffer, unsigned, unsigned) F(void, glPixelStorei, unsigned, int)
    F(void, glTexImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void *) F(void, glBlendFuncSeparate, unsigned, unsigned, unsigned, unsigned) F(void, glBlendEquationSeparate, unsigned, unsigned)
#undef F
    pthread_mutex_lock(&level.m);
    if (now() > level.until || !level.px || level.w != FW) { level_seen = 0; pthread_mutex_unlock(&level.m); return; }
    // This context is the core's as well: everything touched here is put back
    static const unsigned onoff[] = {0x0BE2, 0x0C11, 0x0B71, 0x0B44, 0x0B90, 0x8C89}; enum { N = sizeof onoff / sizeof *onoff };       // blend, scissor, depth, cull, stencil, rasterizer discard
    unsigned char on[N]; for (int i = 0; i < N; i++) on[i] = glIsEnabled(onoff[i]);
    int prog, vao, unit, tex, samp, pbo, row, skip_r, skip_p, align, read_fb, draw_fb, view[4], mask[4], fn[4], eq[2];
    glGetIntegerv(0x8B8D, &prog); glGetIntegerv(0x85B5, &vao); glGetIntegerv(0x84E0, &unit); glActiveTexture(0x84C0); glGetIntegerv(0x8069, &tex); glGetIntegerv(0x8919, &samp);
    glGetIntegerv(0x88EF, &pbo); glGetIntegerv(0x0CF2, &row); glGetIntegerv(0x0CF3, &skip_r); glGetIntegerv(0x0CF4, &skip_p); glGetIntegerv(0x0CF5, &align);
    glGetIntegerv(0x8CAA, &read_fb); glGetIntegerv(0x8CA6, &draw_fb); glGetIntegerv(0x0BA2, view); glGetIntegerv(0x0C23, mask);
    glGetIntegerv(0x80C9, &fn[0]); glGetIntegerv(0x80C8, &fn[1]); glGetIntegerv(0x80CB, &fn[2]); glGetIntegerv(0x80CA, &fn[3]); glGetIntegerv(0x8009, &eq[0]); glGetIntegerv(0x883D, &eq[1]);
    if (!level_program) {
        static const char *const src[2] = {
            "#version 300 es\nout vec2 at;\nvoid main() { vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1); at = p; gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }\n",
            "#version 300 es\nprecision mediump float;\nuniform sampler2D s;\nin highp vec2 at;\nout vec4 c;\nvoid main() { c = texture(s, at); }\n"};
        int ok = 0; level_program = glCreateProgram();
        for (int i = 0; i < 2; i++) { unsigned s = glCreateShader(i ? 0x8B30 : 0x8B31); glShaderSource(s, 1, &src[i], NULL); glCompileShader(s); glAttachShader(level_program, s); glDeleteShader(s); }
        glLinkProgram(level_program); glGetProgramiv(level_program, 0x8B82, &ok); glGenVertexArrays(1, &level_array); glGenTextures(1, &level_texture);
        if (!ok) { level_broken = 1; say("음량·밝기 표시: 셰이더를 못 만듦"); }
    }
    if (!level_broken) {
        glBindTexture(0x0DE1, level_texture); glBindSampler(0, 0);
        if (level.fresh) {
            level.fresh = 0; glBindBuffer(0x88EC, 0); glPixelStorei(0x0CF2, 0); glPixelStorei(0x0CF3, 0); glPixelStorei(0x0CF4, 0); glPixelStorei(0x0CF5, 4);
            glTexImage2D(0x0DE1, 0, 0x8058, level.w, level.h, 0, 0x1908, 0x1401, level.px);
            glTexParameteri(0x0DE1, 0x2801, 0x2600); glTexParameteri(0x0DE1, 0x2800, 0x2600); glTexParameteri(0x0DE1, 0x2802, 0x812F); glTexParameteri(0x0DE1, 0x2803, 0x812F);
            glBindBuffer(0x88EC, pbo); glPixelStorei(0x0CF2, row); glPixelStorei(0x0CF3, skip_r); glPixelStorei(0x0CF4, skip_p); glPixelStorei(0x0CF5, align);
        }
        int x, y, w, h; screen_rect(0, &x, &y, &w, &h);
        for (int i = 1; i < N; i++) glDisable(onoff[i]);
        glEnable(0x0BE2); glBlendFuncSeparate(1, 0x0303, 0, 1); glBlendEquationSeparate(0x8006, 0x8006); glColorMask(1, 1, 1, 1);
        glBindFramebuffer(0x8D40, bufs[b].fbo); glViewport(0, FH - y - level.h, level.w, level.h); glUseProgram(level_program); glBindVertexArray(level_array); glDrawArrays(5, 0, 4);
    }
    glBindVertexArray(vao); glUseProgram(prog); glBindTexture(0x0DE1, tex); glBindSampler(0, samp); glActiveTexture(unit); glBindFramebuffer(0x8CA8, read_fb); glBindFramebuffer(0x8CA9, draw_fb);
    glViewport(view[0], view[1], view[2], view[3]); glColorMask(mask[0], mask[1], mask[2], mask[3]); glBlendFuncSeparate(fn[0], fn[1], fn[2], fn[3]); glBlendEquationSeparate(eq[0], eq[1]);
    for (int i = 0; i < N; i++) if (on[i]) glEnable(onoff[i]); else glDisable(onoff[i]);
    pthread_mutex_unlock(&level.m);
}
