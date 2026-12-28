// Host: cc -ffunction-sections -fdata-sections -Wl,--gc-sections test_bios.c bios.c data.c draw.c ui_lang.c words.c -lm -o test_bios
// The images are made here: a ROM directory with a version and nothing else. No real BIOS is used.
#define _GNU_SOURCE
#include "bios.h"
#include "menu_i.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void entry(uint8_t *p, const char *name, uint32_t size) { memset(p, 0, 16); memcpy(p, name, strlen(name)); for (int i = 0; i < 4; i++) p[12 + i] = size >> 8 * i; }
static void image(const char *path, size_t size, const char *version, const char *stamp) {
    uint8_t *d = calloc(1, size); assert(d);
    entry(d + 0x2700, "RESET", 0x2700); entry(d + 0x2710, "ROMDIR", 0x60); entry(d + 0x2720, "EXTINFO", 0x30); entry(d + 0x2730, version ? "ROMVER" : "OTHER", 15);
    memcpy(d + 0x2760 + 16, stamp, strlen(stamp)); if (version) memcpy(d + 0x2790, version, 14);
    FILE *f = fopen(path, "w"); assert(f && fwrite(d, 1, size, f) == size && !fclose(f)); free(d);
}
static int same(const char *a, const char *b) { char c[1000]; snprintf(c, sizeof c, "cmp -s '%s' '%s'", a, b); return !system(c); }
static void want(enum bios_state s, const char *name) { char n[256]; enum bios_state got = bios_find(n, sizeof n); if (got != s || strcmp(n, name)) { fprintf(stderr, "got %d %s, want %d %s\n", got, n, s, name); abort(); } }

int main(void) {
    char temp[] = "/tmp/twist-bios-XXXXXX", cmd[100]; const size_t M4 = 4 << 20; const char *ok = "0200JC20040614", *when = "20040614-100914";
    assert(mkdtemp(temp) && !chdir(temp)); strcpy(root, temp); snprintf(home, sizeof home, "%s/data/2wist", temp);
    assert(!system("mkdir -p data/2wist data/roms run/sd2/roms/PS2"));
    want(BIOS_NONE, ""); bios_folder();
    assert(!access("data/roms/ps2/bios", W_OK) && !access("run/sd2/roms/PS2/bios", W_OK) && access("run/sd2/roms/ps2", F_OK));
    want(BIOS_NONE, ""); uint64_t before = bios_look();
#define D "data/roms/ps2/bios/"
#define C "data/2wist/system/pcsx2/bios/"
    image(D "._a.bin", 65536, ok, when); image(D "readme.txt", 65536, ok, when); want(BIOS_NONE, ""); assert(before == bios_look());
    image(D "small.bin", 1 << 20, ok, when); want(BIOS_BAD, "small.bin"); assert(before != bios_look());
    image(D "small.bin", M4, NULL, when); want(BIOS_BAD, "small.bin");
    image(D "small.bin", M4, "0100TZ20000603", when); want(BIOS_BAD, "small.bin");                      // arcade
    image(D "small.bin", M4, ok, "20111012-094243"); want(BIOS_BAD, "small.bin");                       // not a PS2 BIOS
    image(D "small.bin", (8 << 20) + 16, ok, when); want(BIOS_BAD, "small.bin");
    assert(access(C "small.bin", F_OK));
    image("run/sd2/roms/PS2/bios/my own.BIN", M4, ok, when); want(BIOS_READY, "my own.BIN");            // the second card, beside a bad file
    assert(same("run/sd2/roms/PS2/bios/my own.BIN", C "my own.BIN") && access(C "small.bin", F_OK) && access(C ".2wist-bios.new", F_OK));
    assert(!unlink("run/sd2/roms/PS2/bios/my own.BIN")); want(BIOS_READY, "my own.BIN");                // the card may leave
    assert(!unlink(C "my own.BIN")); want(BIOS_BAD, "small.bin");
    FILE *f = fopen(C "small.bin", "w"); assert(f && fputs("mine", f) >= 0 && !fclose(f));              // a damaged file under the same name stays as it is
    image(D "small.bin", M4, ok, when); want(BIOS_READY, "small.bin"); assert(same(D "small.bin", C "small-2.bin"));
    struct stat st; assert(!stat(C "small.bin", &st) && st.st_size == 4);
    want(BIOS_READY, "small.bin"); assert(access(C "small-3.bin", F_OK));
    assert(!system("rm -r data/2wist/system && mkdir -p data/2wist/system/pcsx2 && touch data/2wist/system/pcsx2/bios")); want(BIOS_NO_COPY, "small.bin");     // no folder can be made
    assert(!system("rm data/2wist/system/pcsx2/bios data/roms/ps2/bios/*.bin && mkdir -p " C)); image(C "old.bin", M4, ok, when); want(BIOS_READY, "old.bin");  // as it was done before
    static const char *const words[] = {"게임 실행 준비", "PS2 BIOS가 필요합니다", "BIOS를 찾았습니다", "쓸 수 없는 BIOS 파일입니다", "내 PS2에서 추출한 파일", "SD카드", "한 번만 넣으면 됩니다", "다음부터는 묻지 않습니다",
        "이 파일로는 게임을 시작할 수 없습니다", "BIOS 넣기", "내 PS2에서 추출한 .bin 파일을 준비하세요", "내 PS2에서 추출한 다른 .bin 파일을 준비하세요", "SD카드의 이 폴더에 넣으세요", "파일을 넣으면 자동으로 찾아 게임을 시작합니다",
        "아직 BIOS 파일을 찾지 못했습니다", "%s 파일은 쓸 수 없습니다", "%s 시작하는 중", "BIOS를 복사하지 못했습니다. 카드 공간을 확인하세요"};
    for (language = ENGLISH; language < LANGUAGES; language++) for (size_t i = 0; i < sizeof words / sizeof *words; i++) {
        const char *t = ui_text(words[i]), *p = strstr(t, "%s"); assert(strcmp(t, words[i]) && !strstr(words[i], "%s") == !p && (!p || !strchr(p + 1, '%')));
    }
    assert(!chdir("/")); snprintf(cmd, sizeof cmd, "rm -r %s", temp); assert(!system(cmd));
    puts("BIOS folders, checks, copies and words passed");
}
