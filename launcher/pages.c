// 램을 작게 잡고 빠르게 쓰기: 4 KB 쪽으로 잡은 힙에서 거의 다 쓰인 2 MB 조각만 큰 쪽 하나로 합친다(MADV_COLLAPSE).
// 처음부터 큰 쪽으로 잡으면(glibc.malloc.hugetlb=1) 조금만 쓴 조각도 2 MB 를 통째로 차지해 120~150 MB 가 더 든다.
// 내용과 시스템 설정은 바꾸지 않는다. TWIST_JOIN_PAGES=0 이면 끔.
#ifndef MADV_COLLAPSE
#define MADV_COLLAPSE 25
#endif
#define PG_H 0x200000ul
#define PG_MIN 480          // 512 쪽 중 이만큼 쓰이고 있어야 합친다 (더 드는 램은 조각마다 128 KB 까지)
#define PG_SLOTS 1024
static uintptr_t pg_done[PG_SLOTS];
static uintptr_t *pg_slot(uintptr_t x) {
    for (unsigned i = 0, h = (unsigned)(x >> 21) * 2654435761u; i < 32; i++) { uintptr_t *s = &pg_done[(h + i) % PG_SLOTS]; if (*s == x || !*s) return s; }
    return NULL;
}
static void *pages_loop(void *a) {
    prctl(PR_SET_NAME, "2wist:pages"); int me = (int)syscall(SYS_gettid); setpriority(PRIO_PROCESS, me, 15);
    static uint64_t e[512]; static struct { uintptr_t s, t; } r[1024]; char line[512];
    int pm = open("/proc/self/pagemap", O_RDONLY | O_CLOEXEC); if (pm < 0) return a;
    for (int pass = 0;; pass++) {
        sleep(pass < 24 ? 5 : 20);
        FILE *f = fopen("/proc/self/maps", "re"); int n = 0, seen = 0, joined = 0, bad = 0; double worst = 0; if (!f) break;
        while (n < 1024 && fgets(line, sizeof line, f)) {
            unsigned long s, t, off, ino; char p[8], dev[16]; int at = 0;
            if (sscanf(line, "%lx-%lx %7s %lx %15s %lu %n", &s, &t, p, &off, dev, &ino, &at) < 6 || ino || strncmp(p, "rw-p", 4) || t - s < PG_H) continue;
            if (line[at] == '[' && strncmp(line + at, "[heap]", 6)) continue;       // stacks and the like
            r[n].s = s; r[n++].t = t;
        }
        fclose(f);
        for (int i = 0; i < n; i++) for (uintptr_t x = (r[i].s + PG_H - 1) & ~(PG_H - 1); x + PG_H <= r[i].t; x += PG_H) {
            if (pread(pm, e, sizeof e, (off_t)(x / 4096 * 8)) != (ssize_t)sizeof e) continue;
            int have = 0; for (int k = 0; k < 512; k++) have += (int)(e[k] >> 63);
            uintptr_t *d = pg_slot(x);
            if (have < PG_MIN) { if (d && *d == x) *d = 1; continue; }              // cut up again by the allocator: look at it anew
            seen++; if (!d || *d == x) continue;
            // 합치는 동안 메모리 자물쇠를 쥔다. 낮은 우선순위로 쥐고 밀려나면 게임이 그만큼 기다리므로 그동안만 앞세운다.
            setpriority(PRIO_PROCESS, me, -10);
            double b = now(); int no = madvise((void *)x, PG_H, MADV_COLLAPSE); double c = now() - b; if (c > worst) worst = c;
            setpriority(PRIO_PROCESS, me, 15);
            if (no) { if (++bad > 8) break; } else { joined++; *d = x; }
            usleep(30000);                                                          // never many in one picture
        }
        if (joined || bad) say("2 MB 쪽: %d 합침, %d 못 합침, 전체 %d, 가장 긴 것 %.1f ms", joined, bad, seen, worst * 1000);
    }
    close(pm); return a;
}
static void pages_start(void) { pthread_t t; if (!strcmp(envs("TWIST_JOIN_PAGES", "1"), "0")) return; if (!pthread_create(&t, NULL, pages_loop, NULL)) pthread_detach(t); }

// 상태 파일은 읽어 들이지 않고 붙인다: 코어가 지나간 부분을 계속 놓아 주므로 68 MB 가 램에 쌓이지 않는다.
struct st_view { void *p; size_t n; int stop; };
static void *st_drop(void *a) { struct st_view *v = a; while (!__atomic_load_n(&v->stop, __ATOMIC_ACQUIRE)) { madvise(v->p, v->n, MADV_DONTNEED); usleep(5000); } return NULL; }
static int st_load_file(int fd, size_t n, bool (*load)(const void *, size_t)) {
    struct st_view v = {mmap(NULL, n, PROT_READ, MAP_PRIVATE, fd, 0), n, 0}; if (v.p == MAP_FAILED) return 0;
    madvise(v.p, n, MADV_SEQUENTIAL);
    pthread_t t; int on = !pthread_create(&t, NULL, st_drop, &v), ok = load(v.p, n);
    if (on) { __atomic_store_n(&v.stop, 1, __ATOMIC_RELEASE); pthread_join(t, NULL); }
    munmap(v.p, n); return ok;
}
