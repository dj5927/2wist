// Small covers: for the cover view of the list and for the page that deletes a cover. A process of its own makes them
// (as in cover.h: the keys never wait, and a broken file cannot take the list with it); the last few dozen are kept.
#ifndef TWIST_THUMBS_H
#define TWIST_THUMBS_H
#include "draw.h"
void thumbs_begin(int w, int h);                                        // before a drawing that uses them: size in panel pixels; another size drops all
const picture *thumb(const char *path, int ahead);                      // NULL = not there yet, but it will come; ahead = not in sight, only to have it ready
void thumbs_go(void);                                                   // after the drawing: have the next one made
int thumbs_fd(void);                                                    // becomes readable with an answer; -1 = nothing asked yet
int thumbs_busy(void);
int thumbs_read(void);                                                  // 1 = something in sight has changed: draw again
void thumbs_forget(const char *path);                                   // the file is another one now, or gone; NULL = all
void thumbs_close(void);
#endif
