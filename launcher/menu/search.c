// Search is local. Keep the player's spelling separate from the lookup key.
#include "menu_i.h"
#include "search.h"
#include "readings.h"
#include <stdlib.h>
#include <string.h>

static const struct layout {
    const char *label, *row[KB_ROWS];
} layouts[LANGUAGES] = {
    [KOREAN]   = {"KO", {"ABCDEFGHIJ","KLMNOPQRST","UVWXYZ0123","456789ㄱㄴㄷㄹ","ㅁㅂㅅㅇㅈㅊㅋㅌㅍㅎ"}},
    [ENGLISH]  = {"EN", {"ABCDEFGHI","JKLMNOPQR","STUVWXYZ0","123456789"}},
    [GERMAN]   = {"DE", {"ABCDEFGHIJ","KLMNOPQRST","UVWXYZÄÖÜß","0123456789"}},
    [SPANISH]  = {"ES", {"ABCDEFGHI","JKLMNÑOPQ","RSTUVWXYZ","ÁÉÍÓÚÜ","0123456789"}},
    [FINNISH]  = {"FI", {"ABCDEFGHIJ","KLMNOPQRST","UVWXYZÅÄÖ","0123456789"}},
    [ITALIAN]  = {"IT", {"ABCDEFGHI","JKLMNOPQR","STUVWXYZ","ÀÈÉÌÍÒÓÙÚ","0123456789"}},
    [BRAZILIAN]= {"PT", {"ABCDEFGHIJ","KLMNOPQRST","UVWXYZÇÃÕ","ÁÀÂÉÊÍÓÔÚÜ","0123456789"}},
    [RUSSIAN]  = {"RU", {"АБВГДЕЁЖЗИЙ","КЛМНОПРСТУФ","ХЦЧШЩЪЫЬЭЮЯ","0123456789"}},
    [ZH_CN]    = {"拼音", {"ABCDEFGHI","JKLMNOPQR","STUVWXYZ0","123456789"}},
    [ZH_HANT]  = {"注音", {"ㄅㄆㄇㄈㄉㄊㄋㄌㄍㄎ","ㄏㄐㄑㄒㄓㄔㄕㄖㄗㄘ","ㄙㄧㄨㄩㄚㄛㄜㄝㄞㄟ","ㄠㄡㄢㄣㄤㄥㄦ","0123456789"}}
};

void keyboard_layout(struct keyboard *kb, int lang) {
    if (lang<0 || lang>=LANGUAGES) lang=ENGLISH;
    const struct layout *l=&layouts[lang];
    kb->lang=lang; kb->label=l->label;
    kb->x=kb->y=kb->rows=kb->cols=0;
    for (int y=0; y<KB_ROWS && l->row[y]; ++y) {
        const char *p=l->row[y];
        int x=0;
        while (*p && x<KB_COLS) {
            char *s=kb->key[y][x++];
            s[utf8_put(s,utf8_next(&p))]=0;
        }
        kb->width[y]=x;
        if (x>kb->cols) kb->cols=x;
        ++kb->rows;
    }
}
void keyboard_move(struct keyboard *kb, int dx, int dy) {
    int old=kb->width[kb->y];
    kb->y=(kb->y+dy+kb->rows)%kb->rows;
    int n=kb->width[kb->y];
    if (dy) {
        kb->x+=(n-old)/2;
        if (kb->x<0) kb->x=0;
        if (kb->x>=n) kb->x=n-1;
    } else kb->x=(kb->x+dx+n)%n;
}

enum reading { BASE, UMLAUT, PIN_INITIAL, BOPOMOFO, BOPO_INITIAL, PIN_V };
enum variants { HAS_HAN=1, HAS_UMLAUT=2, HAS_V=4 };

