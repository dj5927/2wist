#ifndef TWIST_GUIDE_H
#define TWIST_GUIDE_H
#include "draw.h"
// All strings are borrowed for this draw only. Negative option = a local action.
enum guide_action {
    GUIDE_OPTION, GUIDE_VOLUME, GUIDE_BRIGHT, GUIDE_SLEEP, GUIDE_FF, GUIDE_CAL,
    GUIDE_TITLES, GUIDE_COVERS, GUIDE_AUTO, GUIDE_GAME, GUIDE_SKIP, GUIDE_HALF, GUIDE_ADVANCED
};
struct guide {
    enum guide_action action;
    int amount;
    uint32_t bg, text, muted, accent, sel, ink, line;
    const char *section, *title, *name, *hint, *value, *reference;
    int option, index, shared, device, binding, deadzone;
    float axes[4];
    unsigned sticks;
};
void guide_draw(canvas *c, const struct guide *g);
void guide_caption(canvas *c, const char *s, int f, float size, float x, float y, int align, float max, uint32_t color);
#endif
