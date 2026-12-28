// Software drawing for the 2wist game list. See draw.h.
#define _GNU_SOURCE
#include "draw.h"
#include "simd.h"
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wcast-qual"
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#pragma GCC diagnostic pop

#define PI 3.14159265f

// ---------------------------------------------------------------- canvas
static float clip0, clip1, clip_soft;
void canvas_init(canvas *c, uint32_t *px, int w, int h) {
    float sx = w / 1024.f, sy = h / 768.f;
    c->px = px; c->w = w; c->h = h; c->s = sx < sy ? sx : sy; c->alpha = 256;
    c->ox = (w - 1024 * c->s) / 2; c->oy = (h - 768 * c->s) / 2;
}
void clear(canvas *c, uint32_t rgb) { for (size_t i = 0, n = (size_t)c->w * c->h; i < n; i++) c->px[i] = rgb; }
void clip_x(canvas *c, float x0, float x1, float soft) { clip0 = c->ox + x0 * c->s; clip1 = x1 > x0 ? c->ox + x1 * c->s : 0; clip_soft = soft * c->s; }
static inline uint32_t mix(uint32_t d, uint32_t s, uint32_t a) {        // a = 0..256
    uint32_t rb = ((d & 0xff00ff) * (256 - a) + (s & 0xff00ff) * a) >> 8, g = ((d & 0xff00) * (256 - a) + (s & 0xff00) * a) >> 8;
    return (rb & 0xff00ff) | (g & 0xff00);
}
static void blit_mask(canvas *c, const uint8_t *m, int x, int y, int w, int h, uint32_t rgb) {
    int cl = clip1 > 0 ? (int)clip0 : 0, cr = clip1 > 0 ? (int)clip1 : c->w, al = c->alpha;
    if (cl < 0) cl = 0;
    if (cr > c->w) cr = c->w;
    int x0 = x < cl ? cl - x : 0, x1 = x + w > cr ? cr - x : w, soft = clip1 > 0 ? (int)clip_soft : 0;
    if (al <= 0) return;
    for (int j = y < 0 ? -y : 0; j < h && y + j < c->h; j++) {
        uint32_t *d = c->px + (size_t)(y + j) * c->w; const uint8_t *s = m + (size_t)j * w;
        if (al >= 256 && !soft) { for (int i = x0; i < x1; i++) if (s[i]) d[x + i] = s[i] == 255 ? rgb : mix(d[x + i], rgb, s[i] + (s[i] >> 7)); continue; }
        for (int i = x0; i < x1; i++) if (s[i]) {
            int a = (s[i] + (s[i] >> 7)) * al >> 8, e = x + i - cl < cr - 1 - x - i ? x + i - cl : cr - 1 - x - i;
            d[x + i] = mix(d[x + i], rgb, e < soft ? a * (e + 1) / (soft + 1) : a);
        }
    }
}
// Kept this plain on purpose: gcc makes eight or sixteen bytes at a time out of it, on the PC and on the handheld alike.
void mix_rows(uint32_t *d, const uint32_t *a, const uint32_t *b, size_t n, int t) {
    uint8_t *o = (uint8_t *)d; const uint8_t *p = (const uint8_t *)a, *q = (const uint8_t *)b; uint16_t v = t, u = 256 - t;
#pragma GCC ivdep
    for (size_t i = 0; i < n * 4; i++) o[i] = (uint16_t)(p[i] * u + q[i] * v) >> 8;
}
void fade_rows(uint32_t *d, const uint32_t *a, uint32_t rgb, size_t n, int t) {
    uint8_t *o = (uint8_t *)d; const uint8_t *p = (const uint8_t *)a; uint16_t u = 256 - t, k[8];
    for (int i = 0; i < 8; i++) k[i] = ((rgb >> (i & 3) * 8) & 255) * t;
#pragma GCC ivdep
    for (size_t j = 0; j < n / 2; j++) for (int i = 0; i < 8; i++) o[j * 8 + i] = (uint16_t)(p[j * 8 + i] * u + k[i]) >> 8;
    if (n & 1) for (size_t i = n * 4 - 4; i < n * 4; i++) o[i] = (uint16_t)(p[i] * u + k[i & 3]) >> 8;
}

