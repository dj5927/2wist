// 설정 "램 사용": 드라이버와 코어가 스위치를 읽기 전에 정해야 하므로 게임을 켤 때 한 번만 본다. 자동 = 램이 1.5 GB 보다 적은 기기는 절약.
// 재 본 것만 넣는다: 텍스처를 올리는 임시 공간 32 -> 8 MB 는 그래픽 메모리 45 MB 를 줄인다. KEEP_WIDE=0 은 도리어 125 MB 늘고 느려서 뺐다.
static void ram_mode(void) {
    static const char *const save[][2] = {{"ARMSX2_GL_UPLOAD_MB", "8"}};
    static struct gfile game, all; char p[700]; int i = 0; while (i < GOPTS && strcmp(gopts[i].key, "twist_ram")) i++;
    if (i == GOPTS) return;
    snprintf(p, sizeof p, "%s/global.cfg", envs("TWIST_HOME", "/data/2wist")); gfile_load(&all, p);
    own_path(p, sizeof p); gfile_load(&game, p);
    const char *v = envs("TWIST_RAM", gopt_value(i, &game, &all, NULL)); long used = -1, total = -1;      // TWIST_RAM: for tests
    int fd = open("/proc/meminfo", O_RDONLY | O_CLOEXEC); ram_sample(fd, &used, &total); if (fd >= 0) close(fd);
    int low = !strcmp(v, "save") || (strcmp(v, "normal") && total > 0 && total < 1536 * 1024);
    if (low) for (unsigned n = 0; n < sizeof save / sizeof *save; n++) setenv(save[n][0], save[n][1], 1);
    say("램 사용: %s, 기기 %ld MB -> %s", v, total / 1024, low ? "절약" : "보통");
}
