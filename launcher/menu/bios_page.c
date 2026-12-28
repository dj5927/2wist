// The page that asks for a BIOS. The user chose it on 2026-12-28. Positions are pixels of 640x480, as in guide.c.
#include "bios.h"
#include "guide.h"
#include "menu_i.h"
#include <stdio.h>
#define K 1.6f
#define CAP(s, f, z, x, y, a, m, col) guide_caption(c, s, f, z, x, y, a, m, col)
#define BOX(x, y, w, h, r, col) round_rect(c, (x) * K, (y) * K, (w) * K, (h) * K, (r) * K, col)
static void line(canvas *c, float x0, float y0, float x1, float y1, float t, uint32_t rgb) {
    const float p[2][3] = {{x0 * K, y0 * K, t * K}, {x1 * K, y1 * K, t * K}}; stroke(c, p, 2, 0, rgb);
}
static void folder(canvas *c, float x, float y, float s, uint32_t rgb) {
    BOX(x, y, s * .46f, s * .3f, s * .08f, rgb); BOX(x, y + s * .12f, s, s * .68f, s * .08f, rgb);
}
static void file(canvas *c, float x, float y, int bad) {
    uint32_t body = bad ? T->accent : T->sel, ink = bad ? T->bg : T->sel_text;
    BOX(x - 50, y - 62, 100, 124, 11, body);
    for (int i = 0; i < 3; i++) BOX(x - 30, y - 40 + 15 * i, i == 2 ? 36 : 60, 5, 2, ink);
    CAP(".bin", F_TITLE, 24, x, y + 32, CENTER, 84, ink);
}
static void card(canvas *c, float x, float y, int found) {
    const float p[5][2] = {{(x - 62) * K, (y - 72) * K}, {(x + 34) * K, (y - 72) * K}, {(x + 62) * K, (y - 44) * K}, {(x + 62) * K, (y + 72) * K}, {(x - 62) * K, (y + 72) * K}};
    polygon(c, p, 5, T->muted);
    for (int i = 0; i < 5; i++) BOX(x - 50 + 17 * i, y - 62, 10, 22, 2, T->bg);
    BOX(x - 48, y - 24, 96, 82, 8, T->bg);
    if (found) { line(c, x - 22, y + 17, x - 6, y + 33, 7, T->accent); line(c, x - 6, y + 33, x + 24, y, 7, T->accent); }
    else { folder(c, x - 28, y - 13, 56, T->accent); CAP("bios", F_TITLE, 16, x, y + 45, CENTER, 80, T->text); }
}
void bios_top(canvas *c, int state, const char *name, const char *game) {
    int bad = state == BIOS_BAD, found = state == BIOS_READY; uint32_t a = bad ? T->muted : T->accent;
    clear(c, T->bg); upper_lines(c);
    CAP(ui_text("게임 실행 준비"), F_LIST, 16, 32, 70, LEFT, 240, T->accent); CAP(game, F_LIST, 16, 608, 70, RIGHT, 320, T->muted);
    CAP(ui_text(found ? "BIOS를 찾았습니다" : bad ? "쓸 수 없는 BIOS 파일입니다" : "PS2 BIOS가 필요합니다"), F_TITLE, 31, 32, 117, LEFT, 576, T->text);
    file(c, 182, 282, bad); card(c, 458, 282, found);
    line(c, 272, 282, 358, 282, 4, a); line(c, 342, 266, 358, 282, 4, a); line(c, 342, 298, 358, 282, 4, a);
    if (bad) { line(c, 303, 265, 331, 299, 5, T->accent); line(c, 331, 265, 303, 299, 5, T->accent); }
    CAP(bad ? name : ui_text("내 PS2에서 추출한 파일"), F_INFO, 16, 182, 378, CENTER, 270, bad ? T->accent : T->text);
    CAP(ui_text("SD카드"), F_INFO, 16, 458, 378, CENTER, 250, T->text);
    CAP(ui_text(found ? "다음부터는 묻지 않습니다" : bad ? "이 파일로는 게임을 시작할 수 없습니다" : "한 번만 넣으면 됩니다"), F_INFO, 16, 320, 457, CENTER, 575, T->muted);
}
void bios_bottom(canvas *c, int state, const char *name, const char *game) {
    char b[700];
    if (state == BIOS_READY) {
        disc(c, 512, 240, 66, T->accent); line(c, 301, 151, 314, 164, 6, T->bg); line(c, 314, 164, 340, 136, 6, T->bg);
        CAP(ui_text("BIOS를 찾았습니다"), F_TITLE, 26, 320, 232, CENTER, 570, T->text); CAP(name, F_LIST, 17, 320, 268, CENTER, 570, T->muted);
        BOX(70, 316, 500, 58, 10, T->sel); if (T->strip) BOX(70, 325, 5, 40, 2, T->accent);
        snprintf(b, sizeof b, ui_text("%s 시작하는 중"), game); CAP(b, F_TITLE, 19, 320, 345, CENTER, 466, T->sel_text); return;
    }
    const char *step[3] = {state == BIOS_BAD ? "내 PS2에서 추출한 다른 .bin 파일을 준비하세요" : "내 PS2에서 추출한 .bin 파일을 준비하세요", "SD카드의 이 폴더에 넣으세요", "파일을 넣으면 자동으로 찾아 게임을 시작합니다"};
    static const float y[3] = {94, 151, 281};
    for (int i = 0; i < 3; i++) {
        char d[2] = {'1' + i, 0}; disc(c, 48 * K, y[i] * K, 15 * K, T->sel); CAP(d, F_TITLE, 17, 48, y[i], CENTER, 24, T->sel_text);
        CAP(ui_text(step[i]), F_LIST, 19, 78, y[i], LEFT, 535, T->text);
    }
    BOX(78, 180, 530, 66, 11, T->sel); if (T->strip) BOX(78, 190, 5, 46, 2, T->accent);
    folder(c, 98, 197, 38, T->strip ? T->accent : T->sel_text); CAP("roms / ps2 / bios", F_TITLE, 25, 154, 213, LEFT, 435, T->sel_text);
    round_box(c, 32 * K, 330 * K, 576 * K, 64 * K, 10 * K, 1.2f * K, T->l_row); disc(c, 58 * K, 362 * K, 8, T->accent);
    if (state == BIOS_BAD) snprintf(b, sizeof b, ui_text("%s 파일은 쓸 수 없습니다"), name);
    else snprintf(b, sizeof b, "%s", ui_text(state == BIOS_NO_COPY ? "BIOS를 복사하지 못했습니다. 카드 공간을 확인하세요" : "아직 BIOS 파일을 찾지 못했습니다"));
    CAP(b, F_LIST, 17, 76, 362, LEFT, 515, T->text);
}
