/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* Partitioned convolution (src/convolve.c) against a direct O(n^2) sum:
 * same result delayed by CV_PART, whatever the block sizes; exact silence
 * after a reset; a change of impulse without a click. No SDL. */
#include "../src/convolve.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INLEN 8192                        /* samples of real input, then silence */

static unsigned g_rnd = 1;
static float rnd(void) {                  /* -1 .. 1 */
    g_rnd ^= g_rnd << 13; g_rnd ^= g_rnd >> 17; g_rnd ^= g_rnd << 5;
    return (float)g_rnd / 2147483648.f - 1.f;
}
static float *zeros(int n) { float *p = calloc((size_t)n, sizeof *p); assert(p); return p; }

typedef struct { float *l, *r; int n; CvKernel *k; } Imp;
static Imp imp_new(int n) {               /* noise that dies away, like a room */
    Imp h = { zeros(n), zeros(n), n, NULL };
    for (int i = 0; i < n; i++) {
        float e = expf(-4.f * i / n) / sqrtf(n * .1f + 1.f);
        h.l[i] = e * rnd(); h.r[i] = e * rnd();
    }
    h.k = cv_kernel(h.l, h.r, n);
    assert(h.k && cv_kernel_frames(h.k) == n);
    return h;
}
static void imp_free(Imp *h) { free(h->l); free(h->r); cv_kernel_free(h->k); }

/* what conv_run has to give: the direct sum, CV_PART samples late */
static float *direct(const float *in, int len, const Imp *h) {
    float *o = zeros(2 * len);
    for (int t = CV_PART; t < len; t++) {
        int s = t - CV_PART;
        double l = 0, r = 0;
        for (int i = 0; i < h->n && i <= s; i++) {
            l += (double)in[s - i] * h->l[i];
            r += (double)in[s - i] * h->r[i];
        }
        o[2 * t] = (float)l; o[2 * t + 1] = (float)r;
    }
    return o;
}

/* feed `len` samples in blocks of n (0: a random 1 .. 700 each time) */
static void run(Conv *c, const CvKernel *k, const float *in, float *out, int len, int n) {
    for (int t = 0; t < len;) {
        int m = n ? n : 1 + (int)((rnd() + 1.f) * 349.5f);
        if (m > 700 && !n) m = 700;
        if (m > len - t) m = len - t;
        assert(conv_run(c, k, NULL, in + t, out + 2 * t, m) == 0);
        t += m;
    }
}

static void against_direct(int frames) {
    Imp h = imp_new(frames);
    int len = INLEN + frames + 2 * CV_PART;
    float *in = zeros(len);
    for (int i = 0; i < INLEN; i++) in[i] = rnd();
    float *ref = direct(in, len, &h);
    float peak = 0;
    for (int i = 0; i < 2 * len; i++) if (fabsf(ref[i]) > peak) peak = fabsf(ref[i]);
    assert(peak > 0.01f);

    static const int N[] = { 64, 512, 2048, 0 };
    float *first = zeros(2 * len), *out = zeros(2 * len);
    Conv *c = conv_new(frames);
    assert(c);
    for (int j = 0; j < 4; j++) {
        conv_reset(c);                    /* a used convolver starts like a new one */
        float *o = j ? out : first;
        run(c, h.k, in, o, len, N[j]);
        float worst = 0;
        for (int i = 0; i < 2 * len; i++) if (fabsf(o[i] - ref[i]) > worst) worst = fabsf(o[i] - ref[i]);
        if (j == 0) printf("impulse %5d: largest error %.2g of the peak\n", frames, worst / peak);
        assert(worst < 1e-4f * peak);
        if (j) assert(!memcmp(o, first, (size_t)len * 2 * sizeof *o));
    }
    conv_free(c);
    free(in); free(ref); free(first); free(out); imp_free(&h);
}

/* after a reset nothing of the old input is left; decayed input ends in zeros */
static void silence_and_denormals(void) {
    Imp h = imp_new(6000);
    int len = 20000;
    float *in = zeros(len), *out = zeros(2 * len);
    Conv *c = conv_new(6000);
    for (int i = 0; i < len; i++) in[i] = rnd();
    run(c, h.k, in, out, len - 100, 512); /* stops in the middle of a part */
    conv_reset(c);
    memset(in, 0, (size_t)len * sizeof *in);
    run(c, h.k, in, out, len, 300);
    for (int i = 0; i < 2 * len; i++) assert(out[i] == 0.f);

    for (int i = 0; i < len; i++) in[i] = 1e-30f * rnd();         /* decayed, not zero */
    in[0] = 1e-41f;                                               /* a denormal */
    run(c, h.k, in, out, len, 512);
    for (int i = 0; i < 2 * len; i++) assert(out[i] == 0.f);

    float g = 1;                                                  /* a long fade into the denormals */
    for (int i = 0; i < len; i++, g *= .99f) in[i] = g * rnd();
    run(c, h.k, in, out, len, 512);
    for (int i = 0; i < 2 * len; i++) assert(out[i] == 0.f || fpclassify(out[i]) == FP_NORMAL);
    for (int i = 2 * (len - 2000); i < 2 * len; i++) assert(out[i] == 0.f);

    conv_free(c); free(in); free(out); imp_free(&h);
}

