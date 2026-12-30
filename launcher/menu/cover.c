// Covers. See cover.h.
#define _GNU_SOURCE
#include "cover.h"
#include "menu_i.h"
#include "simd.h"
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_NO_FAILURE_STRINGS
#define STBI_MAX_DIMENSIONS 4096
#ifdef __ARM_NEON
#define STBI_NEON
#endif
#include "3rd/stb_image.h"
#pragma GCC diagnostic pop

enum { FILE_MAX = 8 << 20, PIXELS_MAX = 8 << 20, LOW_W = 256, LOW_H = 192 };      // LOW = the small, blurred picture

// ---------------------------------------------------------------- is it a picture?
static int jpeg_check(const uint8_t *d, size_t n, int *w, int *h) {     // walks through all parts of the file
    size_t o = 2; int scans = 0, size = 0;
    if (n < 100 || d[0] != 0xff || d[1] != 0xd8) return 0;
    while (o + 4 <= n) {
        if (d[o] != 0xff) return 0;
        int m = d[o + 1]; if (m == 0xff) { o++; continue; }
        if (m == 0xd9) return size && scans;                            // the proper end
        size_t l = d[o + 2] << 8 | d[o + 3]; if (l < 2 || o + 2 + l > n) return 0;
        if (m >= 0xc0 && m <= 0xcf && m != 0xc4 && m != 0xc8 && m != 0xcc) {
            if (m > 0xc2 || size || l < 8 || d[o + 4] != 8) return 0;    // baseline and progressive only, one size
            *h = d[o + 5] << 8 | d[o + 6]; *w = d[o + 7] << 8 | d[o + 8]; size = 1;
        }
        o += 2 + l; if (m != 0xda) continue;
        if (++scans > 60) return 0;                                     // a file made to keep the program busy
        while (o + 2 <= n && !(d[o] == 0xff && d[o + 1] && (d[o + 1] < 0xd0 || d[o + 1] > 0xd7))) o++;
    }
    return o + 2 <= n && d[o] == 0xff && d[o + 1] == 0xd9 && size && scans;
}

