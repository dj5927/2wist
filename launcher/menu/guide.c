// Shared by the game list and the paused game. Coordinates in 640x480.
#include "guide.h"
#include "gopts.h"
#include "ui_lang.h"
#include <math.h>
#include <stdlib.h>

void guide_caption(canvas *c, const char *s, int f, float size, float x, float y, int align, float max, uint32_t color) {
    role_size(f, size);
    float width = text_width(c, f, s);
    if (max > 0 && width > max*1.6f)
        role_size(f, fmaxf(12, size * max*1.6f / width - .15f));
    text(c, f, s, x*1.6f, y*1.6f, align, max*1.6f, color);
    role_size(f, 0);
}
#define cap(s, f, z, x, y, a, m, col) guide_caption(c, s, f, z, x, y, a, m, col)

static void row(canvas *c, const struct guide *g, int selected, float y, const char *label) {
    if (selected) {
        round_rect(c, 36, (y-27)*1.6f, 952, 86.4f, 13, g->sel);
        round_rect(c, 36, (y-18)*1.6f, 6.4f, 57.6f, 3, g->accent);
    }
    ring(c,81.6f,y*1.6f,13,2.6f,selected?g->accent:g->muted);
    if (selected) disc(c,81.6f,y*1.6f,7,g->accent);
    cap(label,F_LIST,18,75,y,LEFT,110,selected?g->ink:g->text);
}
static void frames(canvas *c, const struct guide *g) {
    const char *summary[] = {"모두 그리기","속도에 따라 전환","절반만 그리기"};
    for (int i=0; i<3; i++) {
        float y=221+65*i;
        int selected=g->index==i;
        row(c,g,selected,y,ui_text(gopts[g->option].word[i]));
        for (int j=0; j<10; j++) {
            float x=193+j*23;
            int skip=(i==2 || (i==1 && j>=4)) && j%2;
            if (skip) round_box(c,x*1.6f,(y-12)*1.6f,27.2f,38.4f,5,2,g->line);
            else round_rect(c,x*1.6f,(y-12)*1.6f,27.2f,38.4f,5,selected?g->accent:g->muted);
        }
        cap(ui_text(summary[i]),F_INFO,16,591,y,RIGHT,153,selected?g->ink:g->muted);
    }
    const char *drawn=ui_text("그린 화면"), *skipped=ui_text("건너뛴 화면");
    role_size(F_INFO,14);
    float a=fminf(112,text_width(c,F_INFO,drawn)/1.6f);
    float b=fminf(150,text_width(c,F_INFO,skipped)/1.6f);
    role_size(F_INFO,0);
    float x=320-(20+a+30+20+b)*.5f;
    round_rect(c,x*1.6f,650,19,20,3,g->accent);
    cap(drawn,F_INFO,14,x+20,413,LEFT,112,g->muted);
    x+=20+a+30;
    round_box(c,x*1.6f,650,19,20,3,2,g->line);
    cap(skipped,F_INFO,14,x+20,413,LEFT,150,g->muted);
}

static void sticks(canvas *c, const struct guide *g) {
    for (int i=0; i<2; i++) {
        float x=i?688:336, y=459;
        int present=g->sticks & (1u<<i);
        ring(c,x,y,108,2.5f,present?g->text:g->line);
        if (present || (!g->sticks && i==0)) {
            hline(c,x-107,x+107,y,1.5f,g->line);
            vline(c,x,y-107,y+107,1.5f,g->line);
            if (g->deadzone>0) ring(c,x,y,108*g->deadzone/100.f,3,g->accent);
            if(present) disc(c,x+g->axes[2*i]*108,y+g->axes[2*i+1]*108,9,g->accent);
            else disc(c,x+40,y-38,9,g->muted);
        } else cap(ui_text("없음"),F_LIST,16,x/1.6f,y/1.6f,CENTER,110,g->muted);
        cap(ui_text(i?"오른쪽 스틱":g->sticks?"왼쪽 스틱":"입력 예시"),F_INFO,16,x/1.6f,380,CENTER,190,g->muted);
    }
    char label[64]; snprintf(label,sizeof label,"%s  %d%%",ui_text("스틱 데드존"),g->deadzone);
    cap(label,F_LIST,15,320,414,CENTER,400,g->accent);
}
static void pad(canvas *c, const struct guide *g) {
    static const char *const names[]=GOPT_SOURCE_EN;
    static const float pos[][2]={{495,348},{539,307},{451,307},{495,266},
        {145,215},{495,215},{145,182},{495,182},{231,353},{409,353},{277,283},{363,283}};
    round_box(c,112,380,800,235,91,3,g->line);
    round_rect(c,216,419,32,116,5,g->muted);
    round_rect(c,174,461,116,32,5,g->muted);
    for(int i=0; i<12; ++i) {
        int on=g->binding==i;
        float x=pos[i][0], y=pos[i][1];
        if(i>=4 && i<=7) {
            if(on) round_rect(c,(x-40)*1.6f,(y-13)*1.6f,128,42,10,g->accent);
            else round_box(c,(x-40)*1.6f,(y-13)*1.6f,128,42,10,2,g->line);
        } else if(i<10) {
            if(on) disc(c,x*1.6f,y*1.6f,29,g->accent);
            else ring(c,x*1.6f,y*1.6f,29,2.5f,g->muted);
        } else if(on) round_rect(c,(x-36)*1.6f,(y-13)*1.6f,115,42,16,g->accent);
        cap(names[i],F_LIST,i>=10?13:16,x,y,CENTER,68,on?g->bg:g->text);
    }
    cap(g->value,F_TITLE,20,320,412,CENTER,530,g->text);
}

