// See notice.h. Colours are those of the dashboard, shapes those of its boxes. Positions here are pixels of 640x480, as in guide.c.
#include "notice.h"
#include "guide.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#define K 1.6f
static const struct { uint32_t box, edge, text, soft, accent, rest; } skin[3] = {
    {0x33204F, 0x775F93, 0xFDEFE6, 0xCCB6ED, 0xD9B5FC, 0x553973},
    {0xF4F5F8, 0xCFD1DA, 0x0A0A0F, 0x5A5F6A, 0xF2415D, 0xD9DBE1},
    {0x19191D, 0x42424B, 0xFCFCFB, 0xC1C1CB, 0xFF505E, 0x37373D},
};
int notice_read(const char *dir, int *percent) {
    char p[300], b[48], what[16], rest; int v; snprintf(p, sizeof p, "%s/osd", dir); FILE *f = fopen(p, "r"); if (!f) return NOTICE_NONE;
    int ok = fgets(b, sizeof b, f) && strchr(b, '\n') && sscanf(b, "%15s %d %c", what, &v, &rest) == 2 && v >= 0 && v <= 100; fclose(f);
    if (!ok) return NOTICE_NONE;
    *percent = v; return !strcmp(what, "volume") ? NOTICE_VOLUME : !strcmp(what, "brightness") ? NOTICE_BRIGHTNESS : NOTICE_NONE;
}
static void line(canvas *c, float x0, float y0, float x1, float y1, float t, uint32_t rgb) { const float p[2][3] = {{x0 * K, y0 * K, t * K}, {x1 * K, y1 * K, t * K}}; stroke(c, p, 2, 0, rgb); }
static void wave(canvas *c, float x, float y, float r, uint32_t rgb) {
    float p[13][3]; for (int i = 0; i < 13; i++) { float a = (i - 6) * 0.13f; p[i][0] = (x + r * cosf(a)) * K; p[i][1] = (y + r * sinf(a)) * K; p[i][2] = 2 * K; }
    stroke(c, (const float (*)[3])p, 13, 0, rgb);
}
void notice_level(canvas *c, int theme, int kind, int percent) {
    if (theme < 0 || theme > 2) theme = 0;
    float x = 190, y = 16, w = 260, h = 46, m = y + h / 2, i = x + 28;
    round_rect(c, x * K, y * K, w * K, h * K, 12 * K, skin[theme].box); round_box(c, x * K, y * K, w * K, h * K, 12 * K, 1.2f * K, skin[theme].edge);
    uint32_t ink = skin[theme].text;
    if (kind == NOTICE_VOLUME) {
        const float body[6][2] = {{(i - 10) * K, (m - 4) * K}, {(i - 5) * K, (m - 4) * K}, {(i + 1) * K, (m - 9) * K}, {(i + 1) * K, (m + 9) * K}, {(i - 5) * K, (m + 4) * K}, {(i - 10) * K, (m + 4) * K}};
        polygon(c, body, 6, ink);
        if (!percent) { line(c, i + 5, m - 4, i + 13, m + 4, 2, ink); line(c, i + 13, m - 4, i + 5, m + 4, 2, ink); }
        else { wave(c, i - 1, m, 8, ink); if (percent > 50) wave(c, i - 1, m, 13, ink); }
    } else {
        disc(c, i * K, m * K, 5 * K, ink);
        for (int k = 0; k < 8; k++) { float a = k * 0.7853982f; line(c, i + 8.5f * cosf(a), m + 8.5f * sinf(a), i + 11.5f * cosf(a), m + 11.5f * sinf(a), 2, ink); }
    }
    float b = x + 52, long_ = 134, on = long_ * percent / 100;
    round_rect(c, b * K, (m - 4) * K, long_ * K, 8 * K, 4 * K, skin[theme].rest);
    if (percent) round_rect(c, b * K, (m - 4) * K, (on < 8 ? 8 : on) * K, 8 * K, 4 * K, skin[theme].accent);
    char s[8]; snprintf(s, sizeof s, "%d%%", percent); guide_caption(c, s, F_LIST, 18, x + w - 14, m, RIGHT, 56, ink);
}
void notice_words(canvas *c, int theme, const char *what, const char *more) {
    if (theme < 0 || theme > 2) theme = 0;
    float x = 50, y = 16, w = 540, h = more ? 72 : 46;
    round_rect(c, x * K, y * K, w * K, h * K, 12 * K, skin[theme].box); round_box(c, x * K, y * K, w * K, h * K, 12 * K, 1.2f * K, skin[theme].edge);
    guide_caption(c, what, F_LIST, 18, 320, y + 23, CENTER, w - 32, skin[theme].accent);
    if (more) guide_caption(c, more, F_INFO, 16, 320, y + 50, CENTER, w - 32, skin[theme].soft);
}
