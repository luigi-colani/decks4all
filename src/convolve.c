/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* Partitioned convolution (uniform parts, overlap-save).
 *
 * The impulse is cut into parts of CV_PART frames and each part is turned into
 * a spectrum once (cv_kernel). Every time CV_PART new samples have come in,
 * the last 2 * CV_PART of them are turned into a spectrum too and kept in a
 * ring. The output block is then
 *
 *     sum over j of  (input spectrum of j blocks ago) * (spectrum of part j)
 *
 * brought back to time; its second half is the convolution, the first half has
 * wrapped around and is thrown away. So the long work is one complex
 * multiply-add per bin and part, the FFTs hardly count.
 *
 * Both ears come out of one complex inverse FFT: it is fed with L + i * R, and
 * L is its real part, R its imaginary part.
 *
 * Spectra are stored in blocks of four bins (four real parts, four imaginary
 * parts), which is what the NEON registers want; a kernel block of both ears
 * is one 64-byte cache line.
 *
 * Numbers too small to hear are set to zero on the way in (input and impulse),
 * so nothing decays into denormals, which are very slow on the handheld. */
#include "convolve.h"
#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#if defined(__ARM_NEON) && !defined(CV_NO_NEON)
#include <arm_neon.h>
#define CV_NEON 1
#endif

#define P      CV_PART
#define N      (2 * P)                    /* FFT size */
#define BINS   (P + 1)                    /* 0 .. Nyquist; the rest mirrors them */
#define NB     (P / 4 + 1)                /* blocks of four bins (516 >= BINS) */
#define XF     (8 * NB)                   /* floats: one input spectrum */
#define HF     (16 * NB)                  /* floats: one kernel part, or the sum */
#define TINY   1e-15f                     /* -300 dB */

struct CvKernel {
    int    frames, parts;
    float *h;                             /* parts * HF: per block Lre Lim Rre Rim */
};

struct Conv {
    int    parts;                         /* length of the ring */
    int    head, have;                    /* newest spectrum; how many since the reset */
    int    pos;                           /* samples of the part now being filled */
    int    fade;                          /* parts of the cross-fade done */
    const CvKernel *done;                 /* the `next` already arrived at */
    float  in[N];                         /* the part before + the one being filled */
    float  out[2 * P];                    /* what is being played, L R */
    float  sum[HF];
    float  zr[N], zi[N], tr[N], ti[N];    /* FFT in and out */
    float  wet[2][2 * P];                 /* the two sides of a cross-fade */
    unsigned char *loud;                  /* per ring slot: anything but silence? */
    float *x;                             /* parts * XF: per block re im */
};

/* ---- FFT ------------------------------------------------------------------- */
static uint16_t g_rev[N / 4];             /* bit reversal of the groups of four */
static float    g_wr[N], g_wi[N];         /* stage of half-length h: at h .. 2h-1 */
static const float g_zero[HF];            /* silence, and a part that adds nothing */
static atomic_int g_tables;               /* 0 none, 1 being made, 2 ready */

static void tables(void) {                /* cv_kernel may run on another thread */
    int none = 0;
    if (!atomic_compare_exchange_strong(&g_tables, &none, 1)) {
        while (atomic_load(&g_tables) != 2) {}
        return;
    }
    int bits = 0; while ((1 << bits) < N / 4) bits++;
    for (int i = 0; i < N / 4; i++) {
        int r = 0;
        for (int b = 0; b < bits; b++) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        g_rev[i] = (uint16_t)r;
    }
    for (int h = 4; h < N; h <<= 1)
        for (int j = 0; j < h; j++) {
            double a = -3.14159265358979323846 * j / h;
            g_wr[h + j] = (float)cos(a); g_wi[h + j] = (float)sin(a);
        }
    atomic_store(&g_tables, 2);
}

/* complex FFT of N points, not in place. The inverse (times N) is the same with
 * real and imaginary swapped, on the way in and on the way out. */