int picture_check(const uint8_t *d, size_t n, int *w, int *h) {
    int kind = 0; *w = *h = 0;
    if (n > 60 && !memcmp(d, "\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16) && !(d[16] | d[17] | d[20] | d[21])) { *w = d[18] << 8 | d[19]; *h = d[22] << 8 | d[23]; kind = 2; }
    else if (jpeg_check(d, n, w, h)) kind = 1;
    return *w >= 16 && *h >= 16 && *w <= 4096 && *h <= 4096 && *w * *h <= PIXELS_MAX ? kind : 0;
}
static uint8_t *file_read(const char *path, size_t *n) {
    int fd = open(path, O_RDONLY | O_CLOEXEC); struct stat st; uint8_t *b = NULL; size_t o = 0; if (fd < 0) return NULL;
    if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size > 60 && st.st_size <= FILE_MAX && (b = malloc(st.st_size)))
        for (ssize_t k; o < (size_t)st.st_size && (k = read(fd, b + o, st.st_size - o)) > 0; ) o += k;
    close(fd); *n = o; if (b && o != (size_t)st.st_size) { free(b); b = NULL; }
    return b;
}
static uint8_t *decode(const char *path, int *w, int *h, int want) {    // RGBA; want = 1: only a JPEG will do, 0 = either
    size_t n; uint8_t *b = file_read(path, &n), *p = NULL; int cw, ch, comp, kind; if (!b) return NULL;
    kind = picture_check(b, n, &cw, &ch);
    if (kind && (!want || kind == want)) p = stbi_load_from_memory(b, (int)n, w, h, &comp, 4);
    free(b); if (p && (*w != cw || *h != ch)) { stbi_image_free(p); p = NULL; }
    return p;
}

// ---------------------------------------------------------------- scaling
struct taps { int n, *at; int16_t *k; };                                // for every new pixel: first old pixel, and n strengths (sum 16384)
static float cubic(float x) { x = fabsf(x); return x < 1 ? 1.5f * x * x * x - 2.5f * x * x + 1 : x < 2 ? -0.5f * x * x * x + 2.5f * x * x - 4 * x + 2 : 0; }
static int taps_make(struct taps *t, float a, float b, int size, int out) {        // old pixels a..b become 0..out
    float st = (b - a) / out, sc = st > 1 ? st : 1; t->n = 2 * (int)ceilf(2 * sc) + 1; if (t->n > size) t->n = size;
    t->at = malloc(out * sizeof *t->at); t->k = malloc((size_t)out * t->n * sizeof *t->k); float *f = malloc(t->n * sizeof *f); if (!t->at || !t->k || !f) { free(f); return 0; }
    for (int i = 0; i < out; i++) {
        float c = a + (i + 0.5f) * st, sum = 0; int s = (int)floorf(c - t->n / 2.f + 0.5f), left = 16384, big = 0; if (s > size - t->n) s = size - t->n; if (s < 0) s = 0;
        for (int j = 0; j < t->n; j++) sum += f[j] = cubic((s + j + 0.5f - c) / sc);
        for (int j = 0; j < t->n; j++) { int v = sum > 0.01f ? (int)lrintf(f[j] / sum * 16384) : !j ? 16384 : 0; t->k[i * t->n + j] = v; left -= v; if (f[j] > f[big]) big = j; }
        t->k[i * t->n + big] += left; t->at[i] = s;
    }
    free(f); return 1;
}
// The part x0,y0..x1,y1 of an RGBA picture, made w x h pixels large
static int resample(const uint8_t *s, int sw, int sh, float x0, float y0, float x1, float y1, uint8_t *d, int w, int h) {
    struct taps tx = {0}, ty = {0}; int ok = taps_make(&tx, x0, x1, sw, w) && taps_make(&ty, y0, y1, sh, h);
    int c0 = ok ? tx.at[0] : 0, n = ok ? (tx.at[w - 1] + tx.n - c0) * 4 : 1; uint8_t *mid = malloc(n);        // mid = the old columns of one new row
    for (int y = 0; (ok = ok && mid) && y < h; y++) {
        columns(s + ((size_t)ty.at[y] * sw + c0) * 4, (size_t)sw * 4, ty.k + (size_t)y * ty.n, ty.n, mid, n);
        for (int x = 0; x < w; x++, d += 4) pixels(mid + (tx.at[x] - c0) * 4, tx.k + (size_t)x * tx.n, tx.n, d);
    }
    free(tx.at); free(tx.k); free(ty.at); free(ty.k); free(mid); return ok;
}

// j35t's 68 MiB state is an 8-byte little-endian length, a ZIP, then padding.
// Its screenshot is a stored PNG. Read the directory and that entry only.
// No archive paths are extracted. Unknown formats simply have no preview.
static unsigned le16(const uint8_t *p) { return p[0]|(unsigned)p[1]<<8; }
static uint32_t le32(const uint8_t *p) { return le16(p)|(uint32_t)le16(p+2)<<16; }
static uint8_t *state_picture(const char *path,int *w,int *h) {
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK);
    if(fd<0) return NULL;
    uint8_t head[44], end[22], *dir=NULL,*png=NULL,*rgba=NULL;
    struct stat st;
    if(fstat(fd,&st) || !S_ISREG(st.st_mode) || pread(fd,head,8,0)!=8 || le32(head+4)) goto out;
    uint32_t n=le32(head);
    if(n<22 || n>128u*1024*1024 || n+8>st.st_size ||
       pread(fd,end,22,8+n-22)!=22 || le32(end)!=0x06054b50 || le16(end+20)) goto out;
    uint32_t d=le32(end+16), size=le32(end+12);
    if(d>=n || size>65536 || d+size!=n-22 || !(dir=malloc(size)) ||
       pread(fd,dir,size,8+d)!=size) goto out;
    for(unsigned at=0;at+46<=size;) {
        const uint8_t *p=dir+at;
        unsigned names=le16(p+28);
        at+=46+names+le16(p+30)+le16(p+32);
        if(at>size || le32(p)!=0x02014b50) break;
        if(names!=14 || memcmp(p+46,"Screenshot.png",14)) continue;
        unsigned bytes=le32(p+20), start=le32(p+42);
        if(le16(p+10)!=0 || le16(p+8)&1 || bytes!=le32(p+24) || bytes>2*1024*1024 ||
           bytes<64 || start>=d || pread(fd,head,44,8+start)!=44 ||
           le32(head)!=0x04034b50 || le16(head+26)!=14 || memcmp(head+30,p+46,14)) break;
        start+=44+le16(head+28);
        int x,y;
        if(start+bytes>d || !(png=malloc(bytes)) || pread(fd,png,bytes,8+start)!=bytes ||
           picture_check(png,bytes,&x,&y)!=2 || x>1280 || y>960) break;
        rgba=stbi_load_from_memory(png,bytes,w,h,NULL,4);
        break;
    }
out:
    free(png);free(dir);close(fd);
    return rgba;
}

// A save preview is optional. Decode only bounded, local pictures, on opening the picker.
uint32_t *save_picture(const char *file, int w, int h) {
    int sw,sh;
    uint8_t *src=state_picture(file,&sw,&sh);
    if (!src) return NULL;
    uint32_t *dst=malloc((size_t)w*h*4);
    if (!dst || !resample(src,sw,sh,0,0,sw,sh,(uint8_t*)dst,w,h)) {
        free(dst); dst=NULL;
    } else for (int i=0;i<w*h;i++) {
        uint32_t v=dst[i];
        dst[i]=(v&65280)|((v&255)<<16)|((v>>16)&255);
    }
    stbi_image_free(src);
    return dst;
}

