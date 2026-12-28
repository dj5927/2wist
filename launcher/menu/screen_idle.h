// The light of the panels off after some minutes without a press, and on again with the next one. Not sleep: the game, its sound and
// a running test go on. Only bl_power is written, as the system does itself (lid, sleep): the brightness stays the system's own.
//  - Only panels that were lit are switched off, and only those are switched on again: a panel that is off for another reason stays off.
//  - If the system lights one of them meanwhile (lid opened, wake from sleep), all count as lit and the time starts anew.
//  - The last SCREEN_DIM_LEAD seconds before that the lit panels go down to SCREEN_DIM_PERCENT of their brightness (what the system does in its
//    own menu), and back with a press. A brightness that somebody else has set meanwhile is left alone. Dark panels have their full value again.
//  - The names lie in a note in /run, for whoever starts next should the program die in the dark.
#ifndef SCREEN_IDLE_H
#define SCREEN_IDLE_H
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { SCREEN_IDLE_PANELS = 4, SCREEN_DIM_LEAD = 10, SCREEN_DIM_PERCENT = 30 };
struct screen_idle { const char *dir, *note; double limit, last, look; int n; char lit[SCREEN_IDLE_PANELS][64];
    int n_dim, was[SCREEN_IDLE_PANELS], low[SCREEN_IDLE_PANELS]; char dim[SCREEN_IDLE_PANELS][64]; };   // limit = seconds, 0 = never; n > 0 = dark

static inline int screen_idle_file(const struct screen_idle *s, const char *name, const char *what, int to) {
    char p[400]; int v = -1; snprintf(p, sizeof p, "%s/%s/%s", s->dir, name, what);
    FILE *f = fopen(p, to < 0 ? "r" : "w"); if (!f) return -1;
    if (to < 0) { if (fscanf(f, "%d", &v) != 1) v = -1; } else v = fprintf(f, "%d\n", to) > 0 ? to : -1;
    return fclose(f) ? -1 : v;
}
static inline int screen_idle_power(const struct screen_idle *s, const char *name, int to) { return screen_idle_file(s, name, "bl_power", to); }     // to -1 = only read; 0 = lit, 4 = off
static inline void screen_dim_note(const struct screen_idle *s, char p[400]) { snprintf(p, 400, "%s-dim", s->note); }
static inline double screen_dim_lead(double limit) { return limit < 2 * SCREEN_DIM_LEAD ? limit / 2 : SCREEN_DIM_LEAD; }
static inline int screen_dim_on(struct screen_idle *s) {               // 1 = at least one panel is dimmed now
    if (s->n_dim) return 1;
    DIR *d = opendir(s->dir); struct dirent *e; if (!d) return 0;
    while ((e = readdir(d)) && s->n_dim < SCREEN_IDLE_PANELS) {
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof s->dim[0] || screen_idle_power(s, e->d_name, -1) != 0) continue;
        int v = screen_idle_file(s, e->d_name, "brightness", -1), low = v * SCREEN_DIM_PERCENT / 100; if (low < 1) low = 1;
        if (v > low) { s->was[s->n_dim] = v; s->low[s->n_dim] = low; strcpy(s->dim[s->n_dim++], e->d_name); }
    }
    closedir(d); if (!s->n_dim) return 0;
    char p[400]; screen_dim_note(s, p); FILE *f = fopen(p, "w");
    if (f) { for (int i = 0; i < s->n_dim; i++) fprintf(f, "%s %d %d\n", s->dim[i], s->low[i], s->was[i]); fclose(f); }
    for (int i = 0; i < s->n_dim; i++) screen_idle_file(s, s->dim[i], "brightness", s->low[i]);
    return 1;
}
static inline int screen_dim_touched(const struct screen_idle *s) {    // somebody else has set a brightness or switched a dimmed panel
    for (int i = 0; i < s->n_dim; i++) if (screen_idle_file(s, s->dim[i], "brightness", -1) != s->low[i] || screen_idle_power(s, s->dim[i], -1) != 0) return 1;
    return 0;
}
static inline int screen_dim_off(struct screen_idle *s) {              // 1 = it was dimmed
    if (!s->n_dim) return 0;
    for (int i = 0; i < s->n_dim; i++) if (screen_idle_file(s, s->dim[i], "brightness", -1) == s->low[i]) screen_idle_file(s, s->dim[i], "brightness", s->was[i]);
    char p[400]; screen_dim_note(s, p); s->n_dim = 0; unlink(p); return 1;
}
static inline void screen_idle_recover(const struct screen_idle *s) {  // what a program that died in the dark, or dimmed, has left
    char p[400]; screen_dim_note(s, p); FILE *g = fopen(p, "r");
    if (g) {
        char n[64]; int low, was;
        while (fscanf(g, "%63s %d %d", n, &low, &was) == 3) if (!strchr(n, '/') && *n != '.' && was > 0 && screen_idle_file(s, n, "brightness", -1) == low) screen_idle_file(s, n, "brightness", was);
        fclose(g); unlink(p);
    }
    char name[64]; FILE *f = fopen(s->note, "r"); if (!f) return;
    while (fgets(name, sizeof name, f)) { name[strcspn(name, "\r\n")] = 0; if (*name && !strchr(name, '/') && *name != '.') screen_idle_power(s, name, 0); }
    fclose(f); unlink(s->note);
}
static inline int screen_idle_active(struct screen_idle *s, double t) { // something was pressed; 1 = it was dark or dimmed: that press has only brought the light back
    s->last = t; int dimmed = screen_dim_off(s); if (!s->n) return dimmed;
    for (int i = 0; i < s->n; i++) screen_idle_power(s, s->lit[i], 0);
    s->n = 0; unlink(s->note); return 1;
}
static inline int screen_idle_tick(struct screen_idle *s, double t, int held) {     // now and then; held = a button or stick is held down. 1 = has just gone dark
    if (held) screen_idle_active(s, t);
    if (!s->last) s->last = t;
    if (t < s->look) return 0;
    s->look = t + 0.25;
    if (s->n) {
        for (int i = 0; i < s->n; i++) if (screen_idle_power(s, s->lit[i], -1) == 0) { screen_idle_active(s, t); break; }
        return 0;
    }
    if (s->limit <= 0 || screen_dim_touched(s)) { if (screen_dim_off(s)) s->last = t; return 0; }
    if (t - s->last < s->limit) { if (t - s->last >= s->limit - screen_dim_lead(s->limit)) screen_dim_on(s); return 0; }
    s->last = t;
    DIR *d = opendir(s->dir); struct dirent *e; if (!d) return 0;
    while ((e = readdir(d)) && s->n < SCREEN_IDLE_PANELS)
        if (e->d_name[0] != '.' && strlen(e->d_name) < sizeof s->lit[0] && screen_idle_power(s, e->d_name, -1) == 0) strcpy(s->lit[s->n++], e->d_name);
    closedir(d); if (!s->n) { screen_dim_off(s); return 0; }
    FILE *f = fopen(s->note, "w"); if (f) { for (int i = 0; i < s->n; i++) fprintf(f, "%s\n", s->lit[i]); fclose(f); }
    for (int i = 0; i < s->n; i++) screen_idle_power(s, s->lit[i], 4);
    screen_dim_off(s); return 1;
}
#endif
