// The 2wist game list: data, keys and pictures. Knows nothing about the screen device, so the PC preview runs the same code.
#ifndef TWIST_MENU_H
#define TWIST_MENU_H
#include "draw.h"
#include <poll.h>

enum key { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_B, K_X, K_Y, K_L, K_R, K_START, K_SELECT, K_KEYS };
enum { ACT_NONE, ACT_PLAY, ACT_QUIT };
enum { TOUCH_DOWN, TOUCH_MOVE, TOUCH_UP };
enum { UPPER = 1, LOWER = 2 };
enum { MENU_FDS = 6 };
enum { SOUND_READY, SOUND_MOVE, SOUND_OK, SOUND_BACK, SOUNDS };             // SOUND_READY = none yet, but keys are coming

// home = the player's folder (/data/2wist), app = folder with assets/ and fonts/, root = put in front of /data and /run (PC preview; "" on a handheld)
int menu_open(const char *home, const char *app, const char *root);
void menu_close(void);
void menu_time(double now);                                             // seconds on any clock that only goes forward; once in every round of the main loop, before everything else
void menu_helpers(void);                                                // the list is on the panel: now read game numbers and, if wanted, fetch covers
int menu_fds(struct pollfd *p);                                         // files that wake the program (at most MENU_FDS)
void menu_events(void);                                                 // look at them
int menu_tick(double *wake);                                            // moves everything on; ACT_*; wake = when it wants to be called again, untouched = not at all
void menu_rescan(void);
int menu_stick_view(void);
void menu_sticks(const float axes[4], unsigned present);                                                 // folders may have come or gone (memory card)
int menu_key(enum key k, int repeat);                                   // ACT_*; Play answers later, through menu_tick, when the disc has turned
int menu_touch(int phase, float x, float y);                            // lower panel, design pixels (1024x768)
void menu_status(int hour, int minute, int battery, int wifi);          // battery 0..100 or -1 = none; wifi 0 = off .. 3 = strong
int menu_dirty(void);                                                   // panels that need drawing (UPPER | LOWER); clears the note
void menu_draw(canvas *c, int panel);
void menu_awake(int on);                                                // 0 = the panels are off: a game must not start by itself
int menu_choice(const char *file);                                      // after ACT_PLAY: line 1 = game file, line 2 = normal, noskip or half, line 3 = title, line 4 = slot (0 = normal)
double menu_screen_off(void);                                           // seconds without a press until the panels go off, 0 = never
extern void (*menu_on_sound)(int kind, int percent);                     // called when a key or a touch did something; never with the sounds off (sound.h)
void menu_level(int kind, int percent);                                 // volume or brightness has changed: NOTICE_... of notice.h
void menu_failed(char why);                                             // the game did not start: B = no BIOS, U = a BIOS that cannot be used, E = anything else
int menu_launch_slot(void);
void menu_launch_error(canvas *c);
int played_add(const char *path, long seconds, double ago);             // more play time for a game that was started `ago` seconds before now. Needs menu_home()
void menu_home(const char *home);
void update_shown(void);                                                // the first picture is on the panel: a new version has proved itself
#endif