static void fft(const float *restrict xr, const float *restrict xi, float *restrict re, float *restrict im) {
    for (int g = 0; g < N / 4; g++) {     /* first two stages: no twiddles */
        int a = g_rev[g], b = a + N / 2, c = a + N / 4, d = a + 3 * N / 4;
        float y0r = xr[a] + xr[b], y0i = xi[a] + xi[b], y1r = xr[a] - xr[b], y1i = xi[a] - xi[b];
        float y2r = xr[c] + xr[d], y2i = xi[c] + xi[d], y3r = xr[c] - xr[d], y3i = xi[c] - xi[d];
        float *r = re + 4 * g, *i = im + 4 * g;
        r[0] = y0r + y2r; i[0] = y0i + y2i;
        r[1] = y1r + y3i; i[1] = y1i - y3r;
        r[2] = y0r - y2r; i[2] = y0i - y2i;
        r[3] = y1r - y3i; i[3] = y1i + y3r;
    }
    for (int h = 4; h < N; h <<= 1)
        for (int s = 0; s < N; s += 2 * h) {
            float *ar = re + s, *ai = im + s, *br = ar + h, *bi = ai + h;
#ifdef CV_NEON
            for (int j = 0; j < h; j += 4) {
                float32x4_t wr = vld1q_f32(g_wr + h + j), wi = vld1q_f32(g_wi + h + j);
                float32x4_t vr = vld1q_f32(br + j), vi = vld1q_f32(bi + j);
                float32x4_t ur = vld1q_f32(ar + j), ui = vld1q_f32(ai + j);
                float32x4_t tr = vfmsq_f32(vmulq_f32(vr, wr), vi, wi);
                float32x4_t ti = vfmaq_f32(vmulq_f32(vr, wi), vi, wr);
                vst1q_f32(ar + j, vaddq_f32(ur, tr)); vst1q_f32(ai + j, vaddq_f32(ui, ti));
                vst1q_f32(br + j, vsubq_f32(ur, tr)); vst1q_f32(bi + j, vsubq_f32(ui, ti));
            }
#else
            for (int j = 0; j < h; j++) {
                float wr = g_wr[h + j], wi = g_wi[h + j];
                float tr = br[j] * wr - bi[j] * wi, ti = br[j] * wi + bi[j] * wr;
                br[j] = ar[j] - tr; bi[j] = ai[j] - ti;
                ar[j] += tr; ai[j] += ti;
            }
#endif
        }
}

/* spectrum bins 0 .. P into blocks: re at dst[stride * block], im four later */
static void to_blocks(float *dst, int stride, const float *re, const float *im) {
    for (int k = 0; k < 4 * NB; k++) {
        float *d = dst + stride * (k / 4) + k % 4;
        d[0] = k < BINS ? re[k] : 0;
        d[4] = k < BINS ? im[k] : 0;
    }
}

/* ---- multiply-add ------------------------------------------------------------
 * y += x0 * h0 + x1 * h1, for both ears. Two parts in one pass, so the sum is
 * loaded and stored half as often; the eight products of each part go round the
 * four sums in turn, so that none waits for the one before (in-order core). */