// ---------------------------------------------------------------- outlines to coverage
// A path is a list of straight edges. Each edge adds its exact covered area to a row of numbers, whose running sum is the
// coverage of the pixel; overlapping parts with the same direction stay full.
struct path { float (*p)[4]; int n, cap; float x0, y0, x1, y1, cx, cy, sx, sy; };
static struct path pa;                                                  // reused, so that drawing does not allocate all the time
static float *acc; static uint8_t *cov; static size_t acc_cap;
static void p_reset(void) { pa.n = 0; pa.x0 = pa.y0 = 1e9f; pa.x1 = pa.y1 = -1e9f; }
static void p_edge(float ax, float ay, float bx, float by) {
    if (pa.n == pa.cap) {
        int cap = pa.cap ? pa.cap * 2 : 256; void *q = realloc(pa.p, cap * sizeof *pa.p);
        if (!q) return;
        pa.p = q; pa.cap = cap;
    }
    float *e = pa.p[pa.n++]; e[0] = ax; e[1] = ay; e[2] = bx; e[3] = by;
}
static void p_see(float x, float y) { if (x < pa.x0) pa.x0 = x; if (x > pa.x1) pa.x1 = x; if (y < pa.y0) pa.y0 = y; if (y > pa.y1) pa.y1 = y; }
static void p_move(float x, float y) { pa.cx = pa.sx = x; pa.cy = pa.sy = y; p_see(x, y); }
static void p_line(float x, float y) { p_edge(pa.cx, pa.cy, x, y); pa.cx = x; pa.cy = y; p_see(x, y); }
static void p_close(void) { if (pa.cx != pa.sx || pa.cy != pa.sy) p_line(pa.sx, pa.sy); }
static void p_quad(float x1, float y1, float x, float y) {
    float ax = pa.cx, ay = pa.cy, dd = hypotf(ax - 2 * x1 + x, ay - 2 * y1 + y); int n = 1 + (int)sqrtf(dd * 2.5f);
    for (int i = 1; i <= n; i++) { float t = (float)i / n, u = 1 - t; p_line(u * u * ax + 2 * u * t * x1 + t * t * x, u * u * ay + 2 * u * t * y1 + t * t * y); }
}
static void p_cubic(float x1, float y1, float x2, float y2, float x, float y) {
    float ax = pa.cx, ay = pa.cy, d1 = hypotf(ax - 2 * x1 + x2, ay - 2 * y1 + y2), d2 = hypotf(x1 - 2 * x2 + x, y1 - 2 * y2 + y);
    int n = 1 + (int)sqrtf((d1 > d2 ? d1 : d2) * 7.5f);
    for (int i = 1; i <= n; i++) {
        float t = (float)i / n, u = 1 - t, a = u * u * u, b = 3 * u * u * t, g = 3 * u * t * t, k = t * t * t;
        p_line(a * ax + b * x1 + g * x2 + k * x, a * ay + b * y1 + g * y2 + k * y);
    }
}
static void acc_line(float *a, int w, int h, float x0, float y0, float x1, float y1) {
    if (y0 == y1) return;
    float dir = 1, t;
    if (y0 > y1) { dir = -1; t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
    float dxdy = (x1 - x0) / (y1 - y0), x = x0;
    int yb = (int)y0, ye = (int)ceilf(y1);
    if (ye > h) ye = h;
    for (int y = yb; y < ye; y++) {
        float *r = a + (size_t)y * w, top = y0 > y ? y0 : y, bot = y1 < y + 1 ? y1 : y + 1, dy = bot - top;
        if (dy <= 0) continue;
        float xn = x + dxdy * dy, d = dy * dir, l = x < xn ? x : xn, g = x < xn ? xn : x;
        if (l < 0) l = 0;
        if (g > w - 2) g = w - 2;
        if (l > g) l = g;
        float lf = floorf(l), gc = ceilf(g); int li = (int)lf, gi = (int)gc;
        if (gi <= li + 1) { float m = 0.5f * (l + g) - lf; r[li] += d - d * m; r[li + 1] += d * m; }
        else {
            float s = 1 / (g - l), f = l - lf, a0 = 0.5f * s * (1 - f) * (1 - f), e = g - gc + 1, am = 0.5f * s * e * e;
            r[li] += d * a0;
            if (gi == li + 2) r[li + 1] += d * (1 - a0 - am);
            else {
                float a1 = s * (1.5f - f);
                r[li + 1] += d * (a1 - a0);
                for (int i = li + 2; i < gi - 1; i++) r[i] += d * s;
                r[gi - 1] += d * (1 - (a1 + (gi - li - 3) * s) - am);
            }
            r[gi] += d * am;
        }
        x = xn;
    }
}
// The path as an 8-bit mask, valid until the next call. NULL = nothing to draw
static uint8_t *p_mask(int *x, int *y, int *w, int *h) {
    if (!pa.n || !(pa.x1 >= pa.x0) || pa.x1 - pa.x0 > 8192 || pa.y1 - pa.y0 > 8192) return NULL;
    *x = (int)floorf(pa.x0) - 1; *y = (int)floorf(pa.y0); *w = (int)ceilf(pa.x1) - *x + 3; *h = (int)ceilf(pa.y1) - *y + 1;
    size_t n = (size_t)*w * *h;
    if (n > acc_cap) {
        free(acc); free(cov); acc = malloc(n * sizeof *acc); cov = malloc(n); acc_cap = acc && cov ? n : 0;
        if (!acc_cap) { free(acc); free(cov); acc = NULL; cov = NULL; return NULL; }
    }
    memset(acc, 0, n * sizeof *acc);
    for (int i = 0; i < pa.n; i++) acc_line(acc, *w, *h, pa.p[i][0] - *x, pa.p[i][1] - *y, pa.p[i][2] - *x, pa.p[i][3] - *y);
    for (int j = 0; j < *h; j++) {
        float s = 0; const float *a = acc + (size_t)j * *w; uint8_t *o = cov + (size_t)j * *w;
        for (int i = 0; i < *w; i++) { s += a[i]; float v = fabsf(s); o[i] = v >= 1 ? 255 : (uint8_t)(v * 255 + 0.5f); }
    }
    return cov;
}
static void p_fill(canvas *c, uint32_t rgb) { int x, y, w, h; uint8_t *m = p_mask(&x, &y, &w, &h); if (m) blit_mask(c, m, x, y, w, h, rgb); }

// ---------------------------------------------------------------- shapes
#define X(v) (c->ox + (v) * c->s)
#define Y(v) (c->oy + (v) * c->s)
static void arc(float x, float y, float r, float a0, float a1) {       // line to the start, then along the arc
    int n = 2 + (int)(fabsf(a1 - a0) * sqrtf(r) * 1.6f);
    for (int i = 0; i <= n; i++) { float a = a0 + (a1 - a0) * i / n; p_line(x + r * cosf(a), y + r * sinf(a)); }
}
static void p_circle(float x, float y, float r, int hole) { p_move(x + r, y); arc(x, y, r, 0, hole ? -2 * PI : 2 * PI); p_close(); }
static void p_rrect(float x, float y, float w, float h, float r, int hole) {
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r < 0) r = 0;
    p_move(x + r, y);
    if (!hole) { arc(x + w - r, y + r, r, -PI / 2, 0); arc(x + w - r, y + h - r, r, 0, PI / 2); arc(x + r, y + h - r, r, PI / 2, PI); arc(x + r, y + r, r, PI, PI * 1.5f); }
    else { arc(x + r, y + r, r, PI * 1.5f, PI); arc(x + r, y + h - r, r, PI, PI / 2); arc(x + w - r, y + h - r, r, PI / 2, 0); arc(x + w - r, y + r, r, 0, -PI / 2); }
    p_close();
}
void rect(canvas *c, float x, float y, float w, float h, uint32_t rgb) {
    p_reset(); p_move(X(x), Y(y)); p_line(X(x + w), Y(y)); p_line(X(x + w), Y(y + h)); p_line(X(x), Y(y + h)); p_close(); p_fill(c, rgb);
}
// Lines end on a whole pixel, so that the main row is full and a thickness over one pixel only adds a soft row beside it.
void hline(canvas *c, float x0, float x1, float y, float t, uint32_t rgb) {
    t *= c->s; if (t < 1) t = 1;
    float b = floorf(Y(y) + t / 2 + 0.5f), l = X(x0), r = X(x1);
    p_reset(); p_move(l, b - t); p_line(r, b - t); p_line(r, b); p_line(l, b); p_close(); p_fill(c, rgb);
}
void vline(canvas *c, float x, float y0, float y1, float t, uint32_t rgb) {
    t *= c->s; if (t < 1) t = 1;
    float b = floorf(X(x) + t / 2 + 0.5f), u = Y(y0), d = Y(y1);
    p_reset(); p_move(b - t, u); p_line(b, u); p_line(b, d); p_line(b - t, d); p_close(); p_fill(c, rgb);
}
void round_rect(canvas *c, float x, float y, float w, float h, float r, uint32_t rgb) {
    p_reset(); p_rrect(X(x), Y(y), w * c->s, h * c->s, r * c->s, 0); p_fill(c, rgb);
}
void round_box(canvas *c, float x, float y, float w, float h, float r, float t, uint32_t rgb) {
    float s = c->s, o = t / 2;
    p_reset(); p_rrect(X(x - o), Y(y - o), (w + t) * s, (h + t) * s, (r + o) * s, 0); p_rrect(X(x + o), Y(y + o), (w - t) * s, (h - t) * s, (r - o) * s, 1); p_fill(c, rgb);
}
void disc(canvas *c, float x, float y, float r, uint32_t rgb) { p_reset(); p_circle(X(x), Y(y), r * c->s, 0); p_fill(c, rgb); }
void ring(canvas *c, float x, float y, float r, float t, uint32_t rgb) {
    p_reset(); p_circle(X(x), Y(y), (r + t / 2) * c->s, 0); if (r > t / 2) p_circle(X(x), Y(y), (r - t / 2) * c->s, 1); p_fill(c, rgb);
}
void polygon(canvas *c, const float (*p)[2], int n, uint32_t rgb) {
    p_reset(); p_move(X(p[0][0]), Y(p[0][1])); for (int i = 1; i < n; i++) p_line(X(p[i][0]), Y(p[i][1])); p_close(); p_fill(c, rgb);
}
void stroke(canvas *c, const float (*p)[3], int n, int closed, uint32_t rgb) {
    enum { MAX = 400 };
    float nx[MAX], ny[MAX];
    if (n < 2 || n > MAX) return;
    for (int i = 0; i < n; i++) {                                       // direction across the line at each point
        int a = i ? i - 1 : closed ? n - 1 : 0, b = i < n - 1 ? i + 1 : closed ? 0 : n - 1;
        float dx = p[b][0] - p[a][0], dy = p[b][1] - p[a][1], l = hypotf(dx, dy); if (l < 1e-6f) l = 1;
        nx[i] = dy / l; ny[i] = -dx / l;
    }
#define SIDE(i, k) X(p[i][0] + (k) * nx[i] * p[i][2] / 2), Y(p[i][1] + (k) * ny[i] * p[i][2] / 2)
    p_reset(); p_move(SIDE(0, 1));
    for (int i = 1; i < n; i++) p_line(SIDE(i, 1));
    if (closed) { p_close(); p_move(SIDE(n - 1, -1)); for (int i = n - 2; i >= 0; i--) p_line(SIDE(i, -1)); p_close(); }
    else {
        float a = atan2f(ny[n - 1], nx[n - 1]); arc(X(p[n - 1][0]), Y(p[n - 1][1]), p[n - 1][2] / 2 * c->s, a, a + PI);
        for (int i = n - 1; i >= 0; i--) p_line(SIDE(i, -1));
        a = atan2f(-ny[0], -nx[0]); arc(X(p[0][0]), Y(p[0][1]), p[0][2] / 2 * c->s, a, a + PI);
        p_close();
    }
    p_fill(c, rgb);
}

