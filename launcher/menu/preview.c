// PC preview of the 2wist game list: the same code as on the handheld, drawn into PNG files.
//   preview --root DIR [--size 1024x768] [--theme navy] [--lang en] [--status 19:42,100,3] [--keys "down down shot x"] --out FILE.png
// DIR stands for the handheld: DIR/data/2wist, DIR/data/roms, DIR/run/sd2 (dummy.sh makes one). One PNG = upper panel above lower panel.
// keys, with a space between two: up down left right a b x y l r start select; down*20 = 20 times, hold:down*20 = held down (every 45 ms);
//       tap:X:Y and drag:X:Y:X2:Y2 on the lower panel (design pixels); status:TIME,BATTERY,WIFI; rescan; shot = an extra picture FILE-1.png, FILE-2.png ...
//       volume:45, brightness:60 = the system tells a new level; fail:B, fail:U, fail:E = a game did not start
//       now (after a key, or before shot) = without waiting for the pictures to come to rest; wait:SECONDS; really:SECONDS (for the cover site); film:NAME:N:SECONDS = N pictures of the upper panel, FILE-NAME-00.png ...
// The clock of the preview only moves when nothing is left to do, so its pictures are the same every time.
// --sounds: print the sounds of the list as they come. --upper: only the upper panel in the pictures. --keep: go on after Play or Back (for tests). --bench: print the drawing time.
#define _GNU_SOURCE
#include "cover.h"
#include "menu_i.h"
#include "notice.h"
#include "thumbs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int W = 1024, H = 768, shots, upper_only, level; static const char *out; static double clk = 100;
static uint32_t *px;
static uint32_t crc_t[256];
static uint32_t crc(uint32_t c, const uint8_t *p, size_t n) { while (n--) c = crc_t[(c ^ *p++) & 255] ^ c >> 8; return c; }
static void be32(uint8_t *o, uint32_t v) { o[0] = v >> 24; o[1] = v >> 16; o[2] = v >> 8; o[3] = v; }
static void chunk(FILE *f, const char *tag, const uint8_t *d, size_t n) {
    uint8_t h[8]; be32(h, n); memcpy(h + 4, tag, 4); fwrite(h, 1, 8, f); if (n) fwrite(d, 1, n, f);
    uint32_t c = crc(crc(~0u, h + 4, 4), d, n); be32(h, ~c); fwrite(h, 1, 4, f);
}
static void png(const char *path, const uint32_t *p, int w, int h) {    // not compressed
    for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ c >> 1 : c >> 1; crc_t[i] = c; }
    size_t row = (size_t)w * 3 + 1, raw = row * h, n = 2 + raw + (raw / 65535 + 1) * 5 + 4, o = 2; uint8_t *z = malloc(n), *r = malloc(raw), hd[13] = {0};
    FILE *f = fopen(path, "wb"); if (!z || !r || !f) { fprintf(stderr, "cannot write %s\n", path); exit(1); }
    for (int y = 0; y < h; y++) { uint8_t *d = r + y * row; *d++ = 0; for (int x = 0; x < w; x++) { uint32_t v = p[(size_t)y * w + x]; *d++ = v >> 16; *d++ = v >> 8; *d++ = v; } }
    z[0] = 0x78; z[1] = 1;
    for (size_t i = 0; i < raw; ) { size_t k = raw - i > 65535 ? 65535 : raw - i; z[o++] = i + k == raw; z[o++] = k; z[o++] = k >> 8; z[o++] = ~k; z[o++] = ~k >> 8; memcpy(z + o, r + i, k); o += k; i += k; }
    uint32_t a = 1, b = 0; for (size_t i = 0; i < raw; i++) { a = (a + r[i]) % 65521; b = (b + a) % 65521; }
    be32(z + o, b << 16 | a); o += 4;
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f); be32(hd, w); be32(hd + 4, h); hd[8] = 8; hd[9] = 2; chunk(f, "IHDR", hd, 13); chunk(f, "IDAT", z, o); chunk(f, "IEND", NULL, 0);
    fclose(f); free(z); free(r);
}
static void draw(int which) {
    canvas c; if (which & UPPER) { canvas_init(&c, px, W, H); menu_draw(&c, UPPER); }
    if (which & LOWER) { canvas_init(&c, px + (size_t)W * H, W, H); menu_draw(&c, LOWER); }
}
static void shot(const char *name) { draw(menu_dirty() | (shots <= 1 ? UPPER | LOWER : 0)); png(name, px, W, upper_only ? H : H * 2); }
static int turn(double dt, double *wake) {                              // one round of the main loop
    struct pollfd p[MENU_FDS]; clk += dt; menu_time(clk); poll(p, menu_fds(p), 0); menu_events(); *wake = -1; int a = menu_tick(wake); draw(menu_dirty()); return a;
}
static int settle(double more) {                                        // wait for the helpers (really), then let the clock run on
    double w; int a = turn(0, &w);
    for (int i = 0; a == ACT_NONE && (cover_busy() || thumbs_busy() || ids_busy() || fetch_state == FETCH_BUSY || w == clk) && i < 6000; i++) {
        struct pollfd p[MENU_FDS]; if (w != clk) poll(p, menu_fds(p), 100); a = turn(w > clk + 5 ? 0.0001 : w > clk ? w - clk : w == clk ? 1 / 60. : 0.0001, &w);      // not on to the end of a helper's time: it is working in real time
    }
    for (double t = 0; a == ACT_NONE && t < more; t += 1 / 60.) a = turn(1 / 60., &w);
    return a;
}
static double cpu(void) { struct timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }        // other programs on the PC do not count
static void lap(const char *name) { static double a; double b = cpu(); if (name) printf("  %-26s %.2f ms\n", name, (b - a) / 50); a = cpu(); }         // 50 rounds since the last call
static void bench(const char *name, int n, int which) { double a = cpu(); for (int i = 0; i < n; i++) draw(which); printf("%s %.2f ms\n", name, (cpu() - a) / n); }
static void heard(int kind, int percent) { static const char *const what[SOUNDS] = {"ready", "move", "ok", "back"}; printf("%s %d\n", what[kind], percent); }
static void status(const char *s) { int h = 19, m = 42, b = 100, w = 3; sscanf(s, "%d:%d,%d,%d", &h, &m, &b, &w); menu_status(h, m, b, w); }