// Each Han character contributes at most three UTF-8 Bopomofo symbols.
// The title buffer needs at most 3 * input bytes, a keyboard query never contains Han.
static size_t fold(char *out, const char *p, enum reading mode, unsigned *variants) {
    static const char *const cho[]={"ㄱ","ㄱ","ㄴ","ㄷ","ㄷ","ㄹ","ㅁ","ㅂ","ㅂ","ㅅ","ㅅ","ㅇ","ㅈ","ㅈ","ㅊ","ㅋ","ㅌ","ㅍ","ㅎ"};
    static const char latin[]="AAAAAAACEEEEIIIIDNOOOOO*OUUUUYPS";
    char *d=out;
    while (*p) {
        uint32_t c=utf8_next(&p);
        if (c>=0xff01 && c<=0xff5e) c-=0xfee0;
        if (c>='a' && c<='z') c-='a'-'A';
        if ((c>='A' && c<='Z') || (c>='0' && c<='9')) { *d++=c; continue; }
        if (c==0xdf || c==0x1e9e) { *d++='S'; *d++='S'; continue; }
        if (c>=0xc0 && c<0x100) {
            unsigned i=(c-0xc0)&31;
            if (latin[i]!='*') *d++=latin[i];
            if (i==4 || i==22 || i==28) {
                *variants|=HAS_UMLAUT;
                if (mode==UMLAUT) *d++='E';
            }
            continue;
        }
        if (c>=0xac00 && c<=0xd7a3) {
            memcpy(d,cho[(c-0xac00)/588],3); d+=3;
        } else if (c>=0x1100 && c<=0x1112) {
            memcpy(d,cho[c-0x1100],3); d+=3;
        } else if ((c>=0x3131 && c<=0x314e) || (c>=0x3105 && c<=0x3129)) {
            d+=utf8_put(d,c);
        } else if ((c>=0x410 && c<=0x44f) || c==0x401 || c==0x451) {
            if (c==0x401 || c==0x451) c=0x415; // Ё and Е
            if (c>=0x430) c-=0x20;
            d+=utf8_put(d,c);
        } else if (c>=0x3400 && c<0xa000) {
            unsigned i=han_reading[c-0x3400];
            if (!i) { *d++=1; continue; }
            *variants|=HAS_HAN;
            if (mode==BOPOMOFO || mode==BOPO_INITIAL) {
                const char *b=syllables[i].bopo;
                size_t n=mode==BOPO_INITIAL?3:strlen(b);
                memcpy(d,b,n); d+=n;
            } else {
                const char *s=syllables[i].pin;
                do {
                    if (*s=='V') *variants|=HAS_V;
                    *d++=(*s=='V' && mode!=PIN_V)?'U':*s;
                } while (mode!=PIN_INITIAL && *++s);
            }
        }
    }
    *d=0;
    return (size_t)(d-out);
}

void keyboard_edit(struct keyboard *kb, int erase) {
    size_t n=strlen(kb->display);
    if (erase) {
        if (!n) return;
        do { --n; } while (n && (kb->display[n]&0xc0)==0x80);
        kb->display[n]=0;
        --kb->length;
    } else {
        if (kb->length>=QUERY_LIMIT) return;
        strcpy(kb->display+n,kb->key[kb->y][kb->x]);
        ++kb->length;
    }
    unsigned flags=0;
    fold(kb->folded,kb->display,BASE,&flags);
}

// Alias boundaries cannot match a query. Index once when a title changes,
// including phonetic aliases only for names that actually contain Han.
char *search_index(const char *const names[], int count) {
    size_t bytes=0;
    for (int j=0;j<count;j++) if (names[j]) bytes+=strlen(names[j])+1;
    if (bytes>(SIZE_MAX-1)/18) return NULL;
    char *out=malloc(18*bytes+1);
    if (!out) return NULL;
    size_t used=0;
    for (int j=0;j<count;j++) {
        const char *s=names[j];
        if (!s || !*s) continue;
        int dup=0;
        for (int k=0;k<j;k++) if (names[k] && !strcmp(names[k],s)) dup=1;
        if (dup) continue;
        unsigned flags=0;
        static const unsigned need[]={
            [UMLAUT]=HAS_UMLAUT, [PIN_INITIAL]=HAS_HAN, [BOPOMOFO]=HAS_HAN,
            [BOPO_INITIAL]=HAS_HAN, [PIN_V]=HAS_V
        };
        for (int m=BASE;m<=PIN_V;m++) {
            if (need[m] && !(need[m]&flags)) continue;
            size_t n=fold(out+used,s,m,&flags);
            if (n) { used+=n; out[used++]=1; }
        }
    }
    out[used]=0;
    char *fit=realloc(out,used+1);
    return fit?fit:out;
}