static void mac2(float *restrict y, const float *x0, const float *h0, const float *x1, const float *h1) {
    for (int b = 0; b < NB; b++, y += 16, x0 += 8, x1 += 8, h0 += 16, h1 += 16) {
#ifdef CV_NEON
        __builtin_prefetch(h0 + 64); __builtin_prefetch(h1 + 64);
        float32x4_t lr = vld1q_f32(y), li = vld1q_f32(y + 4), rr = vld1q_f32(y + 8), ri = vld1q_f32(y + 12);
        float32x4_t ar = vld1q_f32(x0), ai = vld1q_f32(x0 + 4), br = vld1q_f32(x1), bi = vld1q_f32(x1 + 4);
        float32x4_t alr = vld1q_f32(h0), ali = vld1q_f32(h0 + 4), arr = vld1q_f32(h0 + 8), ari = vld1q_f32(h0 + 12);
        float32x4_t blr = vld1q_f32(h1), bli = vld1q_f32(h1 + 4), brr = vld1q_f32(h1 + 8), bri = vld1q_f32(h1 + 12);
        lr = vfmaq_f32(lr, ar, alr); li = vfmaq_f32(li, ar, ali); rr = vfmaq_f32(rr, ar, arr); ri = vfmaq_f32(ri, ar, ari);
        lr = vfmsq_f32(lr, ai, ali); li = vfmaq_f32(li, ai, alr); rr = vfmsq_f32(rr, ai, ari); ri = vfmaq_f32(ri, ai, arr);
        lr = vfmaq_f32(lr, br, blr); li = vfmaq_f32(li, br, bli); rr = vfmaq_f32(rr, br, brr); ri = vfmaq_f32(ri, br, bri);
        lr = vfmsq_f32(lr, bi, bli); li = vfmaq_f32(li, bi, blr); rr = vfmsq_f32(rr, bi, bri); ri = vfmaq_f32(ri, bi, brr);
        vst1q_f32(y, lr); vst1q_f32(y + 4, li); vst1q_f32(y + 8, rr); vst1q_f32(y + 12, ri);
#else
        for (int i = 0; i < 4; i++) {
            float ar = x0[i], ai = x0[i + 4], br = x1[i], bi = x1[i + 4];
            y[i]      += ar * h0[i]      - ai * h0[i + 4]  + br * h1[i]      - bi * h1[i + 4];
            y[i + 4]  += ar * h0[i + 4]  + ai * h0[i]      + br * h1[i + 4]  + bi * h1[i];
            y[i + 8]  += ar * h0[i + 8]  - ai * h0[i + 12] + br * h1[i + 8]  - bi * h1[i + 12];
            y[i + 12] += ar * h0[i + 12] + ai * h0[i + 8]  + br * h1[i + 12] + bi * h1[i + 8];
        }
#endif
    }
}

/* ---- kernel ---------------------------------------------------------------- */
static float *align64(void *p) { return (float *)(((uintptr_t)p + 63) & ~(uintptr_t)63); }

CvKernel *cv_kernel(const float *l, const float *r, int frames) {
    tables();
    if (frames < 0) frames = 0;
    int parts = (frames + P - 1) / P;
    CvKernel *k = malloc(sizeof *k + (size_t)parts * HF * sizeof(float) + 64);
    if (!k) return NULL;
    k->frames = frames; k->parts = parts; k->h = align64(k + 1);
    float x[N], zero[N], re[N], im[N];
    memset(zero, 0, sizeof zero);
    for (int j = 0; j < parts; j++)
        for (int ear = 0; ear < 2; ear++) {
            const float *src = (ear ? r : l) + j * P;
            int n = frames - j * P < P ? frames - j * P : P;
            memset(x, 0, sizeof x);       /* the part, then silence */
            for (int i = 0; i < n; i++)
                x[i] = fabsf(src[i]) < TINY ? 0 : src[i] * (1.f / N);   /* the inverse FFT's 1/N */
            fft(x, zero, re, im);
            to_blocks(k->h + (size_t)j * HF + 8 * ear, 16, re, im);
        }
    return k;
}

void cv_kernel_free(CvKernel *k) { free(k); }
int  cv_kernel_frames(const CvKernel *k) { return k->frames; }

/* ---- stream ---------------------------------------------------------------- */
Conv *conv_new(int max_frames) {
    tables();
    int parts = max_frames > P ? (max_frames + P - 1) / P : 1;
    Conv *c = calloc(1, sizeof *c + (size_t)parts * (XF * sizeof(float) + 1) + 64);
    if (!c) return NULL;
    c->parts = parts;
    c->x = align64(c + 1);
    c->loud = (unsigned char *)(c->x + (size_t)parts * XF);
    return c;
}

