// See dash.h. Every position is a pixel of the user's pictures (1448x1086); P() turns it into the 1024x768 of draw.h.
#include "dash.h"
#include "ui_lang.h"
#include "gopts.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define P(v) ((v) * (1024.f / 1448))
#define PI 3.14159265f

static const struct colours {
    const char *name;
    uint32_t bg, text, soft, label, arc, rest, line, box, edge, sel, sel_text, exit, accent, disabled;
} themes_[3] = {
    {"navy",  0x1B0A38, 0xFDEFE6, 0xCCB6ED, 0xDAB6FC, 0xD9B5FC, 0x553973, 0x624981, 0x33204F, 0x775F93, 0xD4BDEE, 0x1B0437, 0xFF8690, 0xD4BDEE, 0x967FAB},
    {"light", 0xFEFEFE, 0x0A0A0F, 0x5A5F6A, 0x505563, 0xF2415D, 0xE4E5EB, 0xD9DBE1, 0xF4F5F8, 0xCFD1DA, 0xFEDDE2, 0x0A060D, 0xC93246, 0xDF2945, 0x878994},
    {"black", 0x000000, 0xFCFCFB, 0xC1C1CB, 0xD7D7E0, 0xFF505E, 0x303035, 0x37373D, 0x19191D, 0x42424B, 0x302F34, 0xFDFCFE, 0xFF6877, 0xFF505E, 0x8C8C96},
};
int dash_theme(const char *name) { for (int i = 0; i < 3; i++) if (name && !strcmp(themes_[i].name, name)) return i; return 0; }

static float put_text(canvas *c, int role, float size, const char *s, float x, float y, int align, float maxw, uint32_t rgb) {      // size at 640x480
    role_size(role, size);
    if (maxw && language != KOREAN) {
        float width = text_width(c, role, s);
        if (width > P(maxw)) role_size(role, fmaxf(12.f, size * P(maxw) / width - .15f));
    }
    float w = text(c, role, s, P(x), P(y), align, maxw > 0 ? P(maxw) : 0, rgb); role_size(role, 0); return w / P(1);
}
void dash_guide(canvas *c, const struct dash_view *v, struct guide *g) {
    const struct colours *t=&themes_[v->theme];
    g->bg=t->bg; g->text=t->text; g->muted=t->soft; g->accent=t->accent;
    g->sel=t->sel; g->ink=t->sel_text; g->line=t->edge;
    clear(c,g->bg);
    guide_caption(c,"2wist",F_TITLE,22,22,18,LEFT,126,g->text);
    char status[64];
    snprintf(status,sizeof status,"%s    %02d:%02d",ui_text("일시 정지"),v->hour,v->minute);
    guide_caption(c,status,F_LIST,16,616,18,RIGHT,356,g->muted);
    hline(c,20,1004,59,1.4f,t->line);
    hline(c,20,1004,701,1.4f,t->line);
    guide_draw(c,g);
}
static void line_of(canvas *c, float t, uint32_t rgb, int closed, int n, const float (*p)[2]) {
    float q[16][3]; for (int i = 0; i < n; i++) { q[i][0] = P(p[i][0]); q[i][1] = P(p[i][1]); q[i][2] = P(t); }
    if (!closed) for (int i = 0; i + 1 < n; i++) stroke(c, (const float (*)[3])(q + i), 2, 0, rgb);          // piece by piece: round corners
    else for (int i = 0; i < n; i++) { float e[2][3]; memcpy(e[0], q[i], sizeof e[0]); memcpy(e[1], q[(i + 1) % n], sizeof e[1]); stroke(c, (const float (*)[3])e, 2, 0, rgb); }
}
#define LINE(t, rgb, closed, ...) do { static const float p_[][2] = {__VA_ARGS__}; line_of(c, t, rgb, closed, sizeof p_ / sizeof p_[0], p_); } while (0)
static void bow(canvas *c, float x, float y, float r, float t, float a0, float a1, uint32_t rgb) {          // degrees, clockwise from the right
    float p[121][3]; int n = 2 + (int)(fabsf(a1 - a0) / 2.6f); if (n > 121) n = 121;
    for (int i = 0; i < n; i++) { float a = (a0 + (a1 - a0) * i / (n - 1)) * PI / 180; p[i][0] = P(x + r * cosf(a)); p[i][1] = P(y + r * sinf(a)); p[i][2] = P(t); }
    stroke(c, (const float (*)[3])p, n, 0, rgb);
}

