// A display name is longer than a search query. Never feed it into the
// search buffer, or normalize it to the search alphabet.
#ifndef TWIST_NAME_ENTRY_H
#define TWIST_NAME_ENTRY_H
#include "menu_i.h"
#include "search.h"
#include <string.h>
struct name_entry {
    struct keyboard keys;
    char text[TITLE_MAX+1];
    int lower, tools, tool;
};
static void name_layout(struct name_entry *e,int lang) {
    struct keyboard *b=&e->keys;
    keyboard_layout(b,lang);
    if(lang==KOREAN) {
        // All of the modern initials and vowels, including compound vowels.
        const char *rows[]={"ㄱㄴㄷㄹㅁㅂㅅㅇㅈㅊㅋ","ㅌㅍㅎㄲㄸㅃㅆㅉㅏㅑㅓ","ㅕㅗㅛㅜㅠㅡㅣㅐㅒㅔㅖ","ㅘㅙㅚㅝㅞㅟㅢ","0123456789"};
        b->cols=11; b->rows=5;
        for(int j=0;j<5;j++) {
            const char *p=rows[j]; int i=0;
            while(*p) {
                char *s=b->key[j][i++];
                s[utf8_put(s,utf8_next(&p))]=0;
            }
            b->width[j]=i;
        }
    }
    if(e->lower) for(int y=0;y<b->rows;y++) for(int x=0;x<b->width[y];x++) {
        const char *p=b->key[y][x]; unsigned v=utf8_next(&p);
        if((v>='A' && v<='Z') || (v>=192 && v<=222 && v!=215) || (v>=0x410 && v<=0x42f)) v+=32;
        else if(v==0x401) v=0x451;
        char *s=b->key[y][x]; s[utf8_put(s,v)]=0;
    }
}
static size_t name_last(const char *s) {
    size_t n=strlen(s);
    if(n) do { n--; } while(n && (s[n]&0xc0)==0x80);
    return n;
}
static int name_jamo(const char *table,unsigned ch) {
    for(int i=0;*table;i++) if(utf8_next(&table)==ch) return i;
    return -1;
}
static void name_put(struct name_entry *e,const char *key) {
    static const char first[]="ㄱㄲㄴㄷㄸㄹㅁㅂㅃㅅㅆㅇㅈㅉㅊㅋㅌㅍㅎ",last[]=" ㄱㄲㄳㄴㄵㄶㄷㄹㄺㄻㄼㄽㄾㄿㅀㅁㅂㅄㅅㅆㅇㅈㅊㅋㅌㅍㅎ";
    size_t n=strlen(e->text), start=name_last(e->text);
    const char *p=e->text+start;
    unsigned v=utf8_next(&key),prev=*p?utf8_next(&p):0;
    int a=name_jamo(first,prev),b=name_jamo(last,v);
    int vowel=v>=0x314f && v<=0x3163;
    unsigned out[2]={v,0};
    if(a>=0 && vowel) {
        out[0]=0xac00+(a*21+v-0x314f)*28; n=start;
    } else if(prev>=0xac00 && prev<=0xd7a3) {
        unsigned tail=(prev-0xac00)%28;
        if(!tail && b>0) { out[0]=prev+b; n=start; }
        if(tail && vowel) {
            const char *t=last;
            for(unsigned i=0;i<tail;i++) utf8_next(&t);
            int lead=name_jamo(first,utf8_next(&t));
            if(lead>=0) { out[0]=prev-tail; out[1]=0xac00+(lead*21+v-0x314f)*28; n=start; }
        }
    }
    char buf[10]; int bytes=utf8_put(buf,out[0]);
    if(out[1]) bytes+=utf8_put(buf+bytes,out[1]);
    if(n+bytes<=TITLE_MAX) { memcpy(e->text+n,buf,bytes); e->text[n+bytes]=0; }
}
#endif
