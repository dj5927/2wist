// Host test: cc test_sound.c sound.c -lm -o test_sound && ./test_sound [folder for WAV files]
#include "sound.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static void wav(const char *dir, const char *name, const int16_t *s, int n) {
    char p[400]; snprintf(p, sizeof p, "%s/%s.wav", dir, name); FILE *f = fopen(p, "wb"); assert(f);
    uint32_t h[11] = {0x46464952, 36 + 2 * n, 0x45564157, 0x20746d66, 16, 1 | 1 << 16, SOUND_RATE, SOUND_RATE * 2, 2 | 16 << 16, 0x61746164, 2 * n};
    assert(fwrite(h, 4, 11, f) == 11 && fwrite(s, 2, n, f) == (size_t)n && !fclose(f));
}
// What the process writes to the "device" (a file); returns the samples of one channel
static int played(const char *conf, const char *raw, const int (*what)[2], int n, int16_t *out, int max) {
    FILE *f = fopen(conf, "w"); fprintf(f, "pcm.!default { type file slave.pcm { type null } file \"%s\" format raw }\n", raw); fclose(f); unlink(raw); setenv("ALSA_CONFIG_PATH", conf, 1);
    double t = now(); sound_open(); for (int i = 0; i < n; i++) { sound_play(what[i][0], what[i][1]); if (what[i][0] == SOUND_READY) usleep(20000); } sound_end(); sound_wait(); assert(now() - t < 1);
    int got = 0; int16_t s[2]; if ((f = fopen(raw, "rb"))) { while (got < max && fread(s, 2, 2, f) == 2) { assert(s[0] == s[1]); out[got++] = s[0]; } fclose(f); }
    return got;
}
static int loudest(const int16_t *s, int n) { int m = 0; for (int i = 0; i < n; i++) if (abs(s[i]) > m) m = abs(s[i]); return m; }
int main(int argc, char **argv) {
    static const char *const names[SOUNDS] = {"", "move", "ok", "back"}; static int16_t s[SOUNDS][SOUND_LONGEST], o[SOUND_RATE * 8]; int len[SOUNDS] = {0};
    for (int k = SOUND_MOVE; k < SOUNDS; k++) {
        int n = len[k] = sound_make(k, s[k]); assert(n > 0 && n <= SOUND_LONGEST);
        assert(loudest(s[k], n) == 28000); for (int i = 0; i < 3; i++) assert(abs(s[k][i]) < 2500 && abs(s[k][n - 1 - i]) < 200);         // no click at either end
        printf("%s %d ms\n", names[k], n * 1000 / SOUND_RATE); if (argc > 1) wav(argv[1], names[k], s[k], n);
    }
    assert(len[SOUND_MOVE] <= SOUND_RATE * 45 / 1000);                  // the arrow repeats that fast
    char dir[] = "/tmp/2wist-sound-XXXXXX", conf[100], raw[100]; assert(mkdtemp(dir)); snprintf(conf, sizeof conf, "%s/c", dir); snprintf(raw, sizeof raw, "%s/r", dir);
    int n = played(conf, raw, (const int[][2]){{SOUND_OK, 100}}, 1, o, sizeof o / 2);
    assert(n >= len[SOUND_OK] && loudest(o, n) == 28000 && !memcmp(o, s[SOUND_OK], len[SOUND_OK] * 2)); puts("whole, though the list ends at once");
    n = played(conf, raw, (const int[][2]){{SOUND_MOVE, 50}}, 1, o, sizeof o / 2); assert(abs(loudest(o, n) - 9899) <= 1); puts("half = 9 dB less");
    n = played(conf, raw, (const int[][2]){{SOUND_OK, 100}, {SOUND_OK, 100}, {SOUND_OK, 100}, {SOUND_OK, 100}, {SOUND_OK, 100}, {SOUND_OK, 100}}, 6, o, sizeof o / 2); assert(loudest(o, n) == 32767); puts("many at once do not wrap round");
    n = played(conf, raw, (const int[][2]){{SOUND_READY, 100}}, 1, o, sizeof o / 2); assert(!loudest(o, n)); puts("ready is silent");
    n = played(conf, raw, (const int[][2]){{77, 100}, {SOUND_MOVE, 0}}, 2, o, sizeof o / 2); assert(!loudest(o, n)); puts("nonsense is silent");
    setenv("ALSA_CONFIG_PATH", "/nowhere", 1); double t = now(); sound_open(); sound_play(SOUND_OK, 100); usleep(50000); sound_play(SOUND_MOVE, 100); sound_end(); sound_wait(); assert(now() - t < 1); puts("no device: nothing happens");
    setenv("TWIST_NOAUDIO", "1", 1); sound_open(); sound_play(SOUND_OK, 100); sound_end(); sound_wait(); puts("switched off");
    unlink(conf); unlink(raw); assert(!rmdir(dir)); puts("Sound tests passed"); return 0;
}
