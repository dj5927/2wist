// Host test: cc test_lang.c ui_lang.c words.c -o test_lang
#include "menu_i.h"
#include "gopts.h"
#include <assert.h>
#include <stdlib.h>
#include <sys/stat.h>

static void check_conf(const char *dir, const char *path, const char *line, int expected) {
    FILE *f = fopen(path, "w");
    assert(f && fputs(line, f) >= 0 && !fclose(f));
    ui_select_language(SYSTEM_LANG, dir);
    assert(language == expected);
    ui_select_language(KOREAN, dir);
    assert(language == KOREAN);
}
static void check_label(const char *s) {
    if (!s) return;
    const char *p = ui_text(s);
    assert(p && *p);
    if (language != KOREAN && (unsigned char)s[0] >= 0xe0) assert(strcmp(p, s));
}
int main(void) {
    char dir[] = "/tmp/2wist-lang-XXXXXX", data[100], banana[140], path[180];
    assert(mkdtemp(dir));
    snprintf(data, sizeof data, "%s/data", dir);
    snprintf(banana, sizeof banana, "%s/banana", data);
    snprintf(path, sizeof path, "%s/settings.conf", banana);
    assert(!mkdir(data, 0700) && !mkdir(banana, 0700));
    ui_select_language(SYSTEM_LANG, dir);
    assert(language == ENGLISH);
    check_conf(dir, path, "#language = de\nds_language = ko\n", ENGLISH);
    check_conf(dir, path, "language = unsupported\n", ENGLISH);
    check_conf(dir, path, "  language \t= pt-BR  \r\n", BRAZILIAN);
    check_conf(dir, path, "language=zh_TW.UTF-8\n", ZH_HANT);
    check_conf(dir, path, "language = ko_KR\n", KOREAN);
    assert(ui_language_id("system") == SYSTEM_LANG);
    for (int i = 0; i < LANGUAGES; i++) {
        char line[64];
        const char *code = ui_language_code(i);
        assert(ui_language_id(code) == i);
        snprintf(line, sizeof line, "language = %s\n", code);
        check_conf(dir, path, line, i);
        ui_select_language(i, dir);
        for (int j = 0; j < WORDS; ++j) assert(say(j) && *say(j));
        for (int j = 0; j < GOPTS; ++j) {
            check_label(gopts[j].name);
            check_label(gopts[j].hint);
            for (int k = 0; gopts[j].val[k]; ++k) check_label(gopts[j].word[k]);
        }
        printf("%s %s\n", code, say(W_LANGUAGE_NAME));
    }
    assert(!unlink(path) && !rmdir(banana) && !rmdir(data) && !rmdir(dir));
    puts("Language tests passed");
}
