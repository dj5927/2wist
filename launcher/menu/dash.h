// The lower panel while a game runs: the dashboard and the list of settings (design/ingame-*.png). Only drawing and "what is under the finger".
#ifndef TWIST_DASH_H
#define TWIST_DASH_H
#include "draw.h"
#include "guide.h"
enum { D_NONE = -1, D_SAVE, D_LOAD, D_SET, D_EXIT, D_PREV, D_NEXT, D_BACK, D_PAGE_PREV, D_PAGE_NEXT, D_RESET, D_APPLY, D_TAB, D_ROW = D_TAB + 4 };  // D_ROW + 3 * line + 0/1/2 for previous/focus/next
enum { DASH_LINES = 7 };                                               // settings on one page
struct dash_row { const char *name, *hint; char value[256]; int mine, opens; };      // hint may be NULL; mine = set for this game, opens = leads to a page of its own
struct dash_view {
    int theme;                                                          // 0 navy, 1 light, 2 black, as in menu.c
    char title[512];
    int battery, hour, minute;                                          // battery -1 = none
    int speed, fps, cpu_c, cpu_mhz, gpu_c, gpu_mhz;                     // -1 = not known; speed = % of the game's own rate, fps = new pictures a second
    long ram_used, ram_total;                                           // KiB, -1 if the device did not report it
    long play, total;                                                   // seconds
    int slot; long ago; int busy;                                       // ago = seconds since that slot was saved, -1 = empty; busy = being written
    int focus, ask, paused;                                             // focus = D_SAVE..D_EXIT; ask = the button that waits for a second touch
    int settings, tab, sub, page, line, n_rows; struct dash_row rows[32];
};
void dash_guide(canvas *c, const struct dash_view *v, struct guide *g);
void dash_draw(canvas *c, const struct dash_view *v);
int dash_hit(const struct dash_view *v, float x, float y);             // x, y = 0..1 of the panel
int dash_theme(const char *name);
#endif
