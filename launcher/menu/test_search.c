// Host: cc -ffunction-sections -fdata-sections -Wl,--gc-sections test_search.c search.c data.c draw.c -lm -o test_search
#include "menu_i.h"
#include "search.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void enter(struct keyboard *kb, const char *p) {
    while (*p) {
        char key[5];
        key[utf8_put(key,utf8_next(&p))]=0;
        int hits=0;
        for (int y=0;y<kb->rows;y++) for (int x=0;x<kb->width[y];x++) {
            if (!strcmp(kb->key[y][x],key)) { kb->x=x; kb->y=y; ++hits; }
        }
        assert(hits==1);
        keyboard_edit(kb,0);
    }
}
static void check(int lang, const char *title, const char *query) {
    struct keyboard kb={0};
    keyboard_layout(&kb,lang);
    char *index=search_index(&title,1);
    enter(&kb,query);
    assert(!strcmp(kb.display,query));
    if (!index || !strstr(index,kb.folded)) {
        fprintf(stderr,"Failed %s, %s -> %s\n",title,query,kb.folded);
        abort();
    }
    free(index);
}
int main(void) {
    int total=0;
    for (int lang=0;lang<LANGUAGES;++lang) {
        struct keyboard kb={0};
        keyboard_layout(&kb,lang);
        assert(kb.rows>=4 && kb.rows<=KB_ROWS);
        if (lang==ENGLISH) assert(kb.cols==9 && kb.rows==4);
        if (lang!=RUSSIAN && lang!=ZH_HANT) enter(&kb,"ABCDEFGHIJKLMNOPQRSTUVWXYZ");
        enter(&kb,"0123456789");
        while (kb.length) keyboard_edit(&kb,1);
        for (int r=0;r<kb.rows;r++) {
            assert(kb.width[r]>0 && kb.width[r]<=KB_COLS);
            for (int j=0;j<kb.width[r];j++) {
                kb.y=r; kb.x=j;
                const char *key=kb.key[r][j];
                if (lang==ENGLISH) assert(strlen(key)==1);
                enter(&kb,key);
                assert(*kb.folded && kb.length==1);
                keyboard_edit(&kb,1);
                assert(!*kb.folded && !*kb.display && !kb.length);
                keyboard_move(&kb,1,0);
                assert(kb.x==(j+1)%kb.width[r]);
                keyboard_move(&kb,-1,0);
                assert(kb.x==j);
                keyboard_move(&kb,0,1);
                assert(kb.y==(r+1)%kb.rows && kb.x>=0 && kb.x<kb.width[kb.y]);
                total++;
            }
        }
    }
    check(ENGLISH,"Starfall ５ (USA)","STARFALL5");
    check(KOREAN,"별밤 태그 토너먼트","ㅂㅂㅌㄱ");
    check(GERMAN,"Straße der Könige","STRAßEDERKÖ");
    check(ENGLISH,"Straße der Könige","STRASSEDERKOE");
    check(SPANISH,"El niño y el pingüino","NIÑO");
    check(ENGLISH,"El niño","NINO");
    check(FINNISH,"Yö ja jää","YÖJAJÄÄ");
    check(ITALIAN,"Città di luce","CITTÀ");
    check(BRAZILIAN,"Ação e emoção","AÇÃO");
    check(RUSSIAN,"Чёрный лёд","ЧЁРНЫЙЛЕД");
    check(ZH_CN,"星夜 5","XINGYE5");
    check(ZH_CN,"中國山水畫","ZGSSH");
    check(ZH_CN,"女神","NVSHEN");
    check(ZH_HANT,"星夜","ㄒㄧㄥㄧㄝ");
    check(ZH_HANT,"山水","ㄕㄕ");
    struct keyboard kb={0};
    keyboard_layout(&kb,KOREAN); enter(&kb,"ㅊㄱ");
    keyboard_layout(&kb,RUSSIAN); enter(&kb,"Я");
    keyboard_layout(&kb,ENGLISH); enter(&kb,"5");
    assert(!strcmp(kb.display,"ㅊㄱЯ5"));
    keyboard_edit(&kb,1); keyboard_edit(&kb,1);
    assert(!strcmp(kb.folded,"ㅊㄱ"));
    keyboard_layout(&kb,ZH_HANT);
    for (int i=0;i<64;i++) keyboard_edit(&kb,0);
    assert(kb.length==QUERY_LIMIT);
    for (int i=0;i<64;i++) keyboard_edit(&kb,1);
    assert(!kb.length && !*kb.folded);
    const char *names[]={"AB","CD","CD",NULL,"星夜","별밤"};
    char *index=search_index(names,6);
    assert(index && !strstr(index,"BC") && strstr(index,"XY") && strstr(index,"ㅂㅂ"));
    free(index);
    printf("%d keys and %d languages passed\n",total,LANGUAGES);
}
