#ifndef TWIST_UI_LANG_H
#define TWIST_UI_LANG_H

// Keep columns in words.c and ui_lang.c in this order. SYSTEM_LANG is a preference,
// never an index into a translation table.
enum { SYSTEM_LANG = -1, KOREAN, ENGLISH, GERMAN, SPANISH, FINNISH, ITALIAN,
       BRAZILIAN, RUSSIAN, ZH_CN, ZH_HANT, LANGUAGES };
extern int language;
int ui_language_id(const char *code);
const char *ui_language_code(int preference);
void ui_select_language(int preference, const char *root);
const char *ui_text(const char *korean);

#endif
