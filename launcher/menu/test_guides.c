// cc test_guides.c guide.c ui_lang.c draw.c -lm -o test_guides
// Pass the directory with the installed menu fonts as argv[1].
#include "guide.h"
#include "ui_lang.h"
#include "gopts.h"
#include <stdlib.h>
#include <assert.h>

static uint32_t px[640*480];
static void check(canvas *c,struct guide *g) {
    clear(c,g->bg);
    guide_draw(c,g);
    // A fallback caption alone should never pass as an illustrated setting.
    int ink=0;
    for(int y=200;y<350;y++) for(int x=0;x<640;x++) ink+=px[640*y+x]!=g->bg;
    assert(ink>200);
}
int main(int argc,char **argv) {
    assert(argc==2);
    const char *dirs[]={argv[1]};
    assert(fonts_open(dirs,1));
    canvas c;
    canvas_init(&c,px,640,480);
    int n=0;
    for(int lang=0;lang<LANGUAGES;lang++) {
        ui_select_language(lang,"");
        struct guide g={.text=0xffffff,.muted=0x999999,.line=0x444444,.sel=0x353135,.ink=0xffffff,
            .accent=0xff4658,.title="2wist",.section=ui_text("공통"),.sticks=1,.binding=-1};
        for(int i=0;i<GOPTS;i++) {
            const struct gopt *o=&gopts[i];
            g.option=i; g.section=ui_text(gopt_cats[gopt_cat(i)]);
            g.name=ui_text(o->name); g.hint=ui_text(o->hint);
            for(int j=0;j<GOPT_VALUES && o->val[j];j++) {
                g.index=j; g.value=ui_text(o->word[j]); g.binding=gopt_sub(i)==SUB_BUTTONS?j:-1;
                g.deadzone=!strcmp(o->key,"twist_deadzone")?atoi(o->val[j]):0;
                check(&c,&g); n++;
            }
        }
        g.option=-1; g.binding=-1; g.name="2wist"; g.hint=NULL;
        for(int a=GUIDE_VOLUME;a<=GUIDE_HALF;a++) for(int j=0;j<2;j++) {
            g.action=a; g.amount=a==GUIDE_BRIGHT || a==GUIDE_VOLUME?j*100:j;
            g.index=j; g.value=ui_text(j?"켜짐":"꺼짐");
            check(&c,&g); n++;
        }
    }
    printf("%d illustrated settings and values rendered across %d languages\n",n,LANGUAGES);
    return 0;
}