// ---------------------------------------------------------------- one cover, ready to be put together for any theme
struct art { char path[COVER_PATH]; int64_t size, time; uint32_t used; uint32_t *px; uint16_t *low; };      // px = the window of the case, low = LOW_W x LOW_H x 4, 8.8 bits
static int W, H, win_x, win_y, win_w, win_h;                            // panel, and the window in panel pixels
static struct art arts[8]; static uint32_t art_clock;
// Every number becomes the mean of itself and its r neighbours on both sides, across and then down. w x h x 4 numbers; tmp has room for as many
static void blur(uint16_t *p, int w, int h, int r, uint16_t *tmp) {
    uint32_t k = 65536 / (2 * r + 1); uint16_t row[(LOW_W + 16) * 4]; if (w > LOW_W || r > 8) return;
    for (int y = 0; y < h; y++) {
        const uint16_t *q = p + (size_t)y * w * 4; uint16_t *o = tmp + (size_t)y * w * 4;
        memcpy(row + r * 4, q, w * 8); for (int i = 0; i < r; i++) { memcpy(row + i * 4, q, 8); memcpy(row + (r + w + i) * 4, q + (w - 1) * 4, 8); }
        for (int i = 0; i < w * 4; i++) { uint32_t s = 0; for (int j = 0; j <= 2 * r; j++) s += row[i + j * 4]; o[i] = s * k >> 16; }
    }
    for (int y = 0; y < h; y++) {
        uint32_t sum[LOW_W * 4] = {0}; uint16_t *o = p + (size_t)y * w * 4;
        for (int j = y - r; j <= y + r; j++) { const uint16_t *q = tmp + (size_t)(j < 0 ? 0 : j >= h ? h - 1 : j) * w * 4; for (int i = 0; i < w * 4; i++) sum[i] += q[i]; }
        for (int i = 0; i < w * 4; i++) o[i] = sum[i] * k >> 16;
    }
}
static float step(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }
static int art_make(struct art *a, const char *path) {
    // The big, blurred copy of the cover: in the picture it is 903 wide, from x 509 to 1412, and starts 118 above the panel. Beyond its edges it goes on mirrored.
    enum { BW = 160, BH = 231, BX = 90, BY = -21, GW = LOW_W / 4, GH = LOW_H / 4 };
    int w, h, ok = 0; uint8_t *s = decode(path, &w, &h, 0), *b = malloc(BW * BH * 4); uint16_t *t = malloc(LOW_W * LOW_H * 8), *f = malloc(BW * BH * 8), glow[GW * GH * 4];
    a->px = malloc((size_t)win_w * win_h * 4); a->low = malloc(LOW_W * LOW_H * 8); uint8_t *p = (uint8_t *)a->px;
    if (!s || !b || !t || !f || !a->px || !a->low) goto out;
    for (size_t i = 0; i < (size_t)w * h * 4; i += 4) if (s[i + 3] != 255) { int al = s[i + 3]; s[i] = (s[i] * al + 21 * (255 - al)) / 255; s[i + 1] = (s[i + 1] * al + 19 * (255 - al)) / 255; s[i + 2] = (s[i + 2] * al + 27 * (255 - al)) / 255; s[i + 3] = 255; }
    // The window is filled. A cover of nearly that shape loses a hair at two sides; any other is shown whole, over a dark, blurred copy of itself.
    float ww = win_w, wh = win_h, k = ww / w > wh / h ? ww / w : wh / h, cw = ww / k, ch = wh / k, cx = (w - cw) / 2, cy = (h - ch) / 2, odd = ww / wh * h / w;
    if (!resample(s, w, h, cx, cy, cx + cw, cy + ch, p, win_w, win_h) || !resample(p, win_w, win_h, 0, 0, win_w, win_h, b, BW, BH)) goto out;
    for (int y = 0; y < LOW_H; y++) for (int x = 0; x < LOW_W; x++) {
        int u = x - BX, v = y - BY; if (u < 0) u = -1 - u; if (u >= BW) u = 2 * BW - 1 - u; if (v >= BH) v = 2 * BH - 1 - v;
        for (int c = 0; c < 4; c++) a->low[(y * LOW_W + x) * 4 + c] = b[(v * BW + u) * 4 + c] << 8;
    }
    if (odd < 0.92f || odd > 1.08f) {
        for (int i = 0; i < BW * BH * 4; i++) f[i] = b[i] << 8;
        for (int i = 0; i < 3; i++) blur(f, BW, BH, 3, t);
        for (int i = 0; i < BW * BH * 4; i++) b[i] = f[i] * 2 / 5 >> 8;
        k = ww / w < wh / h ? ww / w : wh / h; int dw = (int)(w * k + 0.5f), dh = (int)(h * k + 0.5f); dw = dw < 1 ? 1 : dw > win_w ? win_w : dw; dh = dh < 1 ? 1 : dh > win_h ? win_h : dh;
        uint8_t *o = malloc((size_t)dw * dh * 4); int good = o && resample(b, BW, BH, 0, 0, BW, BH, p, win_w, win_h) && resample(s, w, h, 0, 0, w, h, o, dw, dh);
        for (int y = 0; good && y < dh; y++) memcpy(p + ((size_t)(y + (win_h - dh) / 2) * win_w + (win_w - dw) / 2) * 4, o + (size_t)y * dw * 4, (size_t)dw * 4);
        free(o); if (!good) goto out;
    }
    // Towards the left, beside and behind the case, only a glow is left of it: a much softer copy takes over (no letters in a mirror)
    for (int y = 0; y < GH; y++) for (int x = 0; x < GW; x++) for (int c = 0; c < 4; c++) { uint32_t m = 0; for (int i = 0; i < 16; i++) m += a->low[((y * 4 + i / 4) * LOW_W + x * 4 + i % 4) * 4 + c]; glow[(y * GW + x) * 4 + c] = m >> 4; }
    for (int i = 0; i < 3; i++) blur(glow, GW, GH, 2, t);
    for (int i = 0; i < 3; i++) blur(a->low, LOW_W, LOW_H, i ? 1 : 2, t);
    for (int x = 0; x < LOW_W * 46 / 100; x++) {
        uint32_t m = (uint32_t)(256 * (1 - step(0.34f, 0.46f, (x + 0.5f) / LOW_W))), gx = x < 2 ? 0 : (x - 2) / 4, fx = x < 2 ? 0 : ((x - 2) % 4) * 2 + 1; if (gx > GW - 2) gx = GW - 2;
        for (int y = 0; y < LOW_H; y++) {
            uint32_t gy = y < 2 ? 0 : (y - 2) / 4, fy = y < 2 ? 0 : ((y - 2) % 4) * 2 + 1; if (gy > GH - 2) { gy = GH - 2; fy = 8; }
            const uint16_t *g = glow + (gy * GW + gx) * 4; uint16_t *q = a->low + (y * LOW_W + x) * 4;
            for (int c = 0; c < 3; c++) { uint32_t v = ((g[c] * (8 - fx) + g[c + 4] * fx) * (8 - fy) + (g[c + GW * 4] * (8 - fx) + g[c + GW * 4 + 4] * fx) * fy) >> 6; q[c] = (q[c] * (256 - m) + v * m) >> 8; }
        }
    }
    for (size_t i = 0; i < (size_t)win_w * win_h; i++, p += 4) a->px[i] = (uint32_t)p[0] << 16 | p[1] << 8 | p[2];      // RGBA -> XRGB
    ok = 1;
out:
    stbi_image_free(s); free(b); free(t); free(f);
    if (!ok) { free(a->px); free(a->low); a->px = NULL; a->low = NULL; }
    return ok;
}
static struct art *art_get(const char *path) {                          // from the last few, or new
    struct stat st; if (stat(path, &st)) return NULL;
    struct art *o = &arts[0];
    for (int i = 0; i < (int)(sizeof arts / sizeof *arts); i++) {
        struct art *a = &arts[i]; if (a->px && a->size == st.st_size && a->time == st.st_mtime && !strcmp(a->path, path)) { a->used = ++art_clock; return a; }
        if (a->used < o->used) o = a;
    }
    free(o->px); free(o->low); memset(o, 0, sizeof *o);
    if (!art_make(o, path)) return NULL;
    snprintf(o->path, sizeof o->path, "%s", path); o->size = st.st_size; o->time = st.st_mtime; o->used = ++art_clock; return o;
}

