// Covers: a process of its own reads the picture file, puts it into the drawn case and makes the blurred background.
// A process, so that the keys never wait for it, and so that a broken picture file cannot take the game list with it.
#ifndef TWIST_COVER_H
#define TWIST_COVER_H
#include "draw.h"
enum { COVER_PATH = 440, SLOTS = 2 };
// Where things are in the user's picture (../design/top-cover.webp, 1448x1086), and here on the 1024x768 panel
#define PIC(v) ((v) * (1024.f / 1448.f))
enum { CASE_L = 104, CASE_T = 132, CASE_R = 504, CASE_B = 715, WIN_T = 143, WIN_R = 493, WIN_B = 704 };       // the case, and the window for the cover in it

int cover_open(int w, int h);                                           // size of the panel; 0 = no memory
void cover_close(void);
// Have the picture made; an older question that has not been answered yet is dropped. next = up to two covers to get ready afterwards ("" = none)
int cover_ask(uint32_t id, int slot, int theme, const char *path, const char *next1, const char *next2);
int cover_fd(void);                                                     // becomes readable with an answer; -1 = nothing asked yet
int cover_busy(void);
int cover_answer(uint32_t *id, int *ok);                                // 1 = an answer, 0 = none yet
const uint32_t *cover_behind(int slot);                                 // the whole panel: background only
const uint32_t *cover_picture(int slot);                                // the whole panel: background, lines, logo, shadow and case
void cover_shade(uint32_t *px, const uint8_t *shadow, size_t n, int light, int strength);        // strength 0..256
const uint8_t *cover_shadow(void);                                      // the whole panel: how dark the case's shadow is, 0..255
int picture_check(const uint8_t *d, size_t n, int *w, int *h);          // 1 = JPEG, 2 = PNG, of a sensible size and not cut off; 0 = no
int picture_file_ok(const char *path);                                  // the whole file really is a JPEG (runs in a process of its own)
int cover_small(const char *path, uint32_t *px, int w, int h);            // the whole cover, w x h, with round corners (alpha, as in struct picture); 0 = cannot be read. For thumbs.c
void cover_helper(int a, int b);                                        // in a new process: keep only these two files open, and little memory
uint32_t *save_picture(const char *file, int w, int h);
#endif
