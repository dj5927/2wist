// A few steps on four or eight numbers at a time, for the loops that run over whole pictures. NEON on the handheld; plain C on the PC
// with exactly the same results (gcc 13 takes its own vector types apart on ARM when bytes have to be widened, so these are written out).
#ifndef TWIST_SIMD_H
#define TWIST_SIMD_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

// One pixel out of four neighbours: s[0] s[1] above, s[w] s[w+1] below; fu, fv = 0..255 to the right and down
static inline uint32_t four(const uint32_t *s, size_t w, uint32_t fu, uint32_t fv) {
#ifdef __ARM_NEON
    uint16x8_t m = vshrq_n_u16(vmlaq_n_u16(vmulq_n_u16(vmovl_u8(vld1_u8((const uint8_t *)s)), 256 - fv), vmovl_u8(vld1_u8((const uint8_t *)(s + w))), fv), 8);
    return vget_lane_u32(vreinterpret_u32_u8(vshrn_n_u16(vcombine_u16(vmla_n_u16(vmul_n_u16(vget_low_u16(m), 256 - fu), vget_high_u16(m), fu), vdup_n_u16(0)), 8)), 0);
#else
    uint32_t a0 = s[0] & 0xff00ff, a1 = s[0] >> 8 & 0xff00ff, b0 = s[1] & 0xff00ff, b1 = s[1] >> 8 & 0xff00ff, c0 = s[w] & 0xff00ff, c1 = s[w] >> 8 & 0xff00ff, d0 = s[w + 1] & 0xff00ff, d1 = s[w + 1] >> 8 & 0xff00ff, gu = 256 - fu, gv = 256 - fv;
    a0 = (a0 * gv + c0 * fv) >> 8 & 0xff00ff; a1 = (a1 * gv + c1 * fv) >> 8 & 0xff00ff; b0 = (b0 * gv + d0 * fv) >> 8 & 0xff00ff; b1 = (b1 * gv + d1 * fv) >> 8 & 0xff00ff;
    return ((a0 * gu + b0 * fu) >> 8 & 0xff00ff) | ((a1 * gu + b1 * fu) & 0xff00ff00);
#endif
}
// Every column of n rows of bytes, each row with its strength k (all together 16384): out = the rounded sum, 0..255
static inline void columns(const uint8_t *p, size_t stride, const int16_t *k, int n, uint8_t *out, int count) {
    int i = 0;
#ifdef __ARM_NEON
    for (; i + 16 <= count; i += 16) {
        int32x4_t a = vdupq_n_s32(0), b = a, c = a, d = a; const uint8_t *q = p + i;
        for (int j = 0; j < n; j++, q += stride) {
            uint8x16_t v = vld1q_u8(q); int16x8_t l = vreinterpretq_s16_u16(vmovl_u8(vget_low_u8(v))), h = vreinterpretq_s16_u16(vmovl_u8(vget_high_u8(v)));
            a = vmlal_n_s16(a, vget_low_s16(l), k[j]); b = vmlal_n_s16(b, vget_high_s16(l), k[j]); c = vmlal_n_s16(c, vget_low_s16(h), k[j]); d = vmlal_n_s16(d, vget_high_s16(h), k[j]);
        }
        vst1q_u8(out + i, vcombine_u8(vqmovn_u16(vcombine_u16(vqrshrun_n_s32(a, 14), vqrshrun_n_s32(b, 14))), vqmovn_u16(vcombine_u16(vqrshrun_n_s32(c, 14), vqrshrun_n_s32(d, 14)))));
    }
#endif
    for (; i < count; i++) { int v = 8192; for (int j = 0; j < n; j++) v += p[i + j * stride] * k[j]; v >>= 14; out[i] = v < 0 ? 0 : v > 255 ? 255 : v; }
}
// The same for n RGBA pixels side by side: one pixel
static inline void pixels(const uint8_t *p, const int16_t *k, int n, uint8_t *out) {
#ifdef __ARM_NEON
    int32x4_t a = vdupq_n_s32(0); int j = 0;
    for (; j + 2 <= n; j += 2) { int16x8_t v = vreinterpretq_s16_u16(vmovl_u8(vld1_u8(p + j * 4))); a = vmlal_n_s16(a, vget_low_s16(v), k[j]); a = vmlal_n_s16(a, vget_high_s16(v), k[j + 1]); }
    if (j < n) { uint32_t w; memcpy(&w, p + j * 4, 4); a = vmlal_n_s16(a, vreinterpret_s16_u16(vget_low_u16(vmovl_u8(vreinterpret_u8_u32(vdup_n_u32(w))))), k[j]); }
    uint16x4_t r = vqrshrun_n_s32(a, 14); uint32_t w = vget_lane_u32(vreinterpret_u32_u8(vqmovn_u16(vcombine_u16(r, r))), 0); memcpy(out, &w, 4);
#else
    for (int c = 0; c < 4; c++) { int v = 8192; for (int j = 0; j < n; j++) v += p[j * 4 + c] * k[j]; v >>= 14; out[c] = v < 0 ? 0 : v > 255 ? 255 : v; }
#endif
}
// Between two neighbours p[0..3] and p[4..7] with 12 bits a colour: k = four times 16-g, four times g (g = 0..16 to the right); m = 0..255 added before the last 8 bits go
static inline uint32_t between(const uint16_t *p, const uint16_t *k, const uint16_t *m) {
#ifdef __ARM_NEON
    uint16x8_t v = vmulq_u16(vld1q_u16(p), vld1q_u16(k)); uint16x4_t u = vadd_u16(vadd_u16(vget_low_u16(v), vget_high_u16(v)), vld1_dup_u16(m));
    return vget_lane_u32(vreinterpret_u32_u8(vshrn_n_u16(vcombine_u16(u, u), 8)), 0);
#else
    uint32_t o = 0; for (int c = 0; c < 4; c++) o |= (uint32_t)(uint16_t)(p[c] * k[c] + p[c + 4] * k[c + 4] + *m) >> 8 << 8 * c;
    return o;
#endif
}
#endif