// ---------------------------------------------------------------- putting it together
// How much of the cover shows through the theme's colour, 0..256: measured in top-cover.webp. Strongest at the top right and beside the case,
// weak behind the words and towards the bottom, nothing above the upper and below the lower line.
static uint8_t *veil_make(int light) {
    uint8_t *v = malloc(LOW_W * LOW_H); if (!v) return NULL;
    for (int y = 0; y < LOW_H; y++) for (int x = 0; x < LOW_W; x++) {
        float X = (x + 0.5f) / LOW_W, Y = (y + 0.5f) / LOW_H, a = light ? 0.25f : 0.32f;
        a *= step(0.077f, light ? 0.30f : 0.13f, Y) * (1 - 0.8f * step(0.80f, 0.90f, Y)) * (1 - step(0.89f, 0.925f, Y));
        a *= 1 - 0.66f * step(0.46f, 0.58f, X) * (1 - 0.55f * step(0.86f, 0.99f, X)) * step(0.19f, 0.29f, Y);     // behind the words
        a *= 1 - 0.70f * step(0.46f, 0.80f, X) * step(0.46f, 0.74f, Y);
        v[y * LOW_W + x] = (uint8_t)(a * 256 + 0.5f);
    }
    return v;
}
static void background(const uint16_t *low, const uint8_t *veil, uint32_t bg, uint32_t *out) {
    static const uint8_t bayer[8][8] = {{0, 32, 8, 40, 2, 34, 10, 42}, {48, 16, 56, 24, 50, 18, 58, 26}, {12, 44, 4, 36, 14, 46, 6, 38}, {60, 28, 52, 20, 62, 30, 54, 22},
        {3, 35, 11, 43, 1, 33, 9, 41}, {51, 19, 59, 27, 49, 17, 57, 25}, {15, 47, 7, 39, 13, 45, 5, 37}, {63, 31, 55, 23, 61, 29, 53, 21}};
    // 12 bits a colour (8.4) and 4 bits for the place between two pixels: everything stays within 16 bits, and the dots of `bayer` hide the steps between two dark shades
    uint16_t *tint = malloc(LOW_W * LOW_H * 8), row[(LOW_W + 1) * 4], tone[4] = {bg & 255, bg >> 8 & 255, bg >> 16 & 255, 0}; int *at = malloc(W * sizeof *at); uint16_t (*fr)[8] = malloc(W * sizeof *fr), dots[8];
    if (tint && at && fr) {
        for (int i = 0; i < LOW_W * LOW_H; i++) for (int c = 0; c < 4; c++) tint[i * 4 + c] = (tone[c] * (256u - veil[i]) + (c < 3 ? low[i * 4 + 2 - c] * (uint32_t)veil[i] >> 8 : 0)) >> 4;       // B G R -
        for (int x = 0; x < W; x++) { float f = (x + 0.5f) * LOW_W / W - 0.5f; if (f < 0) f = 0; at[x] = (int)f; int g = (int)((f - at[x]) * 16 + 0.5f); for (int i = 0; i < 8; i++) fr[x][i] = i < 4 ? 16 - g : g; at[x] *= 4; }
        for (int y = 0; y < H; y++) {
            float f = (y + 0.5f) * LOW_H / H - 0.5f; if (f < 0) f = 0; int a = (int)f, b = a + 1 < LOW_H ? a + 1 : a; uint16_t k = (uint16_t)((f - a) * 16 + 0.5f), l = 16 - k;
            const uint16_t *p = tint + a * LOW_W * 4, *q = tint + b * LOW_W * 4; uint32_t *d = out + (size_t)y * W;
            for (int i = 0; i < 8; i++) dots[i] = bayer[y & 7][i] * 4 + 2;
            for (int i = 0; i < LOW_W * 4; i++) row[i] = (uint16_t)(p[i] * l + q[i] * k) >> 4;
            memcpy(row + LOW_W * 4, row + LOW_W * 4 - 4, 8);
            for (int x = 0; x < W; x++) d[x] = between(row + at[x], fr[x], dots + (x & 7));
        }
    }
    free(tint); free(at); free(fr);
}
// Colours across the edge of the case, read off the picture pixel by pixel; here averaged to the panel's size
static const uint32_t edge_right[14] = {0x2F2935, 0x241C2A, 0x2F2939, 0x352F3F, 0x322A3A, 0x352E3E, 0x36303F, 0x110C19, 0x15111E, 0x2C2A38, 0x2B2A37, 0x1C1C28, 0x15101D, 0x2A2433};
static const uint32_t edge_top[13] = {0x45354C, 0x695D71, 0x9C93A7, 0x5D5466, 0x3D3645, 0x4E4858, 0x2C2636, 0x150F1F, 0x1D1626, 0x4F4959, 0x504959, 0x28222F, 0x554F5C};
static const uint32_t edge_bottom[14] = {0x34222A, 0x291F2C, 0x3A3442, 0x1E1925, 0x160F1D, 0x504958, 0x66616F, 0x352E3D, 0x413A48, 0x312937, 0x251E2D, 0x2A232F, 0x39333C, 0x332D34};
static const uint32_t sheen[16] = {0x747474, 0x6A6A6A, 0x101010, 0x181818, 0x404040, 0x6C6C6C, 0x747474, 0x626262, 0x484848, 0x303030, 0x202020, 0x161616, 0x0E0E0E, 0x090909, 0x050505, 0x020202};   // light on the left bend of the case
static uint32_t shade_of(const uint32_t *p, int n, int i, int m) {      // entry i of m, made from n entries
    float a = (float)i * n / m, b = (float)(i + 1) * n / m, s[3] = {0};
    for (int k = (int)a; k < n && k < b; k++) { float w = (k + 1 < b ? k + 1 : b) - (k > a ? k : a); for (int c = 0; c < 3; c++) s[c] += w * (p[k] >> (16 - 8 * c) & 255); }
    for (int c = 0; c < 3; c++) s[c] = s[c] / (b - a) + 0.5f;
    return (uint32_t)s[0] << 16 | (uint32_t)s[1] << 8 | (uint32_t)s[2];
}
static int panel_x(float v) { return (int)lrintf(v * W / 1448); }
static int panel_y(float v) { return (int)lrintf(v * W / 1448 + (H - W * 0.75f) / 2); }
static void window_find(void) { win_x = panel_x(CASE_L); win_y = panel_y(WIN_T); win_w = panel_x(WIN_R) - win_x; win_h = panel_y(WIN_B) - win_y; }
static float falloff(float d) { return 0.5f * erfcf(d / 1.41421356f); }
static void shadow_make(uint8_t *m) {                                   // the light comes from above: mostly below the case, hardly at its sides
    float k = 1448.f / W, sg = 12, oy = (H - W * 0.75f) / 2, *cx = malloc(W * sizeof *cx); if (!cx) return;
    for (int x = 0; x < W; x++) { float X = (x + 0.5f) * k; cx[x] = falloff((CASE_L + 13 - X) / sg) * falloff((X - CASE_R + 16) / sg); }
    for (int y = 0; y < H; y++) { float Y = (y + 0.5f - oy) * k, cy = falloff((CASE_T + 24 - Y) / sg) * falloff((Y - CASE_B - 14) / sg); for (int x = 0; x < W; x++) m[(size_t)y * W + x] = (uint8_t)(cx[x] * cy * 242 + 0.5f); }
    free(cx);
}
static inline uint32_t over(uint32_t d, uint32_t s, int a) {            // a = 0..256
    return (((d & 0xff00ff) * (256 - a) + (s & 0xff00ff) * a) >> 8 & 0xff00ff) | (((d & 0xff00) * (256 - a) + (s & 0xff00) * a) >> 8 & 0xff00);
}
void cover_shade(uint32_t *px, const uint8_t *shadow, size_t n, int light, int strength) {
    if (light) strength = strength * 100 >> 8;
    for (size_t i = 0; i < n; i++) if (shadow[i]) { int a = shadow[i] * strength >> 8; px[i] = over(px[i], light ? 0x1A1622 : 0, a + (a >> 7)); }
}
static void put_case(uint32_t *px, const uint8_t *shadow, const uint32_t *art, int light) {
    int x0 = panel_x(CASE_L), x1 = panel_x(CASE_R + 0.5f), y0 = panel_y(CASE_T), y1 = panel_y(CASE_B + 0.5f), wr = win_x + win_w, wb = win_y + win_h, joint = panel_x(CASE_R - 22), sw = panel_x(CASE_L + 16) - x0;
    uint32_t bar[64], bend[64]; float rl = 8.5f * W / 1448, rr = 13 * W / 1448.f; if (x1 - wr > 64 || sw > 64) return;
    for (int i = 0; i < x1 - wr; i++) bar[i] = shade_of(edge_right, 14, i, x1 - wr);
    for (int i = 0; i < sw; i++) bend[i] = shade_of(sheen, 16, i, sw) & 255;
    int m = panel_x(CASE_L + 60) - x0, sx0 = x0 > m ? x0 - m : 0, sx1 = x1 + m < W ? x1 + m : W;        // the shadow does not reach farther
    for (int y = 0; y < H; y++) if (y >= y0 - m && y < y1 + m) cover_shade(px + (size_t)y * W + sx0, shadow + (size_t)y * W + sx0, sx1 - sx0, light, 256);
    for (int y = y0; y < y1; y++) {
        uint32_t *d = px + (size_t)y * W, line = 0, first[64]; int in = y >= win_y && y < wb, dy0 = y - y0, dy1 = y1 - 1 - y;
        if (!in) line = y < win_y ? shade_of(edge_top, 13, dy0, win_y - y0) : shade_of(edge_bottom, 14, y - wb, y1 - wb);
        float cy = dy0 < rr ? rr - dy0 - 0.5f : dy1 < rr ? rr - dy1 - 0.5f : 0; int near = cy > 0, keep = near ? (int)rr + 2 : 0;       // only the corners are round
        uint32_t left[24], right[24]; if (keep > 24) keep = 24;
        for (int i = 0; i < keep; i++) { left[i] = d[x0 + i]; right[i] = d[x1 - 1 - i]; }
        if (in) memcpy(d + win_x, art + (size_t)(y - win_y) * win_w, (size_t)win_w * 4); else for (int x = x0; x < wr; x++) d[x] = line;
        for (int x = wr; x < x1; x++) d[x] = bar[x - wr];
        if (y < win_y) { for (int x = joint; x < x1; x++) d[x] = over(line, bar[x > wr ? x - wr : 0], 150); d[joint] = over(d[joint], 0x0C0814, 200); }        // the end cap of the upper rail
        if (dy0 && dy1) for (int i = 0; i < sw; i++) { first[i] = d[x0 + i]; d[x0 + i] = over(first[i], 0xFFFFFF, bend[i]); }
        if (y == win_y || y == wb - 1) for (int x = win_x; x < wr; x++) d[x] = over(d[x], 0xFFFFFF, y == win_y ? 64 : 80); else if (in) d[wr - 1] = over(d[wr - 1], 0xFFFFFF, 64);     // the sleeve's edge catches the light
        for (int i = 0; i < keep; i++) for (int side = 0; side < 2; side++) {
            float r = side ? rr : rl, dx = r - i - 0.5f, dy = dy0 < dy1 ? r - dy0 - 0.5f : r - dy1 - 0.5f, e; if (dx <= 0 || dy <= 0) continue;
            uint32_t *q = side ? d + x1 - 1 - i : d + x0 + i; e = r - sqrtf(dx * dx + dy * dy); float rim = 1 - fabsf(e - 0.7f) / 0.9f;
            if (rim > 0) *q = over(*q, 0x8E8699, (int)(120 * rim));     // light rim round the corners
            if (e < 0.5f) *q = over(side ? right[i] : left[i], *q, e <= -0.5f ? 0 : (int)((e + 0.5f) * 256));
        }
    }
}