// ---------------------------------------------------------------- icons, drawn as in the pictures
static void i_clock(canvas *c, float x, float y, uint32_t rgb, int back) {
    float h[3][2] = {{x - (back ? 0 : 1), y - 15}, {x - (back ? 0 : 1), y + 2}, {x + 11, y + 8}};
    if (!back) ring(c, P(x), P(y), P(28), P(5), rgb);
    else {
        bow(c, x + 3, y, 28, 5, 105, -150, rgb);
        float a[3][2] = {{x - 33, y - 14}, {x - 24, y - 6}, {x - 14, y - 15}}; line_of(c, 5, rgb, 1, 3, (const float (*)[2])a);
        bow(c, x + 3, y, 28, 5, 125, 150, rgb);
    }
    line_of(c, 5, rgb, 0, 3, (const float (*)[2])h);
}
static void i_save(canvas *c, uint32_t rgb) {
    LINE(5.5f, rgb, 1, {127, 910}, {164, 910}, {177, 923}, {177, 957}, {172, 963}, {127, 963}, {121, 957}, {121, 916});
    LINE(5, rgb, 0, {134, 911}, {134, 926}, {161, 926}, {161, 911}); LINE(5, rgb, 0, {152, 915}, {152, 918});
    LINE(5, rgb, 0, {133, 962}, {133, 943}, {165, 943}, {165, 962});
}
static void i_folder(canvas *c, uint32_t rgb) { LINE(5.5f, rgb, 1, {439, 912}, {457, 912}, {466, 922}, {489, 922}, {495, 928}, {495, 956}, {489, 962}, {439, 962}, {433, 956}, {433, 918}); }
static void i_gear(canvas *c, float x, float y, float k, uint32_t rgb) {
    float p[97][3];
    for (int i = 0; i < 96; i++) { float a = i * PI / 48, w = cosf(a * 8), r = 31.5f + 4.7f * (w > 0 ? powf(w, .55f) : -powf(-w, .55f)); p[i][0] = P(x + k * r * cosf(a)); p[i][1] = P(y + k * r * sinf(a)); p[i][2] = P(5.5f * k); }
    stroke(c, (const float (*)[3])p, 96, 1, rgb); ring(c, P(x), P(y), P(12.5f * k), P(5.5f * k), rgb);
}
static void i_door(canvas *c, uint32_t rgb) {
    round_box(c, P(1140), P(905), P(41), P(61), P(5), P(5.5f), rgb); disc(c, P(1168), P(936), P(4), rgb);
    LINE(5.5f, rgb, 0, {1191, 936}, {1213, 936}); LINE(5.5f, rgb, 0, {1203, 925}, {1214, 936}, {1203, 947});
}
static void chevron(canvas *c, float x, float y, int right, uint32_t rgb) {
    float d = right ? 9 : -9, p[3][2] = {{x - d, y - 16}, {x + d, y}, {x - d, y + 16}}; line_of(c, 6, rgb, 0, 3, (const float (*)[2])p);
}
static void gauge(canvas *c, const struct colours *t, float x, float part, const char *name, const char *value, float size, const char *below) {
    enum { FROM = 128, ALL = 284 };
    part = part < 0 ? 0 : part > 1 ? 1 : part;
    if (part < 1) bow(c, x, 327, 163, 16, FROM + ALL * part, FROM + ALL, t->rest);
    if (part > 0) bow(c, x, 327, 163, 16, FROM, FROM + ALL * part, t->arc);
    put_text(c, F_LIST, 17, name, x, 247, CENTER, 0, t->label);
    put_text(c, F_TITLE, size, value, x, 340, CENTER, 316, t->text);
    put_text(c, F_LIST, 16, below, x, 461, CENTER, 252, t->soft);
}