// ---------------------------------------------------------------- pictures
int picture_load(picture *p, const char *path) {
    memset(p, 0, sizeof *p);
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    uint8_t hd[8], *b = NULL; size_t n = 0, len = 0; struct stat st;
    if (fread(hd, 1, 8, f) == 8 && !memcmp(hd, "2WI1", 4) && !fstat(fileno(f), &st) && st.st_size > 8 && st.st_size < (16 << 20)) {
        len = (size_t)st.st_size - 8; b = malloc(len); if (b) len = fread(b, 1, len, f);
    }
    fclose(f);
    if (!b) return 0;
    p->w = hd[4] | hd[5] << 8; p->h = hd[6] | hd[7] << 8; n = (size_t)p->w * p->h;
    if (n && n <= (4u << 20)) p->px = calloc(n, 4);
    size_t o = 0, i = 0;
    while (p->px && o < n && i + 5 <= len) {
        int k = b[i++];
        if (k < 128) { for (k++; k && o < n && i + 4 <= len; k--, i += 4) memcpy(&p->px[o++], b + i, 4); }
        else { uint32_t v; memcpy(&v, b + i, 4); i += 4; for (k -= 126; k && o < n; k--) p->px[o++] = v; }
    }
    free(b);
    if (o == n && p->px) return 1;
    picture_free(p); return 0;
}
void picture_free(picture *p) { free(p->px); memset(p, 0, sizeof *p); }
void picture_draw(canvas *c, const picture *p, float x, float y) {
    int px = (int)floorf(X(x) + 0.5f), py = (int)floorf(Y(y) + 0.5f);
    for (int j = 0; j < p->h; j++) {
        if (py + j < 0 || py + j >= c->h) continue;
        const uint32_t *s = p->px + (size_t)j * p->w; uint32_t *d = c->px + (size_t)(py + j) * c->w;
        for (int i = px < 0 ? -px : 0; i < p->w && px + i < c->w; i++) {
            uint32_t v = s[i], a = v >> 24;
            if (a == 255) d[px + i] = v & 0xffffff;
            else if (a) d[px + i] = (v & 0xffffff) + mix(d[px + i], 0, a + (a >> 7));
        }
    }
}
void picture_spin(canvas *c, const picture *p, float x, float y, float angle, int x0) {
    if (!p->px || p->w < 2 || p->h < 2) return;
    float r = (p->w < p->h ? p->w : p->h) / 2.f, cs = cosf(angle), sn = sinf(angle); int du = (int)lrintf(cs * 65536), dv = (int)lrintf(-sn * 65536);
    int y0 = (int)floorf(y - r), y1 = (int)ceilf(y + r); if (y0 < 0) y0 = 0; if (y1 > c->h) y1 = c->h;
    for (int j = y0; j < y1; j++) {
        float dy = j + 0.5f - y, half = r * r - dy * dy; if (half <= 0) continue;
        half = sqrtf(half); int a = (int)ceilf(x - half - 0.5f), b = (int)floorf(x + half - 0.5f) + 1; if (a < x0) a = x0; if (a < 0) a = 0; if (b > c->w) b = c->w;
        float dx = a + 0.5f - x; uint32_t *d = c->px + (size_t)j * c->w;
        int u = (int)lrintf((cs * dx + sn * dy + p->w / 2.f - 0.5f) * 65536), v = (int)lrintf((-sn * dx + cs * dy + p->h / 2.f - 0.5f) * 65536);
        for (int i = a; i < b; i++, u += du, v += dv) {
            int iu = u >> 16, iv = v >> 16; if ((unsigned)iu > (unsigned)p->w - 2 || (unsigned)iv > (unsigned)p->h - 2) continue;
            uint32_t k = four(p->px + (size_t)iv * p->w + iu, p->w, u >> 8 & 255, v >> 8 & 255), al = k >> 24;
            if (al >= 253) d[i] = k & 0xffffff; else if (al) d[i] = (k & 0xffffff) + mix(d[i], 0, al + (al >> 7));
        }
    }
}