static float max_step(const float *o, int from, int to) {
    float m = 0;
    for (int t = from; t < to; t++)
        for (int ch = 0; ch < 2; ch++) {
            float d = fabsf(o[2 * t + ch] - o[2 * (t - 1) + ch]);
            if (d > m) m = d;
        }
    return m;
}

/* k -> next in a stream: two parts of cross-fade, one "arrived" */
static void change(int fk, int fnext, int block, int keep_passing) {
    Imp a = imp_new(fk), b = imp_new(fnext);
    const int len = 40 * CV_PART, start = 20 * CV_PART;
    float *in = zeros(len), *oa = zeros(2 * len), *ob = zeros(2 * len), *o = zeros(2 * len);
    for (int i = 0; i < len; i++) in[i] = .5f * sinf(i * .14f) + .1f * rnd();

    Conv *c = conv_new(44100);            /* longer than both: the unused parts stay out */
    run(c, a.k, in, oa, len, 512);
    conv_reset(c);
    run(c, b.k, in, ob, len, 512);
    conv_reset(c);

    const CvKernel *k = a.k, *next = NULL;
    int arrived = 0;
    for (int t = 0; t < len;) {
        int m = block ? block : 1 + (int)((rnd() + 1.f) * 300.f);
        if (t < start && t + m > start) m = start - t;
        if (m > len - t) m = len - t;
        if (t == start) next = b.k;
        if (conv_run(c, k, next, in + t, o + 2 * t, m)) {
            arrived++;
            assert(next == b.k && t + m >= start + 2 * CV_PART);
            if (!keep_passing) { k = b.k; next = NULL; }
        }
        t += m;
    }
    assert(arrived == 1);

    /* the change is asked for at `start`; the part being filled then is worked
     * out when it is full and heard CV_PART later: there the fade begins */
    int f0 = start + CV_PART, f1 = f0 + 2 * CV_PART;
    float peak = 0;
    for (int i = 2 * f0; i < 2 * f1; i++) {
        if (fabsf(oa[i]) > peak) peak = fabsf(oa[i]);
        if (fabsf(ob[i]) > peak) peak = fabsf(ob[i]);
    }
    for (int t = 0; t < len; t++)
        for (int ch = 0; ch < 2; ch++) {
            int i = 2 * t + ch;
            float w = t < f0 ? 0 : t >= f1 ? 1 : (t - f0 + 1) / (2.f * CV_PART);
            assert(fabsf(o[i] - (oa[i] + w * (ob[i] - oa[i]))) < 1e-5f * peak);
        }
    float sa = max_step(oa, f0, f1 + 1), sb = max_step(ob, f0, f1 + 1);
    assert(max_step(o, f0, f1 + 1) <= 1.1f * (sa > sb ? sa : sb));

    conv_free(c); free(in); free(oa); free(ob); free(o); imp_free(&a); imp_free(&b);
}

/* no impulse is silence, but the input is remembered for the one that comes */
static void from_nothing(void) {
    Imp h = imp_new(3000);
    const int len = 20 * CV_PART, start = 10 * CV_PART;
    float *in = zeros(len), *ref = zeros(2 * len), *o = zeros(2 * len);
    for (int i = 0; i < len; i++) in[i] = rnd();
    Conv *c = conv_new(3000);
    run(c, h.k, in, ref, len, 512);
    conv_reset(c);
    run(c, NULL, in, o, start, 512);
    for (int i = 0; i < 2 * start; i++) assert(o[i] == 0.f);
    int arrived = 0;
    for (int t = start; t < len; t += 512)
        arrived += conv_run(c, NULL, h.k, in + t, o + 2 * t, 512);
    assert(arrived == 1);
    for (int i = 2 * (start + 3 * CV_PART); i < 2 * len; i++) assert(o[i] == ref[i]);
    assert(conv_run(c, h.k, NULL, in, o, 0) == 0);
    conv_free(c); free(in); free(ref); free(o); imp_free(&h);
}

int main(void) {
    static const int F[] = { 1, 511, 512, 513, 6000, 44100 };
    for (int i = 0; i < 6; i++) against_direct(F[i]);
    silence_and_denormals();
    change(6000, 6000, 512, 0);
    change(513, 20000, 0, 0);             /* random blocks, different lengths */
    change(20000, 1, 2048, 1);            /* a caller that goes on asking */
    from_nothing();
    puts("convolve_test: ok");
    return 0;
}
