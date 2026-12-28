// The pictures of the update page: what is installed, what is new, and how far it is. Positions are pixels of 640x480, as in guide.c.
#include "guide.h"
#include "menu_i.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define K 1.6f
#define CAP(s, f, z, x, y, a, m, col) guide_caption(c, s, f, z, x, y, a, m, col)
#define BOX(x, y, w, h, r, col) round_rect(c, (x) * K, (y) * K, (w) * K, (h) * K, (r) * K, col)
static void line(canvas *c, float x0, float y0, float x1, float y1, float t, uint32_t rgb) {
    const float p[2][3] = {{x0 * K, y0 * K, t * K}, {x1 * K, y1 * K, t * K}}; stroke(c, p, 2, 0, rgb);
}
static const char *headline(void) {
    switch (update.state) {
    case UPDATE_CHECK: return "새 버전을 확인하는 중";
    case UPDATE_FOUND: return "새 버전이 있습니다";
    case UPDATE_CURRENT: return "최신 버전입니다";
    case UPDATE_GET: return "새 버전을 받는 중";
    case UPDATE_VERIFY: return "파일을 확인하는 중";
    case UPDATE_INSTALL: return "설치하는 중";
    case UPDATE_RESTART: return "2wist를 다시 시작하는 중";
    case UPDATE_ERROR: return update.back ? "되돌리지 못했습니다" : "업데이트하지 못했습니다";
    default: return "2wist 업데이트";
    }
}
static void card(canvas *c, float x, const char *name, const char *version, int strong) {
    char v[40]; snprintf(v, sizeof v, "%s%s", *version && *version != 'v' ? "v" : "", *version ? version : "-");
    if (strong) BOX(x - 118, 218, 236, 128, 13, T->sel); else round_box(c, (x - 118) * K, 218 * K, 236 * K, 128 * K, 13 * K, 1.4f * K, T->l_row);
    CAP(ui_text(name), F_LIST, 17, x, 252, CENTER, 215, strong ? T->sel_text : T->muted);
    CAP(v, F_TITLE, 34, x, 303, CENTER, 215, strong ? T->sel_text : T->text);
}
void update_top(canvas *c, int row, int restore) {
    clear(c, T->bg); upper_lines(c); int found = *update.tag != 0, back = restore || (update.back && update_busy()) || (update.back && update.state == UPDATE_ERROR);
    CAP(say(W_UPDATE), F_LIST, 16, 32, 70, LEFT, 360, T->accent);
    CAP(ui_text(restore ? "이전 버전으로 되돌리기" : row == 1 && !update_busy() ? "자동으로 확인" : headline()), F_TITLE, 31, 32, 117, LEFT, 576, T->text);
    const char *hint = update.undone ? "새 버전이 시작되지 않아 이전 버전으로 되돌렸습니다" : update.state == UPDATE_ERROR && !restore && row != 1 ? update_error()
        : row == 1 && !update_busy() ? "새 버전이 있는지만 확인하고, 설치는 직접 시작합니다" : back ? "" : "받은 파일은 서명을 확인한 뒤에만 설치합니다";
    CAP(ui_text(hint), F_INFO, 18, 32, 160, LEFT, 576, update.undone || update.state == UPDATE_ERROR ? T->accent : T->muted);
    if (back ? *update.old != 0 : found) {
        card(c, 156, "지금 버전", update.now, 0); card(c, 484, back ? "이전 버전" : "새 버전", back ? update.old : update.tag, 1);
        line(c, 292, 282, 346, 282, 4, T->accent); line(c, 331, 267, 346, 282, 4, T->accent); line(c, 331, 297, 346, 282, 4, T->accent);
    } else card(c, 320, "지금 버전", update.now, 1);
    CAP(ui_text("세이브, 표지, 설정은 유지됩니다"), F_INFO, 16, 320, 457, CENTER, 575, T->muted);
}
void update_progress(canvas *c) {                                       // lower panel, while something runs that the player has started
    char b[80]; int get = update.state == UPDATE_GET, step = update.state == UPDATE_VERIFY ? 1 : update.state == UPDATE_INSTALL ? 2 : update.state == UPDATE_RESTART ? 3 : 0;
    CAP(ui_text(headline()), F_TITLE, 26, 320, 150, CENTER, 580, T->text);
    float full = update.back ? step / 3.f : get ? update.percent * .85f / 100 : (.80f + .05f * step + (step == 3 ? .05f : 0));
    if (full > 1) full = 1;
    BOX(70, 196, 500, 18, 9, T->divider); if (full > .04f) BOX(70, 196, 500 * full, 18, 9, T->accent);
    if (get) { double all = strtod(update.size, NULL) / 1e6; snprintf(b, sizeof b, "%d%%   %.1f / %.1f MB", update.percent, all * update.percent / 100, all); CAP(b, F_LIST, 19, 320, 244, CENTER, 570, T->text); }
    round_box(c, 70 * K, 300 * K, 500 * K, 58 * K, 10 * K, 1.2f * K, T->l_row); disc(c, 94 * K, 329 * K, 8, T->accent);
    CAP(ui_text(get ? "멈춰도 다음에 이어서 받습니다" : "끝날 때까지 전원을 끄지 마세요"), F_LIST, 17, 112, 329, LEFT, 445, T->text);
}