// ---------------------------------------------------------------- font files
struct font {
    stbtt_fontinfo f; const uint8_t *d; size_t n; char name[64]; float em; uint32_t gpos;  // gpos = kerning table
    // A variable font (one file, all weights): stb_truetype only knows its lightest shape, so the outline is made here.
    uint32_t glyf, loca, gvar; int loca32, glyphs, axes; float at[8];                      // at = place on each axis, -1..1
};
static unsigned u8(const struct font *t, uint32_t o) { return o < t->n ? t->d[o] : 0; }     // outside the file reads as 0
static unsigned u16(const struct font *t, uint32_t o) { return u8(t, o) << 8 | u8(t, o + 1); }
static int i16(const struct font *t, uint32_t o) { return (int16_t)u16(t, o); }
static uint32_t u32(const struct font *t, uint32_t o) { return (uint32_t)u16(t, o) << 16 | u16(t, o + 2); }
static uint32_t table(const struct font *t, const char *tag) {
    for (unsigned i = 0, n = u16(t, 4); i < n; i++) if (12 + i * 16 + 16 <= t->n && !memcmp(t->d + 12 + i * 16, tag, 4)) return u32(t, 12 + i * 16 + 8);
    return 0;
}
static float f2dot14(const struct font *t, uint32_t o) { return i16(t, o) / 16384.f; }

