// 2wist-id: the number of a game, read from its disc image (ISO, CSO, CHD, raw BIN/IMG).
//   2wist-id FILE...     prints one line per file: SLUS-20071, "-" (read, but there is no number) or "?" (cannot be read)
//   2wist-id             the same for file names that arrive on standard input, one per line, one answer line each
// A program of its own, so that a broken image can never take the game list with it. It works at the lowest priority.
// The number is the name of the program that SYSTEM.CNF on the disc starts: BOOT2 = cdrom0:\SLUS_200.71;1
#define _GNU_SOURCE
#include <ctype.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <signal.h>
#include <unistd.h>
#include <libchdr/chd.h>
#include <zlib.h>

// ---------------------------------------------------------------- the image as one long run of bytes, whatever the file format
static int fd = -1; static uint64_t length;                             // length = bytes in the unpacked image
static chd_file *chd; static uint8_t *hunk; static uint32_t hunk_size, hunk_have, hunks;
static uint32_t cso_block, cso_align, cso_have; static uint64_t cso_blocks; static uint8_t *cso_in, *cso_out;
static void image_close(void) {
    if (chd) chd_close(chd);
    if (fd >= 0) close(fd);
    free(hunk); free(cso_in); free(cso_out); chd = NULL; fd = -1; hunk = cso_in = cso_out = NULL; length = 0;
}
static int at_file(uint64_t o, void *d, size_t n) { return pread(fd, d, n, (off_t)o) == (ssize_t)n; }
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static int cso_unpack(uint32_t b) {
    uint8_t ix[8]; if (b >= cso_blocks || !at_file(24 + (uint64_t)b * 4, ix, 8)) return 0;
    uint32_t a = le32(ix), e = le32(ix + 4); uint64_t o = (uint64_t)(a & 0x7fffffff) << cso_align, end = (uint64_t)(e & 0x7fffffff) << cso_align;
    if (a >> 31) return at_file(o, cso_out, cso_block);                 // stored as it is
    if (end <= o || end - o > cso_block + 4096u || !at_file(o, cso_in, end - o)) return 0;
    z_stream z = {.next_in = cso_in, .avail_in = end - o, .next_out = cso_out, .avail_out = cso_block};
    if (inflateInit2(&z, -15) != Z_OK) return 0;
    int r = inflate(&z, Z_FINISH); inflateEnd(&z); return (r == Z_STREAM_END || r == Z_OK || r == Z_BUF_ERROR) && !z.avail_out;
}
static int image_read(uint64_t o, uint8_t *d, size_t n) {
    if (o + n > length || o + n < o) return 0;
    if (!chd && !cso_out) return at_file(o, d, n);
    while (n) {
        uint32_t size = chd ? hunk_size : cso_block, b = (uint32_t)(o / size), at = o % size, k = size - at < n ? size - at : n;
        if (chd && b != hunk_have) { hunk_have = ~0u; if (b >= hunks || chd_read(chd, b, hunk) != CHDERR_NONE) return 0; hunk_have = b; }
        if (!chd && b != cso_have) { cso_have = ~0u; if (!cso_unpack(b)) return 0; cso_have = b; }
        memcpy(d, (chd ? hunk : cso_out) + at, k); d += k; o += k; n -= k;
    }
    return 1;
}
static int image_open(const char *path) {
    uint8_t h[24]; struct stat st; image_close();
    fd = open(path, O_RDONLY | O_CLOEXEC); if (fd < 0 || fstat(fd, &st) || !S_ISREG(st.st_mode) || !at_file(0, h, sizeof h)) return 0;
    length = st.st_size;
    if (!memcmp(h, "MComprHD", 8)) {
        if (chd_open(path, CHD_OPEN_READ, NULL, &chd) != CHDERR_NONE) { chd = NULL; return 0; }
        const chd_header *c = chd_get_header(chd); hunk_size = c->hunkbytes; hunks = c->totalhunks; length = c->logicalbytes; hunk_have = ~0u;
        return hunk_size && hunk_size <= 16 << 20 && (hunk = malloc(hunk_size));
    }
    if (!memcmp(h, "CISO", 4)) {
        length = le32(h + 8) | (uint64_t)le32(h + 12) << 32; cso_block = le32(h + 16); cso_align = h[21]; cso_have = ~0u;
        if (h[20] > 1 || cso_align > 16 || cso_block < 512 || cso_block > 1 << 20 || !length || length >> 40) return 0;
        cso_blocks = (length + cso_block - 1) / cso_block; cso_in = malloc(cso_block + 4096); cso_out = malloc(cso_block);
        return cso_in && cso_out;
    }
    return 1;
}

