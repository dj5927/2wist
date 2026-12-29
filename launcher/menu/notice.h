// The short notices at the top middle of the upper panel: the level of volume and brightness, why a game did not start, and that something was not saved.
#ifndef TWIST_NOTICE_H
#define TWIST_NOTICE_H
#include "draw.h"
enum { NOTICE_NONE, NOTICE_VOLUME, NOTICE_BRIGHTNESS };
enum { NOTICE_HEIGHT = 144 };                                           // design pixels from the upper edge that a level can touch
#define NOTICE_SECONDS 1.6
#define NOTICE_WORDS_SECONDS 6
// The system writes "volume 45" or "brightness 60" into this file after each press of a volume key, with the level it has come to
#define NOTICE_DIR "/run/banana"
int notice_read(const char *dir, int *percent);                         // NOTICE_... or NOTICE_NONE
void notice_level(canvas *c, int theme, int kind, int percent);         // theme 0 navy, 1 light, 2 black
void notice_words(canvas *c, int theme, const char *what, const char *more);    // more may be NULL
#endif