static void var_setup(struct font *t, float weight) {
    uint32_t fv = table(t, "fvar"); t->gvar = table(t, "gvar"); t->glyf = table(t, "glyf"); t->loca = table(t, "loca");
    if (!fv || !t->gvar || !t->glyf || !t->loca) { t->gvar = 0; return; }
    t->axes = u16(t, fv + 8);
    if (t->axes > 8 || (int)u16(t, t->gvar + 4) != t->axes) { t->gvar = 0; return; }
    t->loca32 = u16(t, table(t, "head") + 50); t->glyphs = u16(t, table(t, "maxp") + 4);
    for (int a = 0; a < t->axes; a++) {
        uint32_t o = fv + u16(t, fv + 4) + a * u16(t, fv + 10);
        if (u32(t, o) != 0x77676874 /* wght */) continue;
        float lo = (int32_t)u32(t, o + 4) / 65536.f, df = (int32_t)u32(t, o + 8) / 65536.f, hi = (int32_t)u32(t, o + 12) / 65536.f;
        float w = weight < lo ? lo : weight > hi ? hi : weight;
        t->at[a] = w < df ? (df > lo ? (w - df) / (df - lo) : 0) : hi > df ? (w - df) / (hi - df) : 0;
    }
    uint32_t av = table(t, "avar"), o = av + 8;                         // bends the axes
    if (av) for (int a = 0; a < t->axes; a++) {
        int n = u16(t, o); o += 2;
        for (int i = 1; i < n; i++) {
            float x0 = f2dot14(t, o + (i - 1) * 4), y0 = f2dot14(t, o + (i - 1) * 4 + 2), x1 = f2dot14(t, o + i * 4), y1 = f2dot14(t, o + i * 4 + 2);
            if (t->at[a] >= x0 && t->at[a] <= x1 && x1 > x0) { t->at[a] = y0 + (y1 - y0) * (t->at[a] - x0) / (x1 - x0); break; }
        }
        o += n * 4;
    }
}
enum { VP = 1024 };                                                     // most points in one glyph
static int packed_points(const struct font *t, uint32_t *o, uint16_t *pt) {   // -1 = every point
    int n = u8(t, (*o)++); if (n & 128) n = (n & 127) << 8 | u8(t, (*o)++);
    if (!n) return -1;
    int k = 0, v = 0;
    while (k < n && *o < t->n) {
        int c = u8(t, (*o)++), run = (c & 127) + 1;
        for (; run && k < n; run--, k++) { if (c & 128) { v += u16(t, *o); *o += 2; } else v += u8(t, (*o)++); if (k < VP) pt[k] = v; }
    }
    return n < VP ? n : VP;
}
static void packed_deltas(const struct font *t, uint32_t *o, int n, float *d) {
    memset(d, 0, n * sizeof *d);
    for (int k = 0; k < n && *o < t->n; ) {
        int c = u8(t, (*o)++), run = (c & 63) + 1;
        for (; run && k < n; run--, k++) if (!(c & 128)) { if (c & 64) { d[k] = i16(t, *o); *o += 2; } else d[k] = (int8_t)u8(t, (*o)++); }
    }
}
// Move the n points (the last four are the glyph's margins) to the wanted weight. ends = contour ends, or NULL: points are not joined
static void var_move(const struct font *t, int g, float (*p)[2], int n, const uint16_t *ends, int nc) {
    int lng = u16(t, t->gvar + 14) & 1; uint32_t base = t->gvar + u32(t, t->gvar + 16), at = t->gvar + 20;
    if (g >= (int)u16(t, t->gvar + 12)) return;
    uint32_t a = lng ? u32(t, at + g * 4) : u16(t, at + g * 2) * 2u, b = lng ? u32(t, at + g * 4 + 4) : u16(t, at + g * 2 + 2) * 2u;
    if (b <= a) return;
    uint32_t v = base + a, hd = v + 4, ser = v + u16(t, v + 2), shared = t->gvar + u32(t, t->gvar + 8);
    int cnt = u16(t, v);
    static uint16_t spt[VP], ppt[VP]; static float dx[VP], dy[VP], sum[VP][2], mv[VP][2], org[VP][2]; static uint8_t has[VP];
    int ns = -1; if (cnt & 0x8000) ns = packed_points(t, &ser, spt);
    memset(sum, 0, sizeof sum); memcpy(org, p, n * sizeof *p);
    for (int k = 0; k < (cnt & 0xfff); k++) {
        uint32_t size = u16(t, hd), ti = u16(t, hd + 2), pk, st = 0, o = ser; hd += 4;
        if (ti & 0x8000) { pk = hd; hd += 2 * t->axes; } else pk = shared + (ti & 0xfff) * 2 * t->axes;
        if (ti & 0x4000) { st = hd; hd += 4 * t->axes; }
        ser += size;
        float sc = 1;
        for (int x = 0; x < t->axes; x++) {
            float q = f2dot14(t, pk + 2 * x), c = t->at[x], s0 = q < 0 ? q : 0, e0 = q > 0 ? q : 0;
            if (q == 0 || c == q) continue;
            if (st) { s0 = f2dot14(t, st + 2 * x); e0 = f2dot14(t, st + 2 * t->axes + 2 * x); }
            if (c <= s0 || c >= e0) { sc = 0; break; }
            sc *= c < q ? (c - s0) / (q - s0) : (e0 - c) / (e0 - q);
        }
        if (sc == 0) continue;
        const uint16_t *pt = spt; int np = ns;
        if (ti & 0x2000) { np = packed_points(t, &o, ppt); pt = ppt; }
        int m = np < 0 ? n : np;
        packed_deltas(t, &o, m, dx); packed_deltas(t, &o, m, dy);
        if (np < 0) { for (int i = 0; i < n; i++) { sum[i][0] += dx[i] * sc; sum[i][1] += dy[i] * sc; } continue; }
        memset(has, 0, sizeof has); memset(mv, 0, sizeof mv);
        for (int i = 0; i < m; i++) if (pt[i] < n) { has[pt[i]] = 1; mv[pt[i]][0] = dx[i]; mv[pt[i]][1] = dy[i]; }
        for (int c = 0, s = 0; c < nc; s = ends[c++] + 1) {             // points without a number of their own follow their neighbours
            int e = ends[c], f = -1; for (int i = s; i <= e; i++) if (has[i]) { f = i; break; }
            if (f < 0) continue;
            for (int i = f, len = e - s + 1, done = 0; done < len; ) {
                int j = i, gap = 0; do { j = j == e ? s : j + 1; gap++; } while (!has[j] && gap < len);
                for (int q = i == e ? s : i + 1, z = 1; z < gap; z++, q = q == e ? s : q + 1) for (int ax = 0; ax < 2; ax++) {
                    float c1 = org[i][ax], c2 = org[j][ax], d1 = mv[i][ax], d2 = mv[j][ax], u = org[q][ax];
                    if (c1 > c2) { float w = c1; c1 = c2; c2 = w; w = d1; d1 = d2; d2 = w; }
                    mv[q][ax] = c1 == c2 ? (d1 == d2 ? d1 : 0) : u <= c1 ? d1 : u >= c2 ? d2 : d1 + (d2 - d1) * (u - c1) / (c2 - c1);
                }
                i = j; done += gap;
            }
        }
        for (int i = 0; i < n; i++) { sum[i][0] += mv[i][0] * sc; sum[i][1] += mv[i][1] * sc; }
    }
    for (int i = 0; i < n; i++) { p[i][0] += sum[i][0]; p[i][1] += sum[i][1]; }
}
struct xf { float a, b, c, d, e, f; };                                  // x' = a x + c y + e, y' = b x + d y + f
#define PX(x, y) (m.a * (x) + m.c * (y) + m.e)
#define PY(x, y) (m.b * (x) + m.d * (y) + m.f)
static void var_glyph(const struct font *t, int g, struct xf m, int depth, float *adv) {
    if (g < 0 || g >= t->glyphs || depth > 5) return;
    uint32_t a = t->loca32 ? u32(t, t->loca + g * 4) : u16(t, t->loca + g * 2) * 2u, b = t->loca32 ? u32(t, t->loca + g * 4 + 4) : u16(t, t->loca + g * 2 + 2) * 2u;
    uint32_t o = t->glyf + a; int nc = b > a ? i16(t, o) : 0, aw, lsb; stbtt_GetGlyphHMetrics(&t->f, g, &aw, &lsb);
    float x0 = b > a ? i16(t, o + 2) : 0;
    float (*p)[2] = calloc(VP, sizeof *p); uint8_t *fl = calloc(VP, 1); uint16_t *ends = calloc(VP, 2);
    if (!p || !fl || !ends) goto out;
    if (nc >= 0) {
        int n = nc && nc < VP ? (int)u16(t, o + 10 + (nc - 1) * 2) + 1 : 0;
        if (n + 4 > VP || nc >= VP) goto out;
        for (int i = 0; i < nc; i++) { ends[i] = u16(t, o + 10 + i * 2); if (ends[i] >= n || (i && ends[i] <= ends[i - 1])) goto out; }
        uint32_t q = o + 10 + nc * 2; q += 2 + u16(t, q);
        if (nc) {
            for (int i = 0; i < n; ) { int v = u8(t, q++), r = v & 8 ? u8(t, q++) + 1 : 1; while (r-- && i < n) fl[i++] = v; }
            for (int ax = 0; ax < 2; ax++) for (int i = 0, v = 0, sh = ax ? 4 : 2, sm = ax ? 32 : 16; i < n; i++) {
                if (fl[i] & sh) { int w = u8(t, q++); v += fl[i] & sm ? w : -w; } else if (!(fl[i] & sm)) { v += i16(t, q); q += 2; }
                p[i][ax] = v;
            }
        }
        p[n][0] = x0 - lsb; p[n + 1][0] = x0 - lsb + aw;
        var_move(t, g, p, n + 4, ends, nc);
        if (adv) *adv = p[n + 1][0] - p[n][0];
        if (!depth) { m.e -= m.a * p[n][0]; m.f -= m.b * p[n][0]; }
        for (int k = 0, s = 0; k < nc; s = ends[k++] + 1) {
            int e = ends[k], len = e - s + 1; if (len < 2) continue;
            float sx, sy, cx = 0, cy = 0; int first = s, have = 0;      // start on a point of the curve
            if (fl[s] & 1) { sx = p[s][0]; sy = p[s][1]; first = s + 1; len--; }
            else if (fl[e] & 1) { sx = p[e][0]; sy = p[e][1]; len--; }
            else { sx = (p[s][0] + p[e][0]) / 2; sy = (p[s][1] + p[e][1]) / 2; }
            p_move(PX(sx, sy), PY(sx, sy));
            for (int i = first; len; i++, len--) {
                float x = p[i][0], y = p[i][1];
                if (fl[i] & 1) { if (have) p_quad(PX(cx, cy), PY(cx, cy), PX(x, y), PY(x, y)); else p_line(PX(x, y), PY(x, y)); have = 0; continue; }
                if (have) { float hx = (cx + x) / 2, hy = (cy + y) / 2; p_quad(PX(cx, cy), PY(cx, cy), PX(hx, hy), PY(hx, hy)); }
                cx = x; cy = y; have = 1;
            }
            if (have) p_quad(PX(cx, cy), PY(cx, cy), PX(sx, sy), PY(sx, sy));
            p_close();
        }
    } else {                                                            // built from other glyphs; each part is one point to move
        struct { int g, fl; float a, b, c, d; } part[32]; int n = 0; uint32_t q = o + 10; unsigned f;
        do {
            f = u16(t, q); part[n].g = u16(t, q + 2); part[n].fl = f; q += 4;
            if (f & 1) { if (f & 2) { p[n][0] = i16(t, q); p[n][1] = i16(t, q + 2); } q += 4; }
            else { if (f & 2) { p[n][0] = (int8_t)u8(t, q); p[n][1] = (int8_t)u8(t, q + 1); } q += 2; }
            part[n].a = part[n].d = 1; part[n].b = part[n].c = 0;
            if (f & 8) { part[n].a = part[n].d = f2dot14(t, q); q += 2; }
            else if (f & 64) { part[n].a = f2dot14(t, q); part[n].d = f2dot14(t, q + 2); q += 4; }
            else if (f & 128) { part[n].a = f2dot14(t, q); part[n].b = f2dot14(t, q + 2); part[n].c = f2dot14(t, q + 4); part[n].d = f2dot14(t, q + 6); q += 8; }
            n++;
        } while ((f & 32) && n < 32);
        p[n][0] = x0 - lsb; p[n + 1][0] = x0 - lsb + aw;
        var_move(t, g, p, n + 4, NULL, 0);
        if (adv) *adv = p[n + 1][0] - p[n][0];
        if (!depth) { m.e -= m.a * p[n][0]; m.f -= m.b * p[n][0]; }
        for (int i = 0; i < n; i++) {
            struct xf r = {m.a * part[i].a + m.c * part[i].b, m.b * part[i].a + m.d * part[i].b, m.a * part[i].c + m.c * part[i].d, m.b * part[i].c + m.d * part[i].d,
                           PX(p[i][0], p[i][1]), PY(p[i][0], p[i][1])};
            var_glyph(t, part[i].g, r, depth + 1, part[i].fl & 0x200 ? adv : NULL);
        }
    }
out:
    free(p); free(fl); free(ends);
}

