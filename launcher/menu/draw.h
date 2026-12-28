// Software drawing for the 2wist game list: shapes, pictures and text on a 32-bit canvas. No GPU, no toolkit.
// All positions are in "design pixels": the user's design is 1024x768 per panel, and a smaller panel scales them down.
#ifndef TWIST_DRAW_H
#define TWIST_DRAW_H
#include <stddef.h>
#include <stdint.h>

typedef struct { uint32_t *px; int w, h; float s, ox, oy; int alpha; } canvas;          // XRGB8888; s = panel pixels per design pixel; alpha 0..256 = strength of all drawing
void canvas_init(canvas *c, uint32_t *px, int w, int h);
void clear(canvas *c, uint32_t rgb);

// Shapes
void rect(canvas *c, float x, float y, float w, float h, uint32_t rgb);                // straight, soft edges where it falls between pixels
void hline(canvas *c, float x0, float x1, float y, float t, uint32_t rgb);             // y = middle, t = thickness; never thinner than one pixel
void vline(canvas *c, float x, float y0, float y1, float t, uint32_t rgb);
void round_rect(canvas *c, float x, float y, float w, float h, float r, uint32_t rgb);
void round_box(canvas *c, float x, float y, float w, float h, float r, float t, uint32_t rgb);   // outline, x y w h = middle of the line
void disc(canvas *c, float x, float y, float r, uint32_t rgb);
void ring(canvas *c, float x, float y, float r, float t, uint32_t rgb);                // r = middle of the line
void stroke(canvas *c, const float (*p)[3], int n, int closed, uint32_t rgb);          // points x, y, thickness; round ends
void polygon(canvas *c, const float (*p)[2], int n, uint32_t rgb);
void clip_x(canvas *c, float x0, float x1, float soft);                                // limits all drawing; soft = width of the fading edges; x1 = x0 = off

// Whole rows of pixels, for the animations: plain loops that the compiler turns into NEON. t = 0..256
void mix_rows(uint32_t *d, const uint32_t *a, const uint32_t *b, size_t n, int t);     // from a (0) to b (256); d may be a
void fade_rows(uint32_t *d, const uint32_t *a, uint32_t rgb, size_t n, int t);         // from a (0) to one colour (256)

// Pictures (assets/*.rle, see assets.py)
typedef struct { int w, h; uint32_t *px; } picture;                                    // colour already multiplied by alpha
int picture_load(picture *p, const char *path);
void picture_free(picture *p);
void picture_draw(canvas *c, const picture *p, float x, float y);                      // x, y in design pixels, rounded to whole panel pixels
// p turned by angle around its middle, which sits at x, y (panel pixels); nothing left of x0
void picture_spin(canvas *c, const picture *p, float x, float y, float angle, int x0);

// Text
enum { F_TITLE, F_LIST, F_TAB, F_INFO, F_CLOCK, F_COUNT, F_KEY, F_PLAYED, F_ROLES };             // see the table in draw.c
enum { LEFT, CENTER, RIGHT };
int fonts_open(const char *const *dirs, int ndirs);                                    // 0 = no usable font
const char *fonts_describe(void);
void fonts_close(void);
void role_size(int role, float px);                                                    // another size for a role, in pixels at 640x480; 0 = the one in the table
float text_width(canvas *c, int role, const char *s);                                  // design pixels
// y = middle of the capital letters (both fonts: 0.706 of the size high), so a size can change without moving. Longer than maxw (> 0): cut with an ellipsis. Returns the width drawn.
float text(canvas *c, int role, const char *s, float x, float y, int align, float maxw, uint32_t rgb);
// Read one UTF-8 character; broken bytes give U+FFFD and move on by one.
uint32_t utf8_next(const char **s);
#endif
