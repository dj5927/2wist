// PC: draws the lower panel of a running game into raw RGB files.   dash_preview <fonts> <out prefix> <w> <h>
#include "dash.h"
#include "ui_lang.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int main(int n, char **a) {
    int p_fps = n > 5 ? atoi(a[5]) : 0;                                  // 1 = a game of 30 pictures
    int w = atoi(a[3]), h = atoi(a[4]); uint32_t *px = malloc((size_t)w * h * 4); const char *dirs[] = {a[1]}; canvas c; (void)n;
    if (n > 6) ui_select_language(ui_language_id(a[6]), "");
    if (!fonts_open(dirs, 1)) return 1;
    static const struct dash_row rows[] = {{"절반 그리기", "속도를 위해 그림 일부를 건너뜀", "느릴 때만"}, {"새 픽셀 방식", "빠름, 색이 아주 조금 달라짐", "켜짐"}, {"속도 숫자 보기", "위 화면 구석에", "꺼짐"}, {"빨리 감기", NULL, "꺼짐"}, {"음량", NULL, "60%"}, {"화면 밝기", "두 화면 모두", "45%"}, {"아래 화면 끄기", "손가락을 대면 다시 켜짐", "끄기"},
        {"줄무늬 없애기", "움직일 때 생기는 가로줄", "자동"}, {"색 섞기", "높을수록 정확하고 느림", "기본"}, {"그림 매끈하게", NULL, "원래대로"}};
    for (int t = 0; t < 3; t++) for (int p = 0; p < 2; p++) {
        struct dash_view v = {.theme = t, .battery = 84, .hour = 19, .minute = 42, .speed = 100, .fps = 60 >> p_fps, .cpu_c = 67, .cpu_mhz = 1800, .gpu_c = 61, .gpu_mhz = 800, .play = 1935, .total = 46110, .slot = 1, .ago = 740, .focus = D_SET, .ask = -1, .settings = p, .n_rows = 10};
        v.ram_total = 3057540; v.ram_used = 1778944;
        strcpy(v.title, "Neon Sunset"); memcpy(v.rows, rows, sizeof rows);
        canvas_init(&c, px, w, h); struct timespec s, e; dash_draw(&c, &v); clock_gettime(CLOCK_MONOTONIC, &s); dash_draw(&c, &v); clock_gettime(CLOCK_MONOTONIC, &e);
        char f[300]; snprintf(f, sizeof f, "%s-%d-%d.raw", a[2], t, p); FILE *o = fopen(f, "wb"); fwrite(px, 4, (size_t)w * h, o); fclose(o);
        printf("%s %.2f ms\n", f, (e.tv_sec - s.tv_sec) * 1e3 + (e.tv_nsec - s.tv_nsec) / 1e6);
    }
}