static void draw_ram(canvas *c, const struct dash_view *v, const struct colours *t) {
    char pct[20] = "--", number[64];
    snprintf(number, sizeof number, "%s", ui_text("정보 없음"));
    double fraction = 0;
    if (v->ram_total > 0 && v->ram_used >= 0 && v->ram_used <= v->ram_total) {
        fraction = (double)v->ram_used / v->ram_total;
        snprintf(pct, sizeof pct, "%d%%", (int)(fraction * 100 + .5));
        snprintf(number, sizeof number, "%.2f / %.2f GiB", v->ram_used / 1048576., v->ram_total / 1048576.);
    }
    put_text(c, F_TITLE, 17, "RAM", 52, 560, LEFT, 0, t->text);
    put_text(c, F_LIST, 17, pct, 278, 560, RIGHT, 0, t->text);
    const float track = 750;
    round_rect(c, P(320), P(551), P(track), P(18), P(9), t->rest);
    if (fraction > 0) {
        float w = track * fraction;
        round_rect(c, P(320), P(551), P(w), P(18), P(fminf(9, w / 2)), t->arc);
    }
    put_text(c, F_LIST, 16, number, 1396, 560, RIGHT, 302, t->soft);
}

static void hms(char *o, size_t n, long s) { if (s < 0) s = 0; snprintf(o, n, "%02ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60); }

// ---------------------------------------------------------------- the two pages
static const struct { float x, w; } buttons[4] = {{38, 334}, {385, 334}, {731, 333}, {1077, 334}};
enum { ROW_Y = 148, ROW_H = 112 };
static void head(canvas *c, const struct colours *t) { hline(c, P(38), P(1411), P(130.5f), P(2), t->line); }

static void draw_board(canvas *c, const struct dash_view *v, const struct colours *t) {
    char b[64];
    snprintf(b, sizeof b, "%02d:%02d", v->hour, v->minute); put_text(c, F_TITLE, 20, b, 1400, 69.5f, RIGHT, 0, t->soft);
    if (v->battery >= 0) {
        snprintf(b, sizeof b, "%d%%", v->battery); float x = 1235 - put_text(c, F_TITLE, 20, b, 1235, 69.5f, RIGHT, 0, t->text) - 85;      // the icon goes with the number: 100% is wider
        round_box(c, P(x), P(55), P(56), P(30.5f), P(7), P(4.5f), t->text);
        float w = 37 * (v->battery > 100 ? 100 : v->battery) / 100.f + 1; round_rect(c, P(x + 7.5f), P(62.5f), P(w), P(15.5f), P(2), t->text);
        float nub[2][2] = {{x + 61.5f, 66}, {x + 61.5f, 74}}; line_of(c, 5, t->text, 0, 2, (const float (*)[2])nub);
    }
    put_text(c, F_TITLE, 23, v->title, 48, 68, LEFT, v->battery < 0 ? 1150 : 945, t->text);
    head(c, t);

    char val[24], below[32];
    if (v->speed >= 0) snprintf(val, sizeof val, "%d%%", v->speed); else strcpy(val, "--");
    if (v->fps >= 0) snprintf(below, sizeof below, "%d FPS", v->fps); else strcpy(below, "-- FPS");
    gauge(c, t, 263, v->speed / 100.f, ui_text("속도"), val, 42, v->paused ? ui_text("일시 정지") : below);
    if (v->cpu_c >= 0) snprintf(val, sizeof val, "%d°C", v->cpu_c); else strcpy(val, "--");
    if (v->cpu_mhz > 0) snprintf(below, sizeof below, "%.2f GHz", v->cpu_mhz / 1000.); else strcpy(below, "-- GHz");
    gauge(c, t, 724, v->cpu_c / 100.f, "CPU", val, 42, below);
    if (v->gpu_c >= 0) snprintf(val, sizeof val, "%d°C", v->gpu_c); else strcpy(val, "--");
    if (v->gpu_mhz > 0) snprintf(below, sizeof below, "%d MHz", v->gpu_mhz); else strcpy(below, "-- MHz");
    gauge(c, t, 1185, v->gpu_c / 100.f, "GPU", val, 42, below);
    draw_ram(c, v, t);

    hline(c, P(38), P(1411), P(612), P(2), t->line);
    vline(c, P(724), P(637), P(693), P(2), t->line);
    for (int i = 0; i < 2; i++) {
        float x = i ? 725 : 38;
        i_clock(c, x + 52, 665, t->soft, i);
        put_text(c, F_INFO, 16, i ? ui_text("누적 플레이") : ui_text("이번 플레이"), x + 106, 665, LEFT, 220, t->soft);
        hms(b, sizeof b, i ? v->total : v->play);
        put_text(c, F_TITLE, 19, b, x + 645, 665, RIGHT, 327, t->text);
    }

    round_rect(c, P(38), P(724), P(1373), P(112), P(20), t->box);
    chevron(c, 106, 780, 0, t->text); chevron(c, 499, 780, 1, t->text);
    snprintf(b, sizeof b, ui_text("슬롯 %d / 10"), v->slot);
    put_text(c, F_TITLE, 18, b, 302, 780, CENTER, 290, t->text);
    if (v->busy || v->ago < 60)
        snprintf(b, sizeof b, "%s", ui_text(v->busy ? "저장 중" : v->ago < 0 ? "빈 슬롯" : "방금 저장"));
    else if (v->ago < 3600) snprintf(b, sizeof b, ui_text("%ld분 전 저장"), v->ago / 60); else if (v->ago < 86400) snprintf(b, sizeof b, ui_text("%ld시간 전 저장"), v->ago / 3600); else snprintf(b, sizeof b, ui_text("%ld일 전 저장"), v->ago / 86400);
    put_text(c, F_LIST, 17, b, 1366, 780, RIGHT, 733, t->soft);

    const char *const names[] = {ui_text("저장"), ui_text("불러오기"), ui_text("설정"), ui_text("나가기")};
    static const float icon_mid[] = {149, 464, 841, 1177};
    static const float icon_w[] = {62, 68, 72, 80};
    for (int i = 0; i < 4; i++) {
        int on = v->focus == i, off = (i == D_LOAD && v->ago < 0) || (i <= D_LOAD && v->busy);
        uint32_t ink = off ? t->disabled : on ? t->sel_text : t->text;
        float x = buttons[i].x, w = buttons[i].w;
        if (on) round_rect(c, P(x), P(874), P(w), P(124), P(20), t->sel);
        round_box(c, P(x), P(874), P(w), P(124), P(20), P(on ? 4 : 2), on ? t->accent : t->edge);
        // Center the icon and translated label as a unit within the original hit area.
        const float gap = 20, room = w - 44 - icon_w[i] - gap;
        float size = 18;
        role_size(F_LIST, size);
        float tw = text_width(c, F_LIST, names[i]) / P(1);
        if (tw > room) {
            size = fmaxf(12, size * room / tw - .15f);
            role_size(F_LIST, size);
            tw = fminf(room, text_width(c, F_LIST, names[i]) / P(1));
        }
        float start = x + (w - icon_w[i] - gap - tw) * .5f;
        canvas icon = *c;
        icon.ox += P(start + icon_w[i] * .5f - icon_mid[i]) * c->s;
        if (i == D_SAVE) i_save(&icon, ink); else if (i == D_LOAD) i_folder(&icon, ink);
        else if (i == D_SET) i_gear(&icon, 841, 937, .92f, ink); else i_door(&icon, on && !v->theme ? ink : t->exit);
        text(c, F_LIST, names[i], P(start + icon_w[i] + gap), P(936), LEFT, P(room), ink);
        role_size(F_LIST, 0);
    }
    const char *hint = v->ask == D_EXIT ? ui_text("한 번 더 누르면 저장하지 않고 종료합니다") :
                       v->ask == D_LOAD ? ui_text("한 번 더 누르면 현재 진행을 잃고 불러옵니다") :
                       v->paused ? ui_text("L / R   슬롯 이동       A   선택       B   계속하기") : "";
    put_text(c, F_INFO, 14, hint, 724, 1043, CENTER, 1360, v->ask >= 0 ? t->exit : t->soft);
}
static void key(canvas *c, const struct colours *t, float x, const char *k, const char *what) {
    ring(c, P(x + 23), P(1025), P(21), P(3), t->text);
    put_text(c, F_LIST, 14, k, x + 23, 1025, CENTER, 0, t->text);
    put_text(c, F_INFO, 16, what, x + 60, 1025, LEFT, x < 300 ? 175 : x < 500 ? 132 : 430, t->text);
}
enum { TAB_X = 330, TAB_W = 176, TAB_END = TAB_X + TAB_W * GOPT_CATS };
static int can_reset(const struct dash_view *v) {
    int index = v->page * DASH_LINES + v->line;
    return index >= 0 && index < v->n_rows && v->rows[index].mine && !v->rows[index].opens;
}
static void draw_settings(canvas *c, const struct dash_view *v, const struct colours *t) {
    int pages = (v->n_rows + DASH_LINES - 1) / DASH_LINES; char b[24];
    chevron(c, 57, 68, 0, t->soft);
    put_text(c, F_TITLE, 20, v->sub ? ui_text(gopt_subs[v->sub]) : ui_text("설정"), 92, 68, LEFT, v->sub ? 850 : 158, t->text);
    put_text(c, F_INFO, 15, ui_text("이 게임에만 적용"), 1400, 68, RIGHT, 285, t->soft);
    head(c, t);
    if (!v->sub) {
        for (int i = 0; i < 2; i++) {
            float x = i ? TAB_END + 38 : TAB_X - 38;
            round_box(c, P(x - 26), P(45), P(52), P(44), P(9), P(3), t->soft);
            put_text(c, F_LIST, 14, i ? "R" : "L", x, 67, CENTER, 0, t->text);
        }
        for (int i = 0; i < GOPT_CATS; i++) {
            float x = TAB_X + (i + .5f) * TAB_W;
            put_text(c, F_LIST, 17, ui_text(gopt_cats[i]), x, 67, CENTER, TAB_W - 20, v->tab == i ? t->text : t->soft);
            if (v->tab == i) round_rect(c, P(x - 66), P(99), P(132), P(8), P(4), t->accent);
        }
    }
    for (int i = 0; i < DASH_LINES && v->page * DASH_LINES + i < v->n_rows; i++) {
        const struct dash_row *r = &v->rows[v->page * DASH_LINES + i];
        float y = ROW_Y + i * ROW_H, m = y + ROW_H / 2.f;
        int on = v->line == i;
        uint32_t ink = on ? t->sel_text : t->text, soft = on ? t->sel_text : t->soft;
        uint32_t arrow = on && !v->theme ? ink : t->accent;
        if (on) {
            round_rect(c, P(38), P(y + 4), P(1373), P(ROW_H - 8), P(18), t->sel);
            if (v->theme == 2) round_rect(c, P(38), P(y + 19), P(8), P(ROW_H - 38), P(4), t->accent);
        } else if (i && v->line != i - 1) hline(c, P(48), P(1400), P(y), P(1.6f), t->line);
        if (r->mine) disc(c, P(70), P(m), P(8), arrow);
        put_text(c, F_LIST, 18, ui_text(r->name), 94, r->hint ? m - 20 : m, LEFT, 765, ink);
        if (r->hint) put_text(c, F_INFO, 14, ui_text(r->hint), 94, m + 26, LEFT, 810, soft);
        put_text(c, F_LIST, 18, r->opens ? ui_text("열기") : ui_text(r->value), 1146, m, CENTER, 355, soft);
        if (on && !r->opens) chevron(c, 928, m, 0, arrow);
        if (on || r->opens) chevron(c, 1364, m, 1, on ? arrow : t->soft);
    }
    hline(c, P(38), P(1411), P(960), P(2), t->line);
    int row = v->page * DASH_LINES + v->line;
    if (row < v->n_rows) key(c, t, 58, "A", v->rows[row].opens ? ui_text("열기") : ui_text("바꾸기"));
    key(c, t, 310, "B", ui_text("뒤로"));
    if (can_reset(v)) key(c, t, 520, "X", ui_text("전체 따르기"));
    if (pages > 1) {
        chevron(c, 1135, 1025, 0, t->soft);
        snprintf(b, sizeof b, "%d / %d", v->page + 1, pages);
        put_text(c, F_LIST, 17, b, 1250, 1025, CENTER, 0, t->text);
        chevron(c, 1365, 1025, 1, t->soft);
    }
}
void dash_draw(canvas *c, const struct dash_view *v) {
    const struct colours *t = &themes_[v->theme >= 0 && v->theme < 3 ? v->theme : 0]; clear(c, t->bg);
    if (v->settings) draw_settings(c, v, t); else draw_board(c, v, t);
}
int dash_hit(const struct dash_view *v, float x, float y) {             // generous: a finger is wide
    if (!(x >= 0 && x <= 1 && y >= 0 && y <= 1)) return D_NONE;
    x *= 1448; y *= 1086;
    if (v->settings) {
        if (y < 138) {
            if (v->sub) return x < 430 ? D_BACK : D_NONE;
            if (x < TAB_X - 74) return D_BACK;
            if (x < TAB_X) return D_TAB + (v->tab + GOPT_CATS - 1) % GOPT_CATS;
            if (x < TAB_END) return D_TAB + (int)((x - TAB_X) / TAB_W);
            return x < TAB_END + 85 ? D_TAB + (v->tab + 1) % GOPT_CATS : D_NONE;
        }
        if (y >= 960) {
            if (x < 276 && v->n_rows) return D_APPLY;
            if (x >= 276 && x < 485) return D_BACK;
            if (x >= 485 && x < 805 && can_reset(v)) return D_RESET;
            if (v->n_rows > DASH_LINES && x > 1055) {
                if (x < 1200) return D_PAGE_PREV;
                if (x > 1300) return D_PAGE_NEXT;
            }
            return D_NONE;
        }
        int i = (int)((y - ROW_Y) / ROW_H); if (y < ROW_Y || i >= DASH_LINES || v->page * DASH_LINES + i >= v->n_rows) return D_NONE;
        const struct dash_row *r = &v->rows[v->page * DASH_LINES + i];
        return D_ROW + 3 * i + (r->opens ? 2 : x < 863 ? 1 : x < 1000 ? 0 : 2);
    }
    if (!v->busy && y >= 712 && y < 848) return x < 200 ? D_PREV : x > 405 && x < 600 ? D_NEXT : D_NONE;
    if (y >= 862 && y < 1014) for (int i = 0; i < 4; i++) if (x >= buttons[i].x - 6 && x < buttons[i].x + buttons[i].w + 6)
        return (v->busy && i <= D_LOAD) || (i == D_LOAD && v->ago < 0) ? D_NONE : i;
    return D_NONE;
}
