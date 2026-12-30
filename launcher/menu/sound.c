// See sound.h. A process of its own plays the sounds: the list never waits for the sound device, and the device is free for the game as soon as
// that process ends. A handle in the list itself would live on in its other helpers. The sounds are calculated. libasound is looked up when it is
// needed, so the list opens without it too.
// Environment: TWIST_NOAUDIO=1 = no sounds
#define _GNU_SOURCE
#include "sound.h"
#include <alsa/asoundlib.h>
#include <dlfcn.h>
#include <errno.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

enum { STEP = SOUND_RATE / 100, VOICES = 4, LINGER = 5 * SOUND_RATE, END = 255 };      // STEP = written at once; LINGER = silence until the device is given back
static int to = -1; static pid_t child;

static float tone(float t, float hz, float fade) { return t < 0 ? 0 : (t < 0.001f ? t * 1000 : 1) * expf(-t / fade) * sinf(6.2831853f * hz * t); }
int sound_make(int kind, int16_t *out) {
    static float b[SOUND_LONGEST]; int n = SOUND_RATE * (kind == SOUND_MOVE ? 40 : kind == SOUND_OK ? 220 : 180) / 1000; float top = 0;
    for (int i = 0; i < n; i++) {
        float t = i / (float)SOUND_RATE, left = (n - i) / (0.008f * SOUND_RATE), v;
        if (kind == SOUND_MOVE) v = tone(t, 1500, 0.009f) + 0.3f * tone(t, 3900, 0.003f);
        else {
            int ok = kind == SOUND_OK; float a = ok ? 988 : 880, z = ok ? 1319 : 659, late = t - 0.055f, fade = ok ? 0.045f : 0.035f;
            v = 0.8f * (tone(t, a, 0.03f) + 0.2f * tone(t, 2 * a, 0.015f)) + tone(late, z, fade) + 0.2f * tone(late, 2 * z, fade / 2);
        }
        b[i] = v * (left < 1 ? left : 1); if (fabsf(b[i]) > top) top = fabsf(b[i]);
    }
    for (int i = 0; i < n; i++) out[i] = (int16_t)lrintf(b[i] / top * 28000);
    return n;
}

#define CALLS(X) X(open) X(nonblock) X(set_params) X(writei) X(recover) X(drain) X(close)
static struct {
#define X(f) __typeof__(snd_pcm_##f) *f;
    CALLS(X)
#undef X
} alsa;
static int library(void) {
    static int state; if (state) return state > 0;
    void *l = dlopen("libasound.so.2", RTLD_NOW); state = l ? 1 : -1;
#define X(f) if (l && !(alsa.f = (__typeof__(alsa.f))dlsym(l, "snd_pcm_" #f))) state = -1;
    CALLS(X)
#undef X
    return state > 0;
}
static snd_pcm_t *device(void) {
    snd_pcm_t *p = NULL; if (!library() || alsa.open(&p, "default", SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK) < 0) return NULL;      // busy: without a sound, and never waiting
    if (alsa.nonblock(p, 0) < 0 || alsa.set_params(p, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, SOUND_RATE, 1, 40000) < 0) { alsa.close(p); return NULL; }
    return p;
}
static void run(int in) {
    static int16_t wave[SOUNDS][SOUND_LONGEST]; int len[SOUNDS] = {0}; for (int i = SOUND_MOVE; i < SOUNDS; i++) len[i] = sound_make(i, wave[i]);
    struct { int kind, at; float gain; } v[VOICES] = {0}; int next = 0, busy = 0, end = 0, quiet = 0; snd_pcm_t *pcm = NULL;
    for (;;) {
        struct pollfd p = {in, POLLIN, 0}; uint8_t m[2]; ssize_t n;
        if (end && !busy) { if (pcm) { alsa.drain(pcm); alsa.close(pcm); } _exit(0); }
        if (poll(&p, 1, pcm || busy ? 0 : -1) < 0 && errno != EINTR) _exit(1);
        while ((n = recv(in, m, 2, MSG_DONTWAIT)) == 2) {
            if (m[0] == END) { end = 1; alarm(1); continue; }           // whatever the device does, it is free after a second
            if (!pcm) pcm = device();
            quiet = 0; if (!pcm || m[0] >= SOUNDS || !len[m[0]]) continue;
            v[next].kind = m[0]; v[next].at = 0; v[next].gain = powf(m[1] / 100.f, 1.5f); next = (next + 1) % VOICES; busy = 1;
        }
        if (n == 0) end = 1;
        if (!pcm) { busy = 0; continue; }
        int16_t o[STEP][2]; busy = 0;
        for (int i = 0; i < STEP; i++) {
            float s = 0; for (int k = 0; k < VOICES; k++) if (v[k].at < len[v[k].kind]) s += wave[v[k].kind][v[k].at++] * v[k].gain;
            o[i][0] = o[i][1] = (int16_t)(s > 32767 ? 32767 : s < -32767 ? -32767 : s);
        }
        for (int k = 0; k < VOICES; k++) busy |= v[k].at < len[v[k].kind];
        long w = alsa.writei(pcm, o, STEP); if (w < 0) w = alsa.recover(pcm, (int)w, 1);
        quiet = busy ? 0 : quiet + STEP;
        if (w < 0 || quiet >= LINGER) { alsa.close(pcm); pcm = NULL; busy = quiet = 0; for (int k = 0; k < VOICES; k++) v[k].kind = v[k].at = 0; }
    }
}
void sound_open(void) {
    const char *no = getenv("TWIST_NOAUDIO"); int s[2]; if ((no && *no) || socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, s)) return;
    pid_t me = getpid(); child = fork();
    if (!child) {
        prctl(PR_SET_PDEATHSIG, SIGKILL); if (getppid() != me) _exit(0);
        close(s[0]); prctl(PR_SET_NAME, "2wist:sound"); setpriority(PRIO_PROCESS, 0, -10); run(s[1]);
    }
    close(s[1]); if (child < 0) { child = 0; close(s[0]); } else to = s[0];
}
void sound_play(int kind, int percent) {
    uint8_t m[2] = {(uint8_t)kind, (uint8_t)(percent < 0 ? 0 : percent > 100 ? 100 : percent)}; if (to >= 0 && send(to, m, 2, MSG_DONTWAIT | MSG_NOSIGNAL) < 0) {}
}
void sound_end(void) { sound_play(END, 0); if (to >= 0) close(to); to = -1; }
void sound_wait(void) {
    if (child <= 0) return;
    for (int i = 0; i < 60 && !waitpid(child, NULL, WNOHANG); i++) { if (i == 59) { kill(child, SIGKILL); waitpid(child, NULL, 0); break; } nanosleep(&(struct timespec){0, 10000000}, NULL); }
    child = 0;
}
