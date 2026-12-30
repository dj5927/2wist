// The short sounds of the game list: a step, a choice, and back.
#ifndef TWIST_SOUND_H
#define TWIST_SOUND_H
#include <stdint.h>
#include "menu.h"
enum { SOUND_RATE = 48000, SOUND_LONGEST = SOUND_RATE / 4 };
int sound_make(int kind, int16_t *out);                                 // one channel, at most SOUND_LONGEST samples; returns how many
void sound_open(void);                                                  // before anything else is open: it forks
void sound_play(int kind, int percent);                                 // for menu_on_sound
void sound_end(void);                                                   // what still sounds is played to its end, then the device is free
void sound_wait(void);                                                  // until it is
#endif
