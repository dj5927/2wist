// Host test: cc test_screen_idle.c -o test_screen_idle
#undef NDEBUG
#include "screen_idle.h"
#include "gopts.h"
#include <assert.h>
#include <stdlib.h>
static char dir[] = "/tmp/2wist-idle-XXXXXX", note[100];
static void put(const char *n, int v) { char p[200]; snprintf(p, sizeof p, "%s/%s", dir, n); mkdir(p, 0700); strcat(p, "/bl_power"); FILE *f = fopen(p, "w"); assert(f); fprintf(f, "%d\n", v); fclose(f); }
static int get(const char *n) { struct screen_idle s = {.dir = dir}; return screen_idle_power(&s, n, -1); }
static void bright(const char *n, int v) { struct screen_idle s = {.dir = dir}; screen_idle_file(&s, n, "brightness", v); }
static int light(const char *n) { struct screen_idle s = {.dir = dir}; return screen_idle_file(&s, n, "brightness", -1); }
static void dimming(void) {
    char p[400]; struct screen_idle s = {.dir = dir, .note = note, .limit = 300}; screen_dim_note(&s, p); put("a", 0); put("b", 0); bright("a", 133); bright("b", 1000);
    screen_idle_tick(&s, 1000, 0); screen_idle_tick(&s, 1289, 0); assert(light("a") == 133 && access(p, F_OK));
    assert(!screen_idle_tick(&s, 1291, 0) && light("a") == 39 && light("b") == 300 && !get("a") && !access(p, F_OK));      // ten seconds before: low, not off
    assert(screen_idle_active(&s, 1295) && light("a") == 133 && light("b") == 1000 && access(p, F_OK) && !screen_idle_active(&s, 1296));     // a press brings it back, and only that one is used up
    assert(!screen_idle_tick(&s, 1580, 0) && light("a") == 133); screen_idle_tick(&s, 1590, 0); assert(light("a") == 39);
    assert(screen_idle_tick(&s, 1597, 0) && get("a") == 4 && light("a") == 133 && light("b") == 1000 && access(p, F_OK) && s.n == 2);         // dark: the value is whole again
    assert(screen_idle_active(&s, 1600) && !get("a") && light("a") == 133);
    screen_idle_tick(&s, 1891, 0); assert(light("a") == 39); bright("a", 266); assert(!screen_idle_tick(&s, 1892, 0) && light("a") == 266 && light("b") == 1000 && !s.n_dim);     // the system has set one: left alone, time anew
    assert(!screen_idle_tick(&s, 2100, 0) && light("a") == 266);
    screen_idle_tick(&s, 2183, 0); assert(light("a") == 79); assert(!screen_idle_tick(&s, 2184, 1) && light("a") == 266);                         // held down
    screen_idle_tick(&s, 2475, 0); assert(light("b") == 300); s.limit = 0; screen_idle_tick(&s, 2476, 0); assert(light("b") == 1000); s.limit = 300;      // option off meanwhile
    bright("b", 0); screen_idle_tick(&s, 2767, 0); assert(light("a") == 79 && light("b") == 0); screen_idle_active(&s, 2770); assert(light("b") == 0 && light("a") == 266);     // lower panel switched off by the player
    bright("b", 1000); screen_idle_tick(&s, 3061, 0); assert(light("b") == 300); bright("b", 500);                                                   // died while dimmed; one value changed since
    struct screen_idle next = {.dir = dir, .note = note}; screen_idle_recover(&next); assert(light("a") == 266 && light("b") == 500 && access(p, F_OK));
    struct screen_idle shut = {.dir = dir, .note = note, .limit = 60}; put("a", 4); put("b", 4); screen_idle_tick(&shut, 1, 0); assert(!screen_idle_tick(&shut, 55, 0) && !shut.n_dim && light("a") == 266);     // lid shut
}
int main(void) {
    assert(mkdtemp(dir)); snprintf(note, sizeof note, "%s.note", dir);
    struct screen_idle s = {.dir = dir, .note = note, .limit = 300};
    put("a", 0); put("b", 0);
    assert(!screen_idle_tick(&s, 1000, 0)); assert(!screen_idle_tick(&s, 1299, 0) && !get("a"));
    assert(screen_idle_tick(&s, 1301, 0) && get("a") == 4 && get("b") == 4 && !access(note, F_OK));          // both dark, and written down
    assert(screen_idle_active(&s, 1400) && !get("a") && !get("b") && access(note, F_OK));                     // a press lights them, and is used up
    assert(!screen_idle_active(&s, 1401));                                                                    // the next one is the game's
    assert(!screen_idle_tick(&s, 1690, 1) && !screen_idle_tick(&s, 1980, 0) && screen_idle_tick(&s, 1991, 0));  // held down counts as pressed
    screen_idle_active(&s, 2000);
    put("b", 4); assert(screen_idle_tick(&s, 2301, 0) && get("a") == 4); screen_idle_active(&s, 2310); assert(!get("a") && get("b") == 4);     // a panel off for another reason stays off
    put("b", 0); assert(screen_idle_tick(&s, 2700, 0)); put("a", 0); put("b", 0);                              // the system lights them: the lid was opened
    assert(!screen_idle_tick(&s, 2710, 0) && !s.n && !screen_idle_active(&s, 2711));
    assert(!screen_idle_tick(&s, 3000, 0) && screen_idle_tick(&s, 3020, 0));                                  // and the time runs anew
    struct screen_idle next = {.dir = dir, .note = note}; screen_idle_recover(&next); assert(!get("a") && !get("b") && access(note, F_OK));      // died in the dark
    assert(!screen_idle_tick(&next, 1, 0) && !screen_idle_tick(&next, 1e6, 0) && !get("a"));                   // 0 = never
    put("a", 4); put("b", 4); struct screen_idle shut = {.dir = dir, .note = note, .limit = 60}; screen_idle_tick(&shut, 1, 0); assert(!screen_idle_tick(&shut, 100, 0) && !shut.n);     // lid shut: nothing of ours
    struct gfile g = {0}; assert(gopt_screen_off(&g) == 300); gfile_set(&g, "twist_screenoff", "off"); assert(gopt_screen_off(&g) == 0); gfile_set(&g, "twist_screenoff", "15"); assert(gopt_screen_off(&g) == 900);
    dimming();
    char c[200]; snprintf(c, sizeof c, "rm -r %s", dir); assert(!system(c)); puts("Screen idle tests passed"); return 0;
}