int main(int argc, char **argv) {
    static const char *const names[K_KEYS] = {"up", "down", "left", "right", "a", "b", "x", "y", "l", "r", "start", "select"};
    const char *root = NULL, *app = ".", *theme = NULL, *lang = NULL, *st = "19:42,100,3", *keys = ""; int bm = 0, keep = 0, now = 0; double w;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
        if (!strcmp(a, "--bench")) { bm = 1; continue; }
        if (!strcmp(a, "--upper")) { upper_only = 1; continue; }
        if (!strcmp(a, "--keep")) { keep = 1; continue; }
        if (!strcmp(a, "--sounds")) { menu_on_sound = heard; continue; }
        if (!strcmp(a, "--root")) root = v; else if (!strcmp(a, "--app")) app = v; else if (!strcmp(a, "--size")) sscanf(v, "%dx%d", &W, &H);
        else if (!strcmp(a, "--theme")) theme = v; else if (!strcmp(a, "--lang")) lang = v; else if (!strcmp(a, "--status")) st = v; else if (!strcmp(a, "--keys")) keys = v; else if (!strcmp(a, "--out")) out = v;
        else { fprintf(stderr, "unknown option %s\n", a); return 1; }
        i++;
    }
    if (!root || W < 64 || H < 48 || W > 4096 || H > 4096) { fprintf(stderr, "usage: see the top of preview.c\n"); return 1; }
    char home[400], cfg[440]; snprintf(home, sizeof home, "%s/data/2wist", root); snprintf(cfg, sizeof cfg, "%s/menu.cfg", home);
    if (theme || lang) {                                                // put theme and language into the settings file, keep the other lines
        char rest[4096] = "", l[1200]; FILE *f = fopen(cfg, "r"); while (f && fgets(l, sizeof l, f)) if (!(theme && !strncmp(l, "theme=", 6)) && !(lang && !strncmp(l, "language=", 9)) && strlen(rest) + strlen(l) < sizeof rest) strcat(rest, l);
        if (f) fclose(f);
        if ((f = fopen(cfg, "w"))) { if (theme) fprintf(f, "theme=%s\n", theme); if (lang) fprintf(f, "language=%s\n", lang); fputs(rest, f); fclose(f); }
    }
    px = calloc((size_t)W * H * 2, 4); menu_time(clk); if (!px || !menu_open(home, app, root)) return 1;
    fprintf(stderr, "fonts: %s\n", fonts_describe());
    status(st); int act = ACT_NONE; char *copy = strdup(keys); draw(UPPER | LOWER); menu_helpers();
    if (strncmp(keys, "now ", 4)) settle(0.6);
    for (char *sv, *t = strtok_r(copy, " ", &sv); t && act == ACT_NONE; ) {
        int held = !strncmp(t, "hold:", 5), n = 1, k = -1; float x, y, x2, y2; if (held) t += 5;
        char *star = strchr(t, '*'); if (star) { n = atoi(star + 1); *star = 0; }
        for (int i = 0; i < K_KEYS; i++) if (!strcmp(t, names[i])) k = i;
        if (k >= 0) for (int i = 0; i < n && (keep || act == ACT_NONE); i++) { act = menu_key(k, held && i); if (n > 1) { int q = turn(held ? 0.045 : 0.25, &w); if (act == ACT_NONE) act = q; } }
        else if (sscanf(t, "tap:%f:%f", &x, &y) == 2) { menu_touch(TOUCH_DOWN, x, y); act = menu_touch(TOUCH_UP, x, y); }
        else if (sscanf(t, "drag:%f:%f:%f:%f", &x, &y, &x2, &y2) == 4) { menu_touch(TOUCH_DOWN, x, y); for (int i = 1; i <= 10; i++) menu_touch(TOUCH_MOVE, x + (x2 - x) * i / 10, y + (y2 - y) * i / 10); menu_touch(TOUCH_UP, x2, y2); }
        else if (!strncmp(t, "status:", 7)) status(t + 7);
        else if (sscanf(t, "volume:%d", &level) == 1) menu_level(NOTICE_VOLUME, level); else if (sscanf(t, "brightness:%d", &level) == 1) menu_level(NOTICE_BRIGHTNESS, level);
        else if (!strncmp(t, "stick:", 6)) { float s[4] = {0}; sscanf(t + 6, "%f:%f:%f:%f", &s[0], &s[1], &s[2], &s[3]); for (int i = 0; i < 40; i++) { menu_sticks(s, 3); turn(1 / 30., &w); } }      // left x y, right x y, held for 1.3 s
        else if (!strncmp(t, "fail:", 5)) menu_failed(t[5]);
        else if (!strcmp(t, "rescan")) menu_rescan();
        else if (!strcmp(t, "now")) {}
        else if (!strncmp(t, "wait:", 5)) for (double s = atof(t + 5); s > 0 && act == ACT_NONE; s -= 1 / 60.) act = turn(1 / 60., &w);
        else if (!strncmp(t, "really:", 7)) for (int i = atof(t + 7) * 20; i > 0 && act == ACT_NONE; i--) { usleep(50000); act = turn(0.05, &w); }
        else if (!strncmp(t, "film:", 5) && out) {
            char name[40]; int cnt; double dt, at = clk; if (sscanf(t + 5, "%39[^:]:%d:%lf", name, &cnt, &dt) != 3) return 1;
            for (int i = 0; i < cnt; i++) { char p[500]; while (clk < at + i * dt - 1e-6) { double s = at + i * dt - clk; turn(s > 1 / 60. ? 1 / 60. : s, &w); } if (!i) turn(0, &w); snprintf(p, sizeof p, "%.*s-%s-%02d.png", (int)(strlen(out) - 4), out, name, i); png(p, px, W, H); }
        }
        else if (!strcmp(t, "shot") && out) { char p[500]; snprintf(p, sizeof p, "%.*s-%d.png", (int)(strlen(out) - 4), out, ++shots); shot(p); }
        else { fprintf(stderr, "unknown key %s\n", t); return 1; }
        char *next = strtok_r(NULL, " ", &sv); now = !strcmp(t, "now") || (next && (!strcmp(next, "now") || !strncmp(next, "film:", 5) || !strncmp(next, "wait:", 5) || !strncmp(next, "really:", 7)));
        if (!now && act == ACT_NONE) act = settle(0.6); else draw(menu_dirty());
        if (keep && act == ACT_PLAY) upper_again();
        if (keep) act = ACT_NONE;
        t = next;
    }
    if (bm) {
        bench("upper, still", 50, UPPER); bench("lower", 50, LOWER); canvas c; canvas_init(&c, px, W, H); upper_bench(&c, lap); double x = cpu(); int n = 0;
        menu_key(K_DOWN, 0); settle(0); x = cpu(); for (menu_key(K_UP, 0); turn(1 / 60., &w) == ACT_NONE && w >= 0 && n < 200; n++) {} if (n) printf("a change: %d pictures, %.2f ms each\n", n, (cpu() - x) / n);
        settle(0); menu_key(K_A, 0); n = 0; x = cpu(); while (turn(1 / 60., &w) == ACT_NONE && n < 200) n++;
        if (n) printf("Play: %d pictures, %.2f ms each\n", n, (cpu() - x) / n);
        act = ACT_NONE;
    }
    if (act == ACT_PLAY) { char p[440]; snprintf(p, sizeof p, "%s/choice", home); menu_choice(p); FILE *f = fopen(p, "r"); char l[1200]; printf("PLAY\n"); while (f && fgets(l, sizeof l, f)) printf("  %s", l); if (f) fclose(f); }
    if (act == ACT_QUIT) printf("QUIT\n");
    if (out && !strstr(keys, "film:")) shot(out);
    menu_close(); free(px); free(copy); return 0;
}