// Kerning from the GPOS table: pairs (format 1) and classes of letters (format 2), also behind "extension" lookups
static int coverage(const struct font *t, uint32_t o, int g) {
    int lo = 0, hi = (int)u16(t, o + 2) - 1;
    if (u16(t, o) == 1) while (lo <= hi) { int m = (lo + hi) / 2, v = u16(t, o + 4 + m * 2); if (v == g) return m; if (v < g) lo = m + 1; else hi = m - 1; }
    else while (lo <= hi) { int m = (lo + hi) / 2; uint32_t r = o + 4 + m * 6; if (g < (int)u16(t, r)) hi = m - 1; else if (g > (int)u16(t, r + 2)) lo = m + 1; else return u16(t, r + 4) + g - u16(t, r); }
    return -1;
}
static int glyph_class(const struct font *t, uint32_t o, int g) {
    if (u16(t, o) == 1) { int i = g - (int)u16(t, o + 2); return i >= 0 && i < (int)u16(t, o + 4) ? (int)u16(t, o + 6 + i * 2) : 0; }
    int lo = 0, hi = (int)u16(t, o + 2) - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; uint32_t r = o + 4 + m * 6; if (g < (int)u16(t, r)) hi = m - 1; else if (g > (int)u16(t, r + 2)) lo = m + 1; else return u16(t, r + 4); }
    return 0;
}
static int pair_adjust(const struct font *t, uint32_t s, int a, int b, int *v) {
    int c = coverage(t, s + u16(t, s + 2), a), f1 = u16(t, s + 4), f2 = u16(t, s + 6), sz = 2 * (__builtin_popcount(f1) + __builtin_popcount(f2));
    if (c < 0 || !(f1 & 4)) return 0;                                   // 4 = the first letter's advance
    int at = 2 * __builtin_popcount(f1 & 3);
    if (u16(t, s) == 1) {
        if (c >= (int)u16(t, s + 8)) return 0;
        uint32_t ps = s + u16(t, s + 10 + c * 2); int lo = 0, hi = (int)u16(t, ps) - 1;
        while (lo <= hi) { int m = (lo + hi) / 2; uint32_t r = ps + 2 + m * (2 + sz); int g = u16(t, r); if (g == b) { *v = i16(t, r + 2 + at); return 1; } if (g < b) lo = m + 1; else hi = m - 1; }
        return 0;
    }
    if (u16(t, s) != 2) return 0;
    int c1 = glyph_class(t, s + u16(t, s + 8), a), c2 = glyph_class(t, s + u16(t, s + 10), b), n1 = u16(t, s + 12), n2 = u16(t, s + 14);
    if (c1 >= n1 || c2 >= n2) return 0;
    *v = i16(t, s + 16 + (c1 * n2 + c2) * sz + at); return 1;
}
static int kern(const struct font *t, int a, int b) {
    if (!t->gpos) return stbtt_GetGlyphKernAdvance(&t->f, a, b);
    uint32_t p = t->gpos, fl = p + u16(t, p + 6), ll = p + u16(t, p + 8);
    for (int i = 0, n = u16(t, fl); i < n; i++) {
        if (u32(t, fl + 2 + i * 6) != 0x6b65726e /* kern */) continue;
        uint32_t f = fl + u16(t, fl + 2 + i * 6 + 4); int sum = 0;
        for (int k = 0, m = u16(t, f + 2); k < m; k++) {
            uint32_t li = u16(t, f + 4 + k * 2), l = ll + u16(t, ll + 2 + li * 2); int type = u16(t, l);
            if (li >= u16(t, ll)) continue;
            for (int j = 0, ns = u16(t, l + 4), v; j < ns; j++) {
                uint32_t s = l + u16(t, l + 6 + j * 2); int ty = type;
                if (ty == 9) { ty = u16(t, s + 2); s += u32(t, s + 4); }
                if (ty == 2 && pair_adjust(t, s, a, b, &v)) { sum += v; break; }
            }
        }
        return sum;                                                     // the same list is repeated for every script
    }
    return 0;
}