// ---------------------------------------------------------------- the disc: ISO 9660 with 2048 bytes in a sector, or raw CD sectors
static uint32_t sector_size, sector_data;
static int sector(uint32_t n, uint8_t *d) { return image_read((uint64_t)n * sector_size + sector_data, d, 2048); }
static int find_layout(void) {                                          // 1 = found, 0 = this is no game disc, -1 = the card did not answer
    static const uint16_t kinds[][2] = {{2048, 0}, {2352, 16}, {2352, 24}, {2448, 16}, {2448, 24}, {2448, 0}, {2352, 0}, {2336, 8}};
    uint8_t v[2048]; int lost = 0;
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
        sector_size = kinds[i][0]; sector_data = kinds[i][1]; if ((uint64_t)16 * sector_size + sector_data + 2048 > length) continue;
        if (!sector(16, v)) lost = 1; else if (!memcmp(v, "\1CD001", 6)) return 1;
    }
    return lost ? -1 : 0;
}
// SLUS_200.71 -> SLUS-20071
static int number_from(const char *s, size_t n, char *out) {
    char l[5], d[6]; size_t i = 0, k = 0;
    for (; i < n && k < 4 && isalpha((uint8_t)s[i]); i++) l[k++] = toupper((uint8_t)s[i]);
    if (k < 4 || i >= n || (s[i] != '_' && s[i] != '-')) return 0;
    for (i++, k = 0; i < n && k < 5; i++) { if (isdigit((uint8_t)s[i])) d[k++] = s[i]; else if (s[i] != '.' || k != 3) return 0; }
    if (k < 5 || (i < n && isalnum((uint8_t)s[i]))) return 0;
    l[4] = d[5] = 0; sprintf(out, "%s-%s", l, d); return 1;
}
static int number(const char *path, char *out) {                        // 1 = found, 0 = none on this disc, -1 = cannot be read
    uint8_t v[2048], dir[2049]; uint32_t cnf = 0, cnf_len = 0; char by_name[16] = "";
    if (!image_open(path)) return -1;
    int found = find_layout(); if (found <= 0) return found;
    if (!sector(16, v)) return -1;
    uint32_t at = le32(v + 156 + 2), len = le32(v + 156 + 10); if (len > 256 * 2048) len = 256 * 2048;
    for (uint32_t s = 0; s * 2048 < len; s++) {
        if (!sector(at + s, dir)) return -1;
        for (uint32_t o = 0; o + 33 < 2048 && dir[o]; o += dir[o]) {
            uint32_t n = dir[o + 32]; const char *name = (char *)dir + o + 33;
            if (dir[o] < 33 + n || o + 33 + n > 2048) break;
            if (n >= 10 && !strncasecmp(name, "SYSTEM.CNF", 10)) { cnf = le32(dir + o + 2); cnf_len = le32(dir + o + 10); }
            else if (!*by_name) { const char *semi = memchr(name, ';', n); number_from(name, semi ? (size_t)(semi - name) : n, by_name); }
        }
    }
    int have = cnf && sector(cnf, dir); if (cnf && !have && !*by_name) return -1;
    if (have) {
        dir[cnf_len < 2048 ? cnf_len : 2048] = 0;
        for (char *sv, *l = strtok_r((char *)dir, "\r\n", &sv); l; l = strtok_r(NULL, "\r\n", &sv)) {
            while (*l == ' ' || *l == '\t') l++;
            if (strncasecmp(l, "BOOT2", 5)) continue;
            char *e = strchr(l, '='); if (!e) continue;
            e += 1 + strspn(e + 1, " \t"); e[strcspn(e, "; \t")] = 0; for (char *p = e; (p = strpbrk(p, "\\:/")); ) e = ++p;      // the last part of the path
            if (number_from(e, strlen(e), out)) return 1;
        }
    }
    if (*by_name) { strcpy(out, by_name); return 1; }                   // no usable SYSTEM.CNF: a program with such a name in the main folder
    return 0;
}
static void answer(const char *path) { char n[16]; int r = number(path, n); puts(r > 0 ? n : r ? "?" : "-"); fflush(stdout); image_close(); }

int main(int argc, char **argv) {
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    if (setpriority(PRIO_PROCESS, 0, 19)) {}
    syscall(SYS_ioprio_set, 1, 0, 3 << 13);                             // the card only when nobody else wants it
    #ifndef __SANITIZE_ADDRESS__
    struct rlimit r = {800u << 20, 800u << 20}; setrlimit(RLIMIT_AS, &r);       // a broken header must not ask for everything (unpacking LZMA reserves up to 270 MB, but hardly touches it)
#endif
    if (argc > 1) { for (int i = 1; i < argc; i++) answer(argv[i]); return 0; }
    char *l = NULL; size_t cap = 0; ssize_t n;
    while ((n = getline(&l, &cap, stdin)) > 0) { if (l[n - 1] == '\n') l[n - 1] = 0; if (*l) answer(l); }
    free(l); return 0;
}