// ---------------------------------------------------------------- the two processes
struct ask { uint32_t id; int slot, theme; char path[3][COVER_PATH]; };
struct told { uint32_t id; int slot, ok; };
struct shared { char busy[COVER_PATH]; };                               // the file being read right now: known even when reading it ends badly
static struct shared *sh; static size_t sh_size, pic;
static pid_t child; static int to = -1, from = -1, deaths; static uint32_t open_id;
static struct ask last_ask;
#define SHADOW ((uint8_t *)sh + 4096)
#define PLACE(slot, k) ((uint32_t *)(void *)((uint8_t *)sh + 4096 + pic / 4 + ((size_t)(slot) * 2 + (k)) * pic))

static void work(int in, int out) {
    uint8_t *veil[2] = {veil_make(0), veil_make(1)}; struct ask a; if (!veil[0] || !veil[1]) _exit(3);
    for (int have = 0;;) {
        if (!have && read(in, &a, sizeof a) != (ssize_t)sizeof a) _exit(0);     // the list has ended
        for (struct pollfd p = {in, POLLIN, 0}; poll(&p, 1, 0) > 0; ) if (read(in, &a, sizeof a) != (ssize_t)sizeof a) _exit(0);      // only the newest question counts
        have = 0; struct told t = {a.id, a.slot, 0}; int light = themes[a.theme].light;
        a.path[0][COVER_PATH - 1] = a.path[1][COVER_PATH - 1] = a.path[2][COVER_PATH - 1] = 0;
        alarm(20); strcpy(sh->busy, a.path[0]); struct art *r = art_get(a.path[0]);
        if (r) {
            uint32_t *b = PLACE(a.slot, 0), *f = PLACE(a.slot, 1); canvas c; theme = a.theme;
            background(r->low, veil[light], T->bg, b); memcpy(f, b, pic); put_case(f, SHADOW, r->px, light); canvas_init(&c, f, W, H); upper_lines(&c); t.ok = 1;
        }
        *sh->busy = 0; alarm(0); if (write(out, &t, sizeof t) != (ssize_t)sizeof t) _exit(0);
        for (int i = 1; i < 3 && !have; i++) {                          // and now the neighbours, while nothing else is asked for
            struct pollfd p = {in, POLLIN, 0}; if (poll(&p, 1, 0) > 0) break;
            if (*a.path[i]) { alarm(20); strcpy(sh->busy, a.path[i]); art_get(a.path[i]); *sh->busy = 0; alarm(0); }
        }
    }
}
static void only_keep(int a, int b) {                                   // the panels and pads belong to the list, not to its helpers
    for (int i = 3; i < 256; i++) if (i != a && i != b) close(i);
}
static void memory_limit(void) {                                         // no picture may use up the memory
#ifndef __SANITIZE_ADDRESS__
    struct rlimit r = {240u << 20, 240u << 20}; setrlimit(RLIMIT_DATA, &r);
#endif
}
void cover_helper(int a, int b) { only_keep(a, b); memory_limit(); }
int cover_small(const char *path, uint32_t *px, int W2, int H2) {
    int w, h, ok = 0; uint8_t *s = decode(path, &w, &h, 0), *o = NULL; if (!s) return 0;
    for (size_t i = 0; i < (size_t)w * h * 4; i += 4) if (s[i + 3] != 255) { int al = s[i + 3]; s[i] = (s[i] * al + 21 * (255 - al)) / 255; s[i + 1] = (s[i + 1] * al + 19 * (255 - al)) / 255; s[i + 2] = (s[i + 2] * al + 27 * (255 - al)) / 255; s[i + 3] = 255; }
    // A cover fills the place: a wide place shows its middle, a little above the centre, where the names mostly are. A picture that is no cover (wide or square) is shown whole, on a plain dark ground
    float kx = (float)W2 / w, ky = (float)H2 / h, odd = kx / ky, k = w < h && odd > 0.8f ? fmaxf(kx, ky) : odd < 0.92f || odd > 1.08f ? fminf(kx, ky) : fmaxf(kx, ky);
    int dw = (int)lrintf(w * k), dh = (int)lrintf(h * k); dw = dw < 1 ? 1 : dw > W2 ? W2 : dw; dh = dh < 1 ? 1 : dh > H2 ? H2 : dh;
    float cw = dw / k, ch = dh / k, cx = (w - cw) / 2, cy = (h - ch) * 0.4f, band = h * 0.108f; if (odd > 1 && w < h) cy = h - ch < band ? 0 : fmaxf(cy, band);     // the band of the console at the top: all of it, or nothing
    if (cx < 0) { cx = 0; cw = w; } if (cy < 0) { cy = 0; ch = h; }
    if ((o = malloc((size_t)dw * dh * 4)) && resample(s, w, h, cx, cy, cx + cw, cy + ch, o, dw, dh)) {
        int x0 = (W2 - dw) / 2, y0 = (H2 - dh) / 2; float r = W2 * 0.045f; ok = 1;
        for (int y = 0; y < H2; y++) for (int x = 0; x < W2; x++) {
            uint32_t c = 0x15131B; if (x >= x0 && x < x0 + dw && y >= y0 && y < y0 + dh) { const uint8_t *q = o + ((size_t)(y - y0) * dw + x - x0) * 4; c = (uint32_t)q[0] << 16 | q[1] << 8 | q[2]; }
            float dx = fmaxf(r - x - 0.5f, x + 0.5f - W2 + r), dy = fmaxf(r - y - 0.5f, y + 0.5f - H2 + r), a = dx > 0 && dy > 0 ? r - sqrtf(dx * dx + dy * dy) + 0.5f : 1;
            uint32_t m = a >= 1 ? 255 : a <= 0 ? 0 : (uint32_t)(a * 255 + 0.5f);
            *px++ = m == 255 ? 0xff000000 | c : m << 24 | (c >> 16) * m / 255 << 16 | (c >> 8 & 255) * m / 255 << 8 | (c & 255) * m / 255;
        }
    }
    free(o); stbi_image_free(s); return ok;
}
static int start(void) {
    int in[2], out[2]; if (deaths > 20) return 0;
    if (pipe2(in, O_CLOEXEC)) return 0;
    if (pipe2(out, O_CLOEXEC)) { close(in[0]); close(in[1]); return 0; }
    pid_t me = getpid(); child = fork();
    if (!child) {
        prctl(PR_SET_PDEATHSIG, SIGKILL); if (getppid() != me) _exit(0);
        prctl(PR_SET_NAME, "2wist:cover"); signal(SIGTERM, SIG_DFL); signal(SIGINT, SIG_IGN); signal(SIGHUP, SIG_DFL); signal(SIGUSR1, SIG_IGN);
        only_keep(in[0], out[1]); if (setpriority(PRIO_PROCESS, 0, 5)) {}
        memory_limit();
        work(in[0], out[1]); _exit(0);
    }
    close(in[0]); close(out[1]);
    if (child < 0) { child = 0; close(in[1]); close(out[0]); return 0; }
    to = in[1]; from = out[0]; fcntl(to, F_SETFL, O_NONBLOCK); fcntl(from, F_SETFL, O_NONBLOCK); return 1;
}
static void ended(void) { if (to >= 0) close(to); if (from >= 0) close(from); to = from = -1; if (child > 0) { kill(child, SIGKILL); while (waitpid(child, NULL, 0) < 0 && errno == EINTR) {} } child = 0; }