void conv_free(Conv *c) { free(c); }

void conv_reset(Conv *c) {                /* old spectra stay, `have` hides them */
    c->have = c->pos = c->fade = 0;
    c->done = NULL;
    memset(c->in, 0, sizeof c->in);
    memset(c->out, 0, sizeof c->out);
}

/* the next P output frames of the history through k */
static void synth(Conv *c, const CvKernel *k, float *out_lr) {
    int parts = !k ? 0 : k->parts < c->have ? k->parts : c->have;
    const float *x0 = NULL, *h0 = NULL;
    int any = 0;
    memset(c->sum, 0, sizeof c->sum);
    for (int j = 0, slot = c->head; j < parts; j++, slot = slot ? slot - 1 : c->parts - 1) {
        if (!c->loud[slot]) continue;
        const float *x = c->x + (size_t)slot * XF, *h = k->h + (size_t)j * HF;
        any = 1;
        if (!x0) { x0 = x; h0 = h; continue; }
        mac2(c->sum, x0, h0, x, h);
        x0 = NULL;
    }
    if (x0) mac2(c->sum, x0, h0, g_zero, g_zero);
    if (!any) { memset(out_lr, 0, 2 * P * sizeof *out_lr); return; }

    /* L + i * R over all N bins; both are spectra of real signals */
    for (int b = 0; b <= P; b++) {
        const float *y = c->sum + 16 * (b / 4) + b % 4;
        float lr = y[0], li = y[4], rr = y[8], ri = y[12];
        c->zr[b] = lr - ri; c->zi[b] = li + rr;
        if (b > 0 && b < P) { c->zr[N - b] = lr + ri; c->zi[N - b] = rr - li; }
    }
    fft(c->zi, c->zr, c->ti, c->tr);      /* inverse */
    for (int i = 0; i < P; i++) { out_lr[2 * i] = c->tr[P + i]; out_lr[2 * i + 1] = c->ti[P + i]; }
}

/* a part is full: take its spectrum and work out the next output block */
static int part(Conv *c, const CvKernel *k, const CvKernel *next) {
    c->head = c->head + 1 < c->parts ? c->head + 1 : 0;
    if (c->have < c->parts) c->have++;
    int loud = 0;
    for (int i = 0; i < N; i++) loud |= c->in[i] != 0;
    c->loud[c->head] = (unsigned char)loud;
    if (loud) {
        fft(c->in, g_zero, c->tr, c->ti);
        to_blocks(c->x + (size_t)c->head * XF, 8, c->tr, c->ti);
    }
    memcpy(c->in, c->in + P, P * sizeof *c->in);

    if (!next || next == c->done) {
        if (!next) { c->done = NULL; c->fade = 0; }
        synth(c, next ? next : k, c->out);
        return 0;
    }
    synth(c, k, c->wet[0]);
    synth(c, next, c->wet[1]);
    for (int i = 0; i < 2 * P; i++) {
        float w = (float)(c->fade * P + i / 2 + 1) * (1.f / (2 * P));
        c->out[i] = c->wet[0][i] + w * (c->wet[1][i] - c->wet[0][i]);
    }
    if (++c->fade < 2) return 0;
    c->fade = 0;
    c->done = next;
    return 1;
}

int conv_run(Conv *c, const CvKernel *k, const CvKernel *next, const float *in, float *out_lr, int n) {
    int arrived = 0;
    while (n > 0) {
        int m = P - c->pos < n ? P - c->pos : n;
        float *to = c->in + P + c->pos;
        for (int i = 0; i < m; i++) to[i] = fabsf(in[i]) < TINY ? 0 : in[i];
        memcpy(out_lr, c->out + 2 * c->pos, (size_t)m * 2 * sizeof *out_lr);
        c->pos += m; in += m; out_lr += 2 * m; n -= m;
        if (c->pos == P) { arrived |= part(c, k, next); c->pos = 0; }
    }
    return arrived;
}