static struct font fonts[7], *cjk; static int n_fonts;
static struct font *font_load(const char *const *dirs, int nd, const char *const *names, float weight) {
    for (int i = 0; names[i]; i++) for (int k = 0; k < nd; k++) {
        char p[600]; snprintf(p, sizeof p, "%s/%s", dirs[k], names[i]);
        int fd = open(p, O_RDONLY | O_CLOEXEC); if (fd < 0) continue;
        struct stat st; struct font *t = &fonts[n_fonts]; void *m = MAP_FAILED;
        memset(t, 0, sizeof *t);
        if (!fstat(fd, &st) && st.st_size > 1000 && st.st_size < (64 << 20)) m = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
        close(fd); if (m == MAP_FAILED) continue;
        t->d = m; t->n = st.st_size;
        int ok = u32(t, 0) == 0x4f54544f || u32(t, 0) == 0x00010000 || u32(t, 0) == 0x74727565;
        for (unsigned j = 0, n = u16(t, 4); ok && j < n; j++) ok = (uint64_t)u32(t, 12 + j * 16 + 8) + u32(t, 12 + j * 16 + 12) <= t->n;   // half-copied file
        if (!ok || !table(t, "cmap") || !stbtt_InitFont(&t->f, t->d, 0) || !stbtt_FindGlyphIndex(&t->f, 'A')) { munmap(m, st.st_size); continue; }
        t->em = 1 / stbtt_ScaleForMappingEmToPixels(&t->f, 1); t->gpos = table(t, "GPOS");
        if (weight > 0) var_setup(t, weight);
        snprintf(t->name, sizeof t->name, "%s%s", names[i], t->gvar ? " (variable)" : "");
        n_fonts++; return t;
    }
    return NULL;
}
// The user's table: sizes at 640x480, and per weight the font for Latin text and the one for Korean (one step lighter).
// Every letter is looked for in the first font, then in the second; without the first one the second does it all.
static struct { const char *first[6]; float weight; const char *second[2]; struct font *f[2]; } faces[3] = {
    {{"Nunito-ExtraBold.ttf", "Nunito-ExtraBold.otf", "Nunito.ttf", "Nunito-VariableFont_wght.ttf", "Nunito[wght].ttf"}, 800, {"Pretendard-Bold.otf"}, {0}},
    {{"Nunito-Bold.ttf", "Nunito-Bold.otf", "Nunito.ttf", "Nunito-VariableFont_wght.ttf", "Nunito[wght].ttf"}, 700, {"Pretendard-SemiBold.otf"}, {0}},
    {{"Nunito-SemiBold.ttf", "Nunito-SemiBold.otf", "Nunito.ttf", "Nunito-VariableFont_wght.ttf", "Nunito[wght].ttf"}, 600, {"Pretendard-Medium.otf"}, {0}},
};
static const struct { int face; float px; } roles[F_ROLES] = {
    [F_TITLE] = {0, 28}, [F_LIST] = {1, 18}, [F_TAB] = {1, 17}, [F_INFO] = {2, 16},
    [F_CLOCK] = {1, 20}, [F_COUNT] = {1, 20}, [F_KEY] = {1, 15}, [F_PLAYED] = {1, 17},       // not in the table: measured in the pictures
};
static float role_own[F_ROLES];
void role_size(int role, float px) { role_own[role] = px; }
int fonts_open(const char *const *dirs, int nd) {
    fonts_close();
    for (int i = 0; i < 3; i++) { faces[i].f[0] = font_load(dirs, nd, faces[i].first, faces[i].weight); faces[i].f[1] = font_load(dirs, nd, faces[i].second, 0); }
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3 && !faces[i].f[0] && !faces[i].f[1]; k++) { faces[i].f[0] = faces[k].f[0]; faces[i].f[1] = faces[k].f[1]; }
    if (!n_fonts) return 0;
    // Banana OS ships Fusion Pixel for Chinese. Map it once, using only the
    // glyphs missing in the normal faces. PC previews may supply it locally.
    const char *names[] = {"fusion-pixel-12px-proportional-zh_hans.ttf", NULL};
    const char *system[] = {"/usr/share/banana/rnds/fonts"};
    cjk = font_load(system, 1, names, 0);
    if (!cjk) cjk = font_load(dirs, nd, names, 0);
    return 1;
}
const char *fonts_describe(void) {
    static char b[400]; b[0] = 0;
    for (int i = 0; i < n_fonts; i++) { size_t l = strlen(b); snprintf(b + l, sizeof b - l, "%s%s", i ? ", " : "", fonts[i].name); }
    return b;
}