int cover_open(int w, int h) {
    if (sh && w == W && h == H) return 1;
    cover_close(); W = w; H = h; pic = (size_t)w * h * 4; sh_size = 4096 + pic / 4 + pic * 2 * SLOTS;
    void *p = mmap(NULL, sh_size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0); if (p == MAP_FAILED) return 0;
    sh = p; window_find(); shadow_make(SHADOW); return 1;
}
void cover_close(void) { ended(); if (sh) munmap(sh, sh_size); sh = NULL; open_id = 0; }
int cover_ask(uint32_t id, int slot, int th, const char *path, const char *n1, const char *n2) {
    if (!sh || (to < 0 && !start())) return 0;
    struct ask *a = &last_ask; memset(a, 0, sizeof *a); a->id = id; a->slot = slot; a->theme = th;
    snprintf(a->path[0], COVER_PATH, "%s", path); snprintf(a->path[1], COVER_PATH, "%s", n1); snprintf(a->path[2], COVER_PATH, "%s", n2);
    if (write(to, a, sizeof *a) != (ssize_t)sizeof *a) return 0;
    open_id = id; return 1;
}
int cover_fd(void) { return from; }
int cover_busy(void) { return open_id != 0; }
int cover_answer(uint32_t *id, int *ok) {
    struct told t; if (from < 0) return 0;
    ssize_t n = read(from, &t, sizeof t);
    if (n == (ssize_t)sizeof t) { *id = t.id; *ok = t.ok; if (t.id == open_id) open_id = 0; return 1; }
    if (n < 0 && (errno == EAGAIN || errno == EINTR)) return 0;
    char bad[COVER_PATH]; snprintf(bad, sizeof bad, "%s", sh->busy); *sh->busy = 0; deaths++; ended();      // it died over a file
    fprintf(stderr, "2wist-menu: this cover cannot be read: %s\n", bad); if (*bad) cover_bad(bad);
    *id = open_id; *ok = 0; if (!open_id) return 0;
    if (!strcmp(bad, last_ask.path[0]) || !cover_ask(open_id, last_ask.slot, last_ask.theme, last_ask.path[0], "", "")) { open_id = 0; return 1; }     // a neighbour's file: ask for the chosen one again
    return 0;
}
const uint32_t *cover_behind(int slot) { return PLACE(slot, 0); }
const uint32_t *cover_picture(int slot) { return PLACE(slot, 1); }
const uint8_t *cover_shadow(void) { return SHADOW; }
int picture_file_ok(const char *path) {
    pid_t p = fork(); int st = 1;
    if (!p) { only_keep(-1, -1); alarm(10); memory_limit(); int w, h; uint8_t *d = decode(path, &w, &h, 1); _exit(!d); }
    while (p > 0 && waitpid(p, &st, 0) < 0 && errno == EINTR) {}
    return p > 0 && WIFEXITED(st) && !WEXITSTATUS(st);
}
