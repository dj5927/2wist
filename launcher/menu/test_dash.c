// Host test: cc test_dash.c dash.c draw.c ui_lang.c guide.c -lm -o test_dash
#include "dash.h"
#include "ram.h"
#include <assert.h>

static void sample(const char *input, long used, long total) {
    FILE *file = tmpfile();
    assert(file && fputs(input, file) >= 0 && fflush(file) == 0);
    for (int i = 0; i < 2; ++i) {
        long u, t;
        ram_sample(fileno(file), &u, &t);
        assert(used == u && total == t);
    }
    fclose(file);
}

int main(void) {
    sample("MemTotal: 3057540 kB\nMemFree: 1 kB\nMemAvailable: 1057540 kB\n", 2000000, 3057540);
    sample("MemAvailable: 0 kB\nMemTotal: 10 kB\n", 10, 10);
    sample("MemTotal: 10 kB\nMemAvailable: 10 kB\n", 0, 10);
    sample("MemTotal: 10 kB\nMemFree: 1 kB\n", -1, -1);
    sample("MemTotal: 10 kB\nMemAvailable: 11 kB\n", -1, -1);
    sample("MemTotal: 10 kB\nMemAvailable: 1 kB", -1, -1);
    sample("MemTotal: 10 kB\nMemAvailable: 1 MB\n", -1, -1);
    long u, t;
    ram_sample(-1, &u, &t);
    assert(u == -1 && t == -1);
    struct dash_view v = {.ago = -1};
#define HIT(x,y) dash_hit(&v, (x)/1448.f, (y)/1086.f)
    assert(HIT(180,936) == D_SAVE && HIT(550,936) == D_NONE);
    assert(HIT(900,936) == D_SET && HIT(1240,936) == D_EXIT);
    assert(HIT(106,780) == D_PREV && HIT(499,780) == D_NEXT);
    v.ago = 0;
    assert(HIT(550,936) == D_LOAD);
    v.busy = 1;
    assert(HIT(180,936) == D_NONE && HIT(550,936) == D_NONE && HIT(106,780) == D_NONE);
    v.settings = 1;
    v.n_rows = 1;
    assert(HIT(-1,200) == D_NONE && HIT(100,350) == D_NONE);
    assert(HIT(100,200) == D_ROW+1 && HIT(928,200) == D_ROW && HIT(1146,200) == D_ROW+2);
    assert(HIT(80,1025) == D_APPLY && HIT(340,1025) == D_BACK && HIT(560,1025) == D_NONE);
    assert(HIT(1365,1025) == D_NONE && HIT(580,68) == D_TAB+1);
    v.rows[0].mine = 1;
    assert(HIT(560,1025) == D_RESET);
    v.rows[0].opens = 1;
    assert(HIT(560,1025) == D_NONE && HIT(100,200) == D_ROW+2);
    v.n_rows = 8;
    assert(HIT(1135,1025) == D_PAGE_PREV && HIT(1365,1025) == D_PAGE_NEXT);
    v.page = 1;
    assert(HIT(100,200) == D_ROW+1 && HIT(100,350) == D_NONE);
    puts("RAM and touch tests passed");
}