// ---------------------------------------------------------------- text
struct glyph { uint32_t key; float adv; int16_t x, y; uint16_t w, h; uint8_t *m; };      // key 0 = free
enum { GC = 4096 };
static struct glyph gc[GC]; static int gc_n;
static void gc_clear(void) { for (int i = 0; i < GC; i++) { free(gc[i].m); gc[i] = (struct glyph){0}; } gc_n = 0; }
void fonts_close(void) {
    gc_clear();
    for (int i = 0; i < n_fonts; i++) munmap((void *)(uintptr_t)fonts[i].d, fonts[i].n);
    cjk = NULL; n_fonts = 0; for (int i = 0; i < 3; i++) faces[i].f[0] = faces[i].f[1] = NULL;
    free(pa.p); pa = (struct path){0}; free(acc); free(cov); acc = NULL; cov = NULL; acc_cap = 0;
}
static void glyph_path(struct font *t, int g, float k, float dx, float *adv) {
    p_reset();
    if (t->gvar) { var_glyph(t, g, (struct xf){k, 0, 0, -k, dx, 0}, 0, adv); return; }
    int aw, lsb; stbtt_GetGlyphHMetrics(&t->f, g, &aw, &lsb); *adv = aw;
    stbtt_vertex *v = NULL; int n = stbtt_GetGlyphShape(&t->f, g, &v);
    for (int i = 0; i < n; i++) {
        float x = v[i].x * k + dx, y = -v[i].y * k, a = v[i].cx * k + dx, b = -v[i].cy * k;
        switch (v[i].type) {
        case STBTT_vmove: if (i) p_close(); p_move(x, y); break;
        case STBTT_vline: p_line(x, y); break;
        case STBTT_vcurve: p_quad(a, b, x, y); break;
        case STBTT_vcubic: p_cubic(a, b, v[i].cx1 * k + dx, -v[i].cy1 * k, x, y); break;
        }
    }
    if (n) p_close();
    if (v) stbtt_FreeShape(&t->f, v);
}
// size in 1/8 pixel, sub = quarter of a pixel to the right
static struct glyph *glyph_get(struct font *t, int g, int size8, int sub) {
    uint32_t key = 1u + (uint32_t)(t - fonts) + (uint32_t)sub * 8 + (uint32_t)size8 * 32 + ((uint32_t)g << 16);
    uint32_t i = key * 2654435761u >> 20;
    for (; gc[i].key; i = (i + 1) % GC) if (gc[i].key == key) return &gc[i];
    if (gc_n > GC * 3 / 4) { gc_clear(); i = key * 2654435761u >> 20; }
    struct glyph *o = &gc[i]; float k = size8 / 8.f / t->em, adv = 0; int x, y, w, h;
    glyph_path(t, g, k, sub / 4.f, &adv);
    o->key = key; o->adv = adv * k; gc_n++;
    uint8_t *m = p_mask(&x, &y, &w, &h);
    if (m && (o->m = malloc((size_t)w * h))) { memcpy(o->m, m, (size_t)w * h); o->x = x; o->y = y; o->w = w; o->h = h; }
    return o;
}
uint32_t utf8_next(const char **s) {
    const uint8_t *p = (const uint8_t *)*s; uint32_t c = p[0]; int n = c < 0x80 ? 0 : c >= 0xc2 && c < 0xe0 ? 1 : c >= 0xe0 && c < 0xf0 ? 2 : c >= 0xf0 && c < 0xf5 ? 3 : -1;
    if (n < 0) { (*s)++; return 0xfffd; }
    if (n) c &= 0x3f >> n;
    for (int i = 1; i <= n; i++) { if ((p[i] & 0xc0) != 0x80) { (*s)++; return 0xfffd; } c = c << 6 | (p[i] & 0x3f); }
    *s += n + 1; return c;
}
// Only how wide a letter is: measuring must not draw it (a title is measured in six sizes before one is chosen)
static float glyph_adv(struct font *t, int g, int size8) {
    if (t->gvar) return glyph_get(t, g, size8, 0)->adv;
    int aw, lsb; stbtt_GetGlyphHMetrics(&t->f, g, &aw, &lsb); return aw * (size8 / 8.f / t->em);
}
enum { TMAX = 400 };                                                    // longer text is cut anyway
struct item { struct font *f; int g; float x; };
static int size_of(canvas *c, int role) { return (int)((role_own[role] > 0 ? role_own[role] : roles[role].px) * 1.6f * c->s * 8 + 0.5f); }
static struct item *shape(canvas *c, int role, const char *str, int *count) {      // item[count].x = the whole width
    static struct item it[TMAX + 1]; int n = 0, size8 = size_of(c, role); float x = 0; struct font **ff = faces[roles[role].face].f;
    while (*str && n < TMAX) {
        uint32_t ch = utf8_next(&str);
        if (ch < 32 || ch == 0x200b || ch == 0x200d || (ch >= 0xfe00 && ch < 0xfe10)) continue;
        struct font *f = NULL; int g = 0;
        for (int w = 0; w < 2 && !g; w++, ch = 0x25a1) {
            for (int k = 0; k < 2 && !g; ++k) if (ff[k]) { f = ff[k]; g = stbtt_FindGlyphIndex(&f->f, ch); }
            if (!g && cjk) { f = cjk; g = stbtt_FindGlyphIndex(&f->f, ch); }
        }
        if (!f) break;
        if (n && it[n - 1].f == f) x += kern(f, it[n - 1].g, g) * (size8 / 8.f / f->em);
        it[n++] = (struct item){f, g, x}; x += glyph_adv(f, g, size8);
    }
    it[n].x = x; *count = n; return it;
}
static void put(canvas *c, const struct item *it, int n, int size8, float px, int by, uint32_t rgb) {
    for (int i = 0; i < n; i++) {
        int q = (int)floorf((px + it[i].x) * 4 + 0.5f); struct glyph *g = glyph_get(it[i].f, it[i].g, size8, q & 3);
        if (g->m) blit_mask(c, g->m, (q >> 2) + g->x, by + g->y, g->w, g->h, rgb);
    }
}
float text_width(canvas *c, int role, const char *s) { int n; struct item *it = shape(c, role, s, &n); return it[n].x / c->s; }
float text(canvas *c, int role, const char *s, float x, float y, int align, float maxw, uint32_t rgb) {
    static const char dots[] = "\xe2\x80\xa6";
    int n, size8 = size_of(c, role), by = (int)floorf(Y(y) + 0.353f * size8 / 8 + 0.5f); float dw = maxw > 0 ? text_width(c, role, dots) * c->s : 0, w, end;
    struct item *it = shape(c, role, s, &n);
    int cut = maxw > 0 && it[n].x > maxw * c->s;
    if (cut) {
        while (n > 0 && it[n].x + dw > maxw * c->s) n--;
        while (n > 0 && it[n - 1].g == stbtt_FindGlyphIndex(&it[n - 1].f->f, ' ')) n--;
    }
    end = it[n].x; w = end + (cut ? dw : 0);
    float px = X(x) - (align == CENTER ? w / 2 : align == RIGHT ? w : 0);
    put(c, it, n, size8, px, by, rgb);
    if (cut) { it = shape(c, role, dots, &n); put(c, it, n, size8, px + end, by, rgb); }
    return w / c->s;
}
