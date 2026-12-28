#ifndef TWIST_SEARCH_H
#define TWIST_SEARCH_H
#include "ui_lang.h"

enum { KB_ROWS=5, KB_COLS=11, QUERY_LIMIT=32 };
struct keyboard {
    int lang, rows, cols, width[KB_ROWS], x, y;
    const char *label;
    char key[KB_ROWS][KB_COLS][5];
    int length;
    char display[4*QUERY_LIMIT+1], folded[4*QUERY_LIMIT+1];
};

// Language changes affect only the layout. A mixed-script query survives L/R.
void keyboard_layout(struct keyboard *kb, int lang);
void keyboard_move(struct keyboard *kb, int dx, int dy);
void keyboard_edit(struct keyboard *kb, int erase);
char *search_index(const char *const names[], int count);
#endif