// Example images for the upper panel. The two views share a horizon and scale.
static uint32_t shade(uint32_t a, uint32_t b, float t) {
    unsigned r=0;
    for(int i=0;i<=16;i+=8) r|=(unsigned)lroundf(((a>>i)&255)*(1-t)+((b>>i)&255)*t)<<i;
    return r;
}
static void strip(canvas *c,int x,int y,int w,int h,uint32_t ink) {
    rect(c,x*1.6f,y*1.6f,w*1.6f,h*1.6f,ink);
}
static void hill(canvas *c,float x,float y,float w,float h,uint32_t ink) {
    const float pts[][2]={ {(x-w)*1.6f,y*1.6f}, {x*1.6f,(y-h)*1.6f}, {(x+w)*1.6f,y*1.6f} };
    polygon(c,pts,3,ink);
}
static void view_example(canvas *c,int cx,int w,int fps) {
    int left=cx-w/2,top=210;
    clip_x(c,left*1.6f,(left+w)*1.6f,0);
    for(int j=0;j<94;j++) {
        uint32_t color=j<58?shade(0x151741,0xe05a7b,j/58.f):shade(0xe05a7b,0xffc57b,(j-58)/36.f);
        strip(c,left,top+j,w,1,color);
    }
    for(int i=0;i<23;i++) {
        int x=cx-128+((i*83)%255),y=top+3+(i*47)%39;
        disc(c,x*1.6f,y*1.6f,i%4?1:1.8f,0xffe8d9);
    }
    disc(c,(cx+21)*1.6f,(top+62)*1.6f,40,0xffe5a0);
    for(int j=0;j<5;j++) strip(c,cx-5,top+63+j*5,52,1+j/3,0xff9467);
    int horizon=top+94;
    hill(c,cx-82,horizon,94,40,0x90456e);
    hill(c,cx+92,horizon,86,46,0x90456e);
    hill(c,cx-48,horizon,66,23,0x633860);
    hill(c,cx+56,horizon,71,16,0x633860);
    hill(c,cx-96,horizon,92,31,0x39294d);
    hill(c,cx+122,horizon,122,29,0x39294d);
    strip(c,left,horizon,w,50,0x1d1c38);
    for(int j=0;j<50;j++) {
        int s=4+j*2;
        strip(c,cx-s,horizon+j,s*2,1,shade(0x675070,0x2e2d50,j/49.f));
        int e=1+j/8;
        strip(c,cx-s,horizon+j,e,1,0xff9172);
        strip(c,cx+s-e,horizon+j,e,1,0xff9172);
        if(j<4 || (j>6 && j<12) || (j>17 && j<27) || j>38)
            strip(c,cx-e/2,horizon+j,e,1,0xffe3bb);
    }
    for(int sign=-1;sign<=1;sign+=2) for(int i=0;i<5;i++) {
        int h=11+i*i*3, x=cx+sign*(31+i*i*5);
        int bot=horizon+6+i*i;
        for(int j=0;j<3;j++) hill(c,x,bot-j*h*.22f,h*(.27f-.05f*j),h*.56f,0x171931);
    }
    if(fps) {
        strip(c,left+6,top+6,36,26,0x000000);
        cap("60",F_TITLE,18,left+24,top+19,CENTER,32,0xffda19);
    }
    clip_x(c,0,0,0);
}
static uint32_t texel(int x,int y) {
    // Small, original four-point star sprite.
    int dx=abs(x-6),dy=abs(y-6);
    if ((dx+1)*(dy+1)>6) return 0x25244a;
    if ((dx+1)*(dy+1)>4) return 0xf47264;
    return dx+dy<=1?0xfff7d5:0xffc568;
}
static void texture_example(canvas *c,int cx,int filter) {
    int size=143,ox=cx-71,oy=210;
    if(!filter) {
        for (int y=0;y<13;y++) for(int x=0;x<13;x++)
            strip(c,ox+11*x,oy+11*y,11,11,texel(x,y));
        return;
    }
    for(int j=0;j<size;j++) for(int i=0;i<size;i++) {
        float a=(i-5)/11.f,b=(j-5)/11.f;
        int x=floorf(a),y=floorf(b);
        uint32_t top=shade(texel(x,y),texel(x+1,y),a-x);
        uint32_t bot=shade(texel(x,y+1),texel(x+1,y+1),a-x);
        strip(c,ox+i,oy+j,1,1,shade(top,bot,b-y));
    }
}
static void compare_views(canvas *c,const struct guide *g,int kind) {
    int wide=kind==1, filter=kind==2;
    for(int i=0;i<2;i++) {
        int x=wide?(i?459:166):(i?466:174);
        int w=filter?143:wide&&i?256:192;
        int on=filter?g->index==i+1:g->index==i;
        if(filter) texture_example(c,x,i);
        else view_example(c,x,w,!wide && i);
        round_box(c,(x-w/2-5)*1.6f,205*1.6f,(w+10)*1.6f,154*1.6f,9, on?4:2,on?g->accent:g->line);
        const char *label=ui_text(gopts[g->option].word[i+filter]);
        char text[96];
        if(wide) snprintf(text,sizeof text,"%s    %s",i?"16:9":"4:3",label);
        else snprintf(text,sizeof text,"%s",label);
        cap(text,F_LIST,18,x,384,CENTER,222,on?g->accent:g->muted);
        if(on) round_rect(c,(x-21)*1.6f,403*1.6f,42*1.6f,5,2,g->accent);
    }
    if(filter && (!g->index || g->index==3)) cap(g->value,F_LIST,16,320,408,CENTER,335,g->accent);
}

// Diagrams use the same 640 x 480 coordinate system as the preview captions.
static void tile(canvas *c,int x,int y,int w,int h,int r,uint32_t col) {
    round_rect(c,x*1.6f,y*1.6f,w*1.6f,h*1.6f,r*1.6f,col);
}
static void dot(canvas *c,float x,float y,float r,uint32_t col) {
    disc(c,x*1.6f,y*1.6f,r*1.6f,col);
}
static void orbit(canvas *c,int x,int y,float r,float width,uint32_t col) {
    ring(c,x*1.6f,y*1.6f,r*1.6f,width*1.6f,col);
}
static void tip(canvas *c,int x,int y,int size,uint32_t col) {
    const float pts[][2]={{(x-size)*1.6f,(y-size)*1.6f},{(x-size)*1.6f,(y+size)*1.6f},{(x+size)*1.6f,y*1.6f}};
    polygon(c,pts,3,col);
}
static void arrow(canvas *c,int x,int y,uint32_t col) {
    tile(c,x-24,y-2,36,5,2,col);
    tip(c,x+15,y,9,col);
}
static void current(canvas *c,const struct guide *g) {
    cap(g->value && *g->value?g->value:"–",F_TITLE,22,320,388,CENTER,542,g->accent);
    tile(c,299,408,42,3,1,g->accent);
}
static void stage(canvas *c,const struct guide *g,int x,int w,int on) {
    round_box(c,(x-w/2-5)*1.6f,328,(w+10)*1.6f,246.4f,9,on?4:2,on?g->accent:g->line);
}
static void pixel_preview(canvas *c,const struct guide *g) {
    // Same subject, two slightly different quantizations. Illustrative, not a capture.
    for(int i=0;i<2;i++) {
        int x=i?464:176, on=g->index==i;
        view_example(c,x,192,0);
        for(int j=0;j<8;j++) {
            uint32_t col=shade(0x642e72,0xffcb82,j/7.f);
            if(!i) col&=0xf8fcf8;
            strip(c,x-96+j*24,338,24,16,col);
        }
        stage(c,g,x,192,on);
        cap(ui_text(gopts[g->option].word[i]),F_TITLE,18,x,380,CENTER,242,on?g->accent:g->muted);
        cap(ui_text(i?"기존 색상 처리":"빠름, 색이 아주 조금 달라짐"),F_INFO,15,x,407,CENTER,265,on?g->text:g->muted);
    }
}
static void fields(canvas *c,const struct guide *g) {
    for(int i=0;i<2;i++) {
        int x=i?464:176;
        int mode=i?(g->index>=6?g->index-4:g->index):1;
        strip(c,x-96,210,192,144,0x191d3b);
        for(int j=-2;j<=2;j++) strip(c,x-81,281+j*20,162,1,0x303252);
        for(int j=-47;j<=47;j++) {
            int y=282+j, dy=mode==3?(j/3)*3:j;
            int dx=(int)sqrtf(48*48-dy*dy);
            int shift=(mode==1 || mode==2)?((y/3)%2?9:-9):0;
            uint32_t col=shade(0xffde87,0xed4467,(j+48)/96.f);
            if(mode==4) strip(c,x-dx-8,y,2*dx+16,1,shade(0x191d3b,col,.48f));
            strip(c,x-dx+shift,y,2*dx,1,col);
        }
        stage(c,g,x,192,i);
        cap(i?g->value:ui_text("원본"),F_LIST,18,x,385,CENTER,242,i?g->accent:g->muted);
    }
    arrow(c,320,282,g->muted);
}
static void blending(canvas *c,const struct guide *g) {
    // Draw overlap independently of the selected accuracy. Higher accuracy
    // changes the cost and correctness of a blend, not its opacity.
    uint32_t colors[]={0xff5777,0x49cce4,0xffcc65};
    for(int j=-72;j<=72;j++) {
        int start=-90, prev=0;
        for(int i=-90;i<=90;i++) {
            int mask=0;
            for(int k=0;k<3;k++) {
                int dx=i-(k-1)*35,dy=j-(k==1?-26:23);
                if(dx*dx+dy*dy<44*44) mask|=1<<k;
            }
            if(mask!=prev) {
                if(prev) {
                    uint32_t col=0; int n=0;
                    for(int k=0;k<3;k++) if(prev&(1<<k)) col=shade(col,colors[k],1.f/++n);
                    strip(c,320+start,263+j,i-start,1,col);
                }
                start=i; prev=mask;
            }
        }
    }
    for(int j=0;j<6;j++) tile(c,191+44*j,351,38,8,4,j<=g->index?g->accent:g->line);
    current(c,g);
}
static void fast(canvas *c,const struct guide *g) {
    int enabled=g->action!=GUIDE_FF || g->index;
    int speed=g->action==GUIDE_FF?2:g->index?g->index:4;
    for(int i=0;i<2;i++) {
        int y=244+80*i, end=i && enabled?285+speed*60:285;
        uint32_t col=i?g->accent:g->muted;
        cap(i?g->value:ui_text("일반 속도"),F_LIST,18,47,y,LEFT,153,col);
        tile(c,222,y-3,351,6,3,g->line);
        tile(c,222,y-3,end-222,6,3,col);
        dot(c,222,y,6,col);
        tip(c,end,y,16,col);
        if(i && enabled) tip(c,end+24,y,16,col);
    }
    cap(ui_text("효과 예시"),F_INFO,16,320,395,CENTER,460,g->muted);
}
static void cycles(canvas *c,const struct guide *g,int rate) {
    int amount=rate?atoi(gopts[g->option].val[g->index]):0;
    for(int i=0;i<2;i++) {
        uint32_t col=i?g->accent:g->muted;
        int y=239+i*85;
        cap(i?g->value:rate?"100%":ui_text(gopts[g->option].word[0]),F_LIST,18,50,y,LEFT,117,col);
        int n=rate?(i?amount:100)*20/100:16;
        for(int j=0;j<n;j++) {
            int x=185+j*(rate?7:26);
            if(rate) tile(c,x,y-(j%5?12:21),4,j%5?24:42,2,col);
            else if(i && j%4>=4-g->index)
                round_box(c,x*1.6f,(y-17)*1.6f,32,54,6,2,g->line);
            else tile(c,x,y-17,20,34,4,col);
        }
        if(rate) tile(c,185,y+26,417,2,1,g->line);
    }
    cap(ui_text("효과 예시"),F_INFO,16,320,395,CENTER,440,g->muted);
}
static void game_speed(canvas *c,const struct guide *g) {
    // The way a heavy game gets in the same time, without and with it. Illustrative.
    for(int i=0;i<2;i++) {
        uint32_t col=(g->index==0)==i?g->accent:g->muted;
        int y=239+i*85;
        cap(ui_text(gopts[g->option].word[!i]),F_LIST,18,50,y,LEFT,117,col);
        for(int j=0;j<(i?54:33);j++) tile(c,185+j*7,y-(j%5?12:21),4,j%5?24:42,2,col);
        tile(c,185,y+26,417,2,1,g->line);
    }
    cap(ui_text("효과 예시"),F_INFO,16,320,395,CENTER,440,g->muted);
}
static void slash(canvas *c,int x,int y,int dx,int dy,uint32_t col) {
    const float p[][3]={{(x-dx)*1.6f,(y+dy)*1.6f,7},{(x+dx)*1.6f,(y-dy)*1.6f,7}};
    stroke(c,p,2,0,col);
}
static void media_disc(canvas *c,const struct guide *g,int x,int y) {
    dot(c,x,y,44,shade(g->muted,g->bg,.28f));
    orbit(c,x,y,38,1,g->bg);
    orbit(c,x,y,20,2,g->bg);
    dot(c,x,y,12,g->bg);
    for(int i=0;i<3;i++) dot(c,x-24+i*5,y-16-i*4,2,g->bg);
}
static void file_icon(canvas *c,const struct guide *g,int x,int y) {
    tile(c,x-34,y-44,68,88,8,g->muted);
    for(int i=0;i<4;i++) tile(c,x-22,y-24+14*i,i==3?27:44,5,2,g->bg);
}
static void launch_path(canvas *c,const struct guide *g,int boot) {
    int y=280;
    if(boot) media_disc(c,g,122,y);
    else file_icon(c,g,122,y);
    arrow(c,220,y,g->muted);
    int pass=g->index==1;
    if(boot) {
        tile(c,261,y-35,118,70,10,pass?g->sel:shade(g->bg,g->muted,.14f));
        cap("BIOS",F_TITLE,22,320,y,CENTER,100,pass?g->ink:g->muted);
    } else {
        tile(c,265,y-27,110,54,27,pass?g->accent:g->line);
        dot(c,pass?348:292,y,20,g->bg);
    }
    if(!pass && boot)
        slash(c,320,y,52,35,g->accent);
    arrow(c,420,y,pass||boot?g->accent:g->line);
    orbit(c,518,y,44,3,g->text);
    tip(c,523,y,19,g->text);
    current(c,g);
}
static void cross_pad(canvas *c,int x,int y,uint32_t col,uint32_t bg) {
    tile(c,x-18,y-54,36,108,6,col);
    tile(c,x-54,y-18,108,36,6,col);
    dot(c,x,y,9,bg);
}
static void axis(canvas *c,const struct guide *g,int x,int y,float dx,float dy,int radius) {
    orbit(c,x,y,radius,2,g->muted);
    strip(c,x-radius+1,y-1,2*radius-2,2,g->line);
    strip(c,x-1,y-radius+1,2,2*radius-2,g->line);
    dot(c,x+dx*radius,y+dy*radius,10,g->accent);
}
static void controls(canvas *c,const struct guide *g,int abxy) {
    int y=281;
    if(abxy) {
        const char *keys[]={"X","B","Y","A"};
        for(int i=0;i<4;i++) {
            int x=186+(i==2?-46:i==3?46:0), cy=y+(i==0?-46:i==1?46:0);
            dot(c,x,cy,20,g->sel);
            orbit(c,x,cy,20,1.5f,g->accent);
            cap(keys[i],F_TITLE,18,x,cy,CENTER,34,g->ink);
        }
        if(g->index) {
            tile(c,278,y-54,84,35,8,g->sel);
            cap(g->index==1?"L2":"R2",F_LIST,17,320,y-36,CENTER,78,g->ink);
        }
    } else cross_pad(c,186,y,g->text,g->bg);
    int active=!abxy || g->index;
    arrow(c,320,y,active?g->accent:g->line);
    if(!abxy && g->index==2) {
        strip(c,307,y+20,36,5,g->accent);
        const float left[][2]={{473.6f,486.4f},{502.4f,472},{502.4f,500.8f}};
        polygon(c,left,3,g->accent);
    }
    if(!abxy && !g->index) cross_pad(c,454,y,g->accent,g->bg);
    else {
        uint32_t col=active?g->accent:g->line;
        orbit(c,454,y,60,3,col);
        dot(c,454,y,34,active?g->sel:g->bg);
        cap(abxy || g->index==1?"R":"L",F_TITLE,25,454,y,CENTER,52,active?g->ink:g->muted);
        for(int i=-1;i<=1;i+=2) {
            dot(c,454+49*i,y,4,col);
            dot(c,454,y+49*i,4,col);
        }
        if(!active) slash(c,454,y,45,45,g->muted);
    }
    current(c,g);
}
static void sensitivity(canvas *c,const struct guide *g) {
    int value=atoi(gopts[g->option].val[g->index]);
    axis(c,g,184,265,.5f,0,61);
    axis(c,g,456,265,.005f*value,0,61);
    arrow(c,320,265,g->accent);
    cap(ui_text("입력 예시"),F_INFO,16,184,350,CENTER,228,g->muted);
    cap(ui_text("게임 입력"),F_INFO,16,456,350,CENTER,228,g->text);
    current(c,g);
}
static void level(canvas *c,const struct guide *g,int bright) {
    int pct=g->amount;
    if(bright) {
        dot(c,320,258,30,pct<0?g->muted:shade(g->bg,0xffba57,pct*.01f));
        orbit(c,320,258,31,2,g->text);
        for(int i=0;i<12;i++) for(int j=41;j<=51;j++)
            dot(c,320+j*cosf(i*.523599f),258+j*sinf(i*.523599f),2.5f,g->text);
    } else {
        tile(c,267,240,32,38,5,g->text);
        const float cone[][2]={{461,385},{511,346},{511,480},{461,443}};
        polygon(c,cone,4,g->text);
        for(int i=0;i<3;i++) for(int j=-32;j<=32;j++) {
            float a=j*.025f;
            dot(c,310+(30+15*i)*cosf(a),258+(30+15*i)*sinf(a),2.4f,pct>33*i?g->accent:g->line);
        }
    }
    tile(c,94,340,452,9,4,g->line);
    if(pct>=0 && pct<=100) {
        int fill=452*pct/100;
        if(fill>0) tile(c,94,340,fill,9,4,g->accent);
        dot(c,94+fill,344,10,g->accent);
    }
    current(c,g);
}
static void screen_off(canvas *c,const struct guide *g) {
    int off=g->index>0;                                                  // the same two panels before and after: lit, then dark while the game goes on
    for(int i=0;i<2;i++) {
        int x=i?398:112, dark=i && off;
        tile(c,x,188,130,182,10,shade(g->bg,g->muted,.32f));
        for(int j=0;j<2;j++) {
            int y=195+j*89;
            tile(c,x+9,y,112,79,4,dark?0x070812:0x484578);
            if(dark) continue;
            if(!j) { dot(c,x+82,y+31,14,0xffc376); hill(c,x+45,y+78,36,46,0xa86a92); hill(c,x+81,y+78,40,26,0x895983); }
            else for(int a=0;a<3;a++) tile(c,x+23,y+15+19*a,84,9,3,a?0x928ebe:0xffb690);
        }
    }
    arrow(c,320,280,off?g->text:g->muted);
    current(c,g);
}
static void memory(canvas *c,const struct guide *g) {
    for(int i=0;i<2;i++) {                                               // measured in a 3D fight: 491 and 445 MB of the whole device (t59); automatic is one of the two
        int y=238+72*i, on=g->index==i+1, any=!g->index; uint32_t col=on?g->accent:any?g->text:g->muted;
        cap(ui_text(gopts[g->option].word[i+1]),F_LIST,18,47,y,LEFT,150,col);
        for(int n=0;n<12;n++) tile(c,212+n*31,y-15,27,30,4,n<(i?9:10)?col:g->line);
    }
    cap(ui_text("게임을 다시 켤 때 적용"),F_INFO,16,320,349,CENTER,540,g->muted);
    current(c,g);
}
static void device_preview(canvas *c,const struct guide *g) {
    switch(g->action) {
    case GUIDE_CAL:
        for(int s=0;s<2;s++) {
            int x=s?450:190;
            axis(c,g,x,273,g->axes[2*s],g->axes[2*s+1],62);
            for(int i=0;i<32;i++) dot(c,x+77*cosf(i*.18f),273+77*sinf(i*.18f),2,g->accent);
            tip(c,x+9,196,7,g->accent);
            cap(ui_text(s?"오른쪽 스틱":"왼쪽 스틱"),F_INFO,16,x,376,CENTER,150,g->muted);
        }
        break;
    case GUIDE_SLEEP:
        for(int i=0;i<2;i++) {
            int x=i?398:112;
            tile(c,x,188,130,182,10,shade(g->bg,g->muted,.32f));
            for(int j=0;j<2;j++) {
                int y=195+j*89;
                tile(c,x+9,y,112,79,4,!i && j?0x070812:0x484578);
                if(!j) {
                    dot(c,x+82,y+31,14,0xffc376);
                    hill(c,x+45,y+78,36,46,0xa86a92);
                    hill(c,x+81,y+78,40,26,0x895983);
                } else if(i) for(int a=0;a<3;a++) tile(c,x+23,y+15+19*a,84,9,3,a?0x928ebe:0xffb690);
            }
        }
        dot(c,177,323,7,g->accent);
        orbit(c,177,323,16,2,g->accent);
        orbit(c,177,323,25,1,g->accent);
        arrow(c,320,280,g->text);
        break;
    case GUIDE_FF: fast(c,g); return;
    default: level(c,g,g->action==GUIDE_BRIGHT); return;
    }
    current(c,g);
}
static void library_preview(canvas *c,const struct guide *g) {
    if(g->action==GUIDE_GAME) {
        for(int i=0;i<GOPT_CATS;i++) {
            int x=104+i*144;
            tile(c,x-61,218,122,118,14,shade(g->bg,g->muted,.12f));
            if(i==CAT_COMMON) for(int j=-1;j<=1;j++) {
                tile(c,x-34,275+20*j,68,4,2,g->muted);
                dot(c,x+(j?-11:15),277+20*j,7,g->accent);
            }
            if(i==CAT_GRAPHICS) {
                tile(c,x-41,248,82,58,6,0x474677);
                dot(c,x+18,265,10,0xffc875);
                hill(c,x-12,304,26,40,0xda7790);
                hill(c,x+14,304,25,24,0x99638b);
            }
            if(i==CAT_CONTROLS) {
                tile(c,x-46,254,92,46,20,g->muted);
                tile(c,x-32,273,26,8,2,g->bg);
                tile(c,x-23,264,8,26,2,g->bg);
                dot(c,x+14,282,5,g->bg);
                dot(c,x+27,272,5,g->bg);
            }
            if(i==CAT_SYSTEM) {
                for(int j=-2;j<=2;j++) {
                    strip(c,x-35,275+j*10,70,4,g->muted);
                    strip(c,x-2+j*10,242,4,70,g->muted);
                }
                tile(c,x-28,249,56,56,6,g->text);
                tile(c,x-21,256,42,42,4,g->bg);
                cap("EE",F_TITLE,17,x,277,CENTER,39,g->text);
            }
            cap(ui_text(gopt_cats[i]),F_LIST,17,x,360,CENTER,134,g->text);
        }
        return;
    }
    if(g->action==GUIDE_TITLES) {
        if(g->index) file_icon(c,g,116,280);
        else media_disc(c,g,116,280);
        arrow(c,211,280,g->accent);
        for(int i=-1;i<=1;i++) {
            tile(c,260,257+i*56,328,46,8,i?shade(g->bg,g->muted,.1f):g->sel);
            if(i) tile(c,279,277+i*56,i>0?126:183,6,3,g->line);
            else cap(g->title,F_LIST,18,279,280,LEFT,290,g->ink);
        }
    } else if(g->action==GUIDE_SKIP || g->action==GUIDE_HALF) {
        for(int j=0;j<2;j++) {
            int y=208+j*87;
            for(int i=0;i<8;i++) {
                int x=69+i*64;
                int omit=j && i%2 && (g->amount==2 || (g->amount==1 && i>=4));
                if(omit) round_box(c,x*1.6f,y*1.6f,85,65,7,2,g->line);
                else {
                    tile(c,x,y,53,41,5,shade(g->bg,g->muted,.19f));
                    dot(c,x+9+5*i,y+26-13*sinf(i*.4488f),7,j?g->accent:g->muted);
                }
            }
        }
        cap(ui_text(g->amount==2?"절반만 그리기":g->amount?"속도에 따라 전환":"모두 그리기"),F_INFO,16,320,358,CENTER,480,g->muted);
    } else {
        uint32_t cloud=g->muted;
        dot(c,148,287,29,cloud); dot(c,183,265,39,cloud); dot(c,219,289,27,cloud);
        tile(c,147,281,73,35,6,cloud);
        strip(c,179,260,9,28,g->bg);
        const float down[][2]={{267,453},{320,453},{294,480}};
        polygon(c,down,3,g->bg);
        arrow(c,320,279,g->index?g->accent:g->line);
        if(!g->index) slash(c,320,279,16,22,g->muted);
        tile(c,399,202,116,151,6,0x514c84);
        strip(c,407,202,3,151,0x28234d);
        dot(c,471,259,24,0xffcc76);
        hill(c,442,314,31,67,0xed8291);
        hill(c,481,314,34,50,0xb45a81);
        strip(c,411,314,104,37,0x32264c);
        tile(c,423,329,68,5,2,0xfcd3ae);
    }
    current(c,g);
}
// Advanced options. Examples illustrate the effect, independent of game assets.
static void chip(canvas *c,const struct guide *g,int x,int y,const char *label,int active) {
    uint32_t color=active?g->accent:g->muted;
    for(int i=-2;i<=2;i++) {
        strip(c,x-52,y-2+i*14,104,4,color);
        strip(c,x-2+i*14,y-52,4,104,color);
    }
    tile(c,x-43,y-43,86,86,9,color);
    tile(c,x-37,y-37,74,74,6,g->bg);
    cap(label,F_TITLE,19,x,y,CENTER,67,g->text);
}
static void advanced_home(canvas *c,const struct guide *g) {
    chip(c,g,320,277,"CPU",1);
    tile(c,97,233,126,86,9,g->muted);
    tile(c,104,240,112,72,4,0x414677);
    dot(c,184,263,14,0xffc875);
    hill(c,143,311,38,52,0xda7790);
    hill(c,184,311,30,29,0x99638b);
    strip(c,223,274,44,5,g->muted);
    strip(c,372,274,60,5,g->muted);
    tile(c,428,251,105,52,19,g->muted);
    tile(c,443,273,28,8,2,g->bg);
    tile(c,453,263,8,28,2,g->bg);
    dot(c,497,282,5,g->bg); dot(c,511,271,5,g->bg);
    current(c,g);
}
static void advanced_image(canvas *c,const struct guide *g,const char *k,int idx) {
    int scale=!strcmp(k,"upscale"),dither=!strcmp(k,"dithering"),fxaa=!strcmp(k,"fxaa");
    int aniso=!strcmp(k,"anisotropic_filtering");
    for(int i=0;i<2;i++) {
        int x=i?464:176;
        int level=i?idx:0;
        if (dither) level=i?(idx==1?0:idx==2?3:1):0;
        if (!scale && !fxaa && !dither && !aniso) level=i && idx!=1;
        if(scale || fxaa) {
            int step=scale?16/(level+1):level?1:12;
            strip(c,x-96,210,192,144,0x222244);
            dot(c,x+38,251,22,0xffcf80);
            for(int j=0;j<192;j++) {
                int d=abs((j/step)*step-81);
                int h=12+(int)((106-d)*.96);
                strip(c,x-96+j,354-h,1,h,shade(0x703971,0xed7993,h/120.f));
                if(fxaa && level) strip(c,x-96+j,353-h,1,1,0x814f75);
            }
        } else if(dither) {
            for(int j=0;j<192;j++) {
                int band=j/32;
                uint32_t col=shade(0x242357,0xff9881,band/6.f);
                strip(c,x-96+j,210,1,144,col);
                if(level) for(int y=0;y<144;y+=level) {
                    int rank=((j/level)*5+(y/level)*3)%8;
                    if(rank*4<j%32) strip(c,x-96+j,210+y,1,level,shade(0x242357,0xff9881,(band+1)/6.f));
                }
            }
        } else {
            strip(c,x-96,210,192,144,0x23244a);
            dot(c,x,234,15,0xffb97e);
            for(int j=0;j<100;j++) {
                int cell=5+j/5, h=(int)(255.f/(j+15));
                float contrast=aniso?fminf(1,.09f+j*.009f+level*.19f):level?.23f+.0077f*j:j<50?.22f:1;
                for(int u=-96;u<96;) {
                    int tile_x=(u+120*cell)/cell;
                    int w=(tile_x-119)*cell-u;
                    int len=w<96-u?w:96-u;
                    strip(c,x+u,254+j,len,1,shade(0x635380,((tile_x+h)&1)?0xf39891:0x232441,contrast));
                    u+=len;
                }
            }
        }
        stage(c,g,x,192,i);
        cap(i?g->value:scale?"1x":ui_text("꺼짐"),F_LIST,18,x,385,CENTER,240,i?g->accent:g->muted);
    }
    arrow(c,320,282,g->muted);
}
static void advanced(canvas *c,const struct guide *g) {
    const char *k=gopts[g->option].key+7;
    int idx=g->index<0?0:g->index;
    int sw=!strcmp(k,"sw_threads"),vu=!strcmp(k,"vu1_thread"),instant=!strcmp(k,"instant_vu1");
    if(!strcmp(k,"show_fps")) { compare_views(c,g,0); return; }
    if(!strcmp(k,"no_interlacing_patches")) {
        struct guide sample=*g; sample.index=idx?0:1; fields(c,&sample); return;
    }
    if(!strcmp(k,"aspect_ratio")) {
        int wide=idx==2;
        for(int i=0;i<2;i++) {
            int x=i?462:178;
            view_example(c,x,192,0);
            if(i) {
                if(wide) { strip(c,x-96,210,192,18,0x080810); strip(c,x-96,336,192,18,0x080810); }
                if(idx==3) for(int sign=-1;sign<=1;sign+=2) {
                    int a=x+sign*73;
                    strip(c,a-10,280,21,4,0xffffff);
                    const float pts[][2]={ {(a+13*sign)*1.6f,451},{(a+3*sign)*1.6f,438},{(a+3*sign)*1.6f,464} };
                    polygon(c,pts,3,0xffffff);
                }
            }
            stage(c,g,x,192,i);
            cap(i?g->value:"4:3",F_LIST,18,x,384,CENTER,235,i?g->accent:g->muted);
        }
        arrow(c,320,282,g->muted);
        return;
    } else if(!strcmp(k,"mipmapping")) {
        for(int i=0;i<3;i++) {
            int x=158+162*i, size=idx?112>>i:112;
            tile(c,x-size/2,280-size/2,size,size,4,0x323769);
            dot(c,x+size*.19f,280-size*.17f,size*.13f,0xffbf79);
            hill(c,x,280+size*.44f,size*.46f,size*.59f,0xde7589);
            if(i<2) arrow(c,x+81,280,g->muted);
        }
    } else if(!strcmp(k,"renderer")) {
        chip(c,g,188,278,"GPU",!idx); chip(c,g,452,278,"CPU",idx);
        cap("OpenGL",F_LIST,17,188,352,CENTER,230,!idx?g->accent:g->muted);
        cap(ui_text("소프트웨어"),F_LIST,17,452,352,CENTER,230,idx?g->accent:g->muted);
    } else if(!strcmp(k,"bios")) {
        file_icon(c,g,174,279);
        arrow(c,320,279,g->accent);
        chip(c,g,466,279,"BIOS",1);
    } else if(!strcmp(k,"hw_download_mode")) {
        chip(c,g,175,280,"GPU",1);
        chip(c,g,465,280,"EE",idx!=3);
        arrow(c,320,280,idx==0?g->accent:g->muted);
        if(idx==1||idx==3) slash(c,320,280,15,22,g->accent);
        if(idx==2) for(int j=0;j<5;j++) dot(c,274+j*22,257,3,g->accent);
        if(idx==3) slash(c,465,280,46,46,g->accent);
    } else if(!strcmp(k,"multitap")) {
        for(int i=0;i<2;i++) {
            int x=189+262*i, all=idx&(i+1);
            tile(c,x-45,204,90,44,9,all?g->sel:g->line);
            cap(i?"2":"1",F_TITLE,20,x,226,CENTER,72,all?g->ink:g->text);
            strip(c,x-2,248,4,38,g->muted);
            if(all) strip(c,x-84,282,168,4,g->muted);
            for(int j=0;j<(all?4:1);j++) {
                int a=x+(all?56*j-84:0);
                strip(c,a-2,285,4,29,g->muted);
                tile(c,a-22,308,44,26,9,all?g->accent:g->muted);
                strip(c,a-15,319,11,3,g->bg); strip(c,a-11,315,3,11,g->bg);
                dot(c,a+10,320,3,g->bg);
            }
        }
    } else if(sw || vu || instant || !strcmp(k,"iop_thread")) {
        chip(c,g,148,278,sw?"GS":vu||instant?"VU1":"IOP",1);
        arrow(c,250,278,g->muted);
        int count=sw?idx+1:instant?1:idx==2?1:2;
        for(int j=0;j<count;j++) {
            int y=278+(2*j-count+1)*16;
            for(int n=0;n<7;n++) {
                int idle=instant && !idx && n>=2 && n<5;
                uint32_t col=idle?g->line:(!sw && !instant && !idx && j)?g->muted:(n+j)%2?shade(g->bg,g->accent,.62f):g->accent;
                tile(c,310+n*36,y-10,31,20,4,col);
            }
        }
    } else { advanced_image(c,g,k,idx); return; }
    current(c,g);
}

void guide_draw(canvas *c, const struct guide *g) {
    const char *k=g->option>=0?gopts[g->option].key:"", *hint=g->hint;
    int half=!strcmp(k,"armsx2_half_drawing") && g->index>=0 && g->index<3;
    if (half) {
        const char *effects[]={"모든 프레임을 그려 움직임을 부드럽게 보여 줍니다.",
            "속도가 떨어질 때만 한 프레임씩 건너뛰어 부하를 줄입니다.",
            "두 프레임 중 하나만 그려 움직임이 덜 부드러울 수 있습니다."};
        hint=ui_text(effects[g->index]);
    }
    if (!strcmp(k,"twist_ram") && g->index>=0 && g->index<3) {
        const char *effects[]={"램이 1GB인 기기는 절약, 더 많으면 보통","속도를 위해 램을 넉넉히 씀","램을 덜 쓰고 조금 느려질 수 있음"};
        hint=ui_text(effects[g->index]);
    }
    cap(g->section,F_LIST,16,32,70,LEFT,182,g->accent);
    if(g->action!=GUIDE_TITLES) cap(g->title,F_LIST,16,608,70,RIGHT,386,g->muted);
    cap(g->name,F_TITLE,33,31,113,LEFT,576,g->text);
    if(hint && *hint) cap(hint,F_INFO,18,32,155,LEFT,580,g->muted);
    else if(!strcmp(k,"armsx2_texture_filtering")) cap(ui_text("효과 예시"),F_INFO,18,32,155,LEFT,580,g->muted);
    if (half) frames(c,g);
    else if (g->action==GUIDE_ADVANCED) advanced_home(c,g);
    else if (g->option>=0 && (gopts[g->option].flags & GOPT_ADVANCED)) advanced(c,g);
    else if (g->action>=GUIDE_TITLES) library_preview(c,g);
    else if (g->action!=GUIDE_OPTION) device_preview(c,g);
    else if (g->index<0 && g->binding<0) current(c,g);
    else if (!strcmp(k,"armsx2_pixel_method")) pixel_preview(c,g);
    else if (!strcmp(k,"twist_deadzone")) sticks(c,g);
    else if (!strcmp(k,"twist_rsens")) sensitivity(c,g);
    else if (g->binding>=0) pad(c,g);
    else if (!strcmp(k,"twist_fps")) compare_views(c,g,0);
    else if (!strcmp(k,"armsx2_widescreen_patches")) compare_views(c,g,1);
    else if (!strcmp(k,"armsx2_texture_filtering")) compare_views(c,g,2);
    else if (!strcmp(k,"armsx2_deinterlacing")) fields(c,g);
    else if (!strcmp(k,"armsx2_blending_accuracy")) blending(c,g);
    else if (!strcmp(k,"twist_ffspeed")) fast(c,g);
    else if (!strcmp(k,"twist_screenoff")) screen_off(c,g);
    else if (!strcmp(k,"armsx2_ee_cycle_rate")) cycles(c,g,1);
    else if (!strcmp(k,"armsx2_ee_cycle_skip")) cycles(c,g,0);
    else if (!strcmp(k,"armsx2_game_speed")) game_speed(c,g);
    else if (!strcmp(k,"armsx2_fast_boot")) launch_path(c,g,1);
    else if (!strcmp(k,"armsx2_cheats")) launch_path(c,g,0);
    else if (!strcmp(k,"twist_ram")) memory(c,g);
    else if (!strcmp(k,"twist_dpad")) controls(c,g,0);
    else if (!strcmp(k,"twist_abxy")) controls(c,g,1);
    else current(c,g);
    cap(ui_text("적용 대상"),F_INFO,15,29,457,LEFT,94,g->muted);
    cap(ui_text(g->device?"기기 설정":g->shared?"전체 설정":"이 게임만"),F_LIST,15,134,457,LEFT,160,g->text);
    if(g->reference) {
        const char *s=g->shared || (g->option>=0 && (gopts[g->option].flags & GOPT_GAME_ONLY))?"기본값":"전체 설정";
        char line[196]; snprintf(line,sizeof line,"%s   %s",ui_text(s),g->reference);
        cap(line,F_INFO,15,610,457,RIGHT,298,g->muted);
    }
}
