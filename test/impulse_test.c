/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* The calculated impulses (src/impulse.c): their shapes, and the two loudness
 * rules checked from outside, with pink noise through the real convolution and
 * with a much finer spectrum than imp_level itself takes. No SDL. */
#include "../src/impulse.h"
#include "../src/convolve.h"
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define PI    3.14159265358979323846
#define LIMIT 12.1                        /* dB, highest magnitude */
#define BUILTIN 1.0                       /* dB, pink noise */
#define SPEC  (1 << 20)                   /* bins of the check: 21 and more per resolution step */
#define NOISE (1 << 18)                   /* one period of the pink noise */

static unsigned g_rnd = 7;
static double rnd(void) {                 /* 0 .. 1 */
    g_rnd ^= g_rnd << 13; g_rnd ^= g_rnd >> 17; g_rnd ^= g_rnd << 5;
    return g_rnd / 4294967296.0;
}

static void fft(double *re, double *im, int n) {
    for (int i = 1, j = 0; i < n; i++) {
        int b = n >> 1;
        for (; j & b; b >>= 1) j ^= b;
        j |= b;
        if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    double *w = malloc((size_t)n * sizeof *w);
    assert(w);
    for (int i = 0; i < n / 2; i++) { w[2 * i] = cos(-2 * PI * i / n); w[2 * i + 1] = sin(-2 * PI * i / n); }
    for (int h = 1; h < n; h <<= 1)
        for (int s = 0; s < n; s += 2 * h)
            for (int j = 0; j < h; j++) {
                double wr = w[2 * j * (n / 2 / h)], wi = w[2 * j * (n / 2 / h) + 1];
                double tr = re[s + j + h] * wr - im[s + j + h] * wi, ti = re[s + j + h] * wi + im[s + j + h] * wr;
                re[s + j + h] = re[s + j] - tr; im[s + j + h] = im[s + j] - ti;
                re[s + j] += tr; im[s + j] += ti;
            }
    free(w);
}

/* highest magnitude of either channel, dB */
static double highest(const Impulse *m) {
    double *re = malloc(SPEC * sizeof *re), *im = malloc(SPEC * sizeof *im), top = 0;
    assert(re && im && m->frames < SPEC);
    for (int ch = 0; ch < 2; ch++) {
        const float *x = ch ? m->r : m->l;
        for (int i = 0; i < SPEC; i++) { re[i] = i < m->frames ? x[i] : 0; im[i] = 0; }
        fft(re, im, SPEC);
        for (int i = 0; i <= SPEC / 2; i++) if (hypot(re[i], im[i]) > top) top = hypot(re[i], im[i]);
    }
    free(re); free(im);
    return 20 * log10(top);
}

/* pink noise, 20 Hz .. 20 kHz, exactly periodic: equal power in equal octaves */
static float *pink(int rate) {
    double *re = calloc(NOISE, sizeof *re), *im = calloc(NOISE, sizeof *im), e = 0;
    float *x = malloc(NOISE * sizeof *x);
    assert(re && im && x);
    for (int k = 1; k < NOISE / 2; k++) {
        double f = (double)k * rate / NOISE;
        if (f < 20 || f > 20000) continue;
        double p = 2 * PI * rnd(), a = 1 / sqrt(f);
        re[k] = a * cos(p); im[k] = a * sin(p);
        re[NOISE - k] = re[k]; im[NOISE - k] = -im[k];
    }
    fft(re, im, NOISE);
    for (int i = 0; i < NOISE; i++) e += re[i] * re[i];
    for (int i = 0; i < NOISE; i++) x[i] = (float)(re[i] * .1 / sqrt(e / NOISE));
    free(re); free(im);
    return x;
}

/* how much louder pink noise comes out of the convolution, mean of both ears, dB */
static double pink_gain(const Impulse *m, int rate) {
    float *x = pink(rate), out[2 * 512];
    CvKernel *k = cv_kernel(m->l, m->r, m->frames);
    Conv *c = conv_new(m->frames);
    assert(k && c);
    int warm = (m->frames + CV_PART + 511) / 512 * 512;      /* until the tail is full */
    double in = 0, o = 0;
    for (int t = 0; t < warm + NOISE; t += 512) {
        float block[512];
        for (int i = 0; i < 512; i++) block[i] = x[(t + i) % NOISE];
        conv_run(c, k, NULL, block, out, 512);
        if (t < warm) continue;
        for (int i = 0; i < 512; i++) {
            in += (double)block[i] * block[i];
            o += ((double)out[2 * i] * out[2 * i] + (double)out[2 * i + 1] * out[2 * i + 1]) / 2;
        }
    }
    conv_free(c); cv_kernel_free(k); free(x);
    return 10 * log10(o / in);
}

/* both loudness rules */
static void loudness(const char *name, const Impulse *m, int rate) {
    double top = highest(m), lv = pink_gain(m, rate);
    printf("  %-12s %6d frames  pink %+6.2f dB  highest %+6.2f dB\n", name, m->frames, lv, top);
    assert(top <= LIMIT);                 /* tone_limit: wins over the other rule */
    /* pink_level. The rule lets the tone limit make a sound quieter; the built-in
     * ones are made so that it hardly has to, so they are held to 1 dB */
    assert(fabs(lv) <= BUILTIN);
}

static double energy(const Impulse *m, int from, int n) {
    double e = 0;
    for (int i = from; i < from + n; i++) if (i >= 0 && i < m->frames) e += (double)m->l[i] * m->l[i] + (double)m->r[i] * m->r[i];
    return e;
}

static void sound(const Impulse *m, int rate) {
    assert(m->l && m->r && m->frames > 0 && m->frames <= rate);
    for (int i = 0; i < m->frames; i++) assert(isfinite(m->l[i]) && isfinite(m->r[i]));
    assert(memcmp(m->l, m->r, (size_t)m->frames * sizeof *m->l));
}

static void same(const Impulse *a, const Impulse *b) {
    assert(a->frames == b->frames);
    assert(!memcmp(a->l, b->l, (size_t)a->frames * sizeof *a->l));
    assert(!memcmp(a->r, b->r, (size_t)a->frames * sizeof *a->r));
}

static double ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static void swell_frames(void) {
    assert(imp_swell_frames(120, 1, 44100) == 22050);
    assert(imp_swell_frames(100, 2, 44100) == 26460);
    assert(imp_swell_frames(0, 1, 44100) == 22050);
    assert(imp_swell_frames(-1, 1, 44100) == 22050);
    assert(imp_swell_frames(50, 1, 44100) == 26460);
    assert(abs(imp_swell_frames(174, .5f, 44100) - 7603) <= 1);
    assert(imp_swell_frames(60, 1, 48000) == 48000);      /* 1 s is allowed */
}

static void swell(int rate, double bpm, float beats) {
    int frames = imp_swell_frames(bpm, beats, rate), end = frames - CV_PART, w = rate / 50, at = 0;
    int stop = end + 3 * rate / 1000;                     /* closed 3 ms after the beat */
    Impulse m, again;
    double t0 = ms();
    int ok = imp_swell(&m, rate, frames);
    double t1 = ms();
    int ok2 = imp_swell(&again, rate, frames);
    assert(ok && ok2);
    sound(&m, rate); same(&m, &again);
    printf("  (made in %.1f ms)\n", t1 - t0);
    loudness("swell", &m, rate);

    double best = 0;                                      /* the highest window, any position */
    for (int i = 0; i + w <= m.frames; i++) {
        double e = energy(&m, i, w);
        if (e > best) { best = e; at = i + w; }
    }
    assert(abs(at - end) <= rate / 200);
    assert(m.frames == stop && m.l[stop - 1] == 0 && m.r[stop - 1] == 0);
    assert(fabsf(m.l[end]) + fabsf(m.r[end]) > 0);        /* still sounding at the beat */
    /* rising, window by window (counted back from the end), smoothed over 3 */
    int n = end / w;
    double prev = -999;
    for (int j = n - 3; j >= 0; j--) {                    /* j windows before the end */
        double e = energy(&m, end - (j + 3) * w, 3 * w), db = 10 * log10(e + 1e-30);
        assert(db >= prev - 1);
        prev = db;
    }
    assert(10 * log10(energy(&m, end - w, w) / (energy(&m, end - n * w, w) + 1e-30)) > 20);
    imp_free(&m); imp_free(&again);
    assert(!m.l && !m.frames);
}

static void burst(int rate, float secs) {
    Impulse m, again;
    double t0 = ms();
    int ok = imp_burst(&m, rate, secs);
    double t1 = ms();
    int ok2 = imp_burst(&again, rate, secs);
    assert(ok && ok2);
    sound(&m, rate); same(&m, &again);
    printf("  (made in %.1f ms)\n", t1 - t0);
    loudness("burst", &m, rate);
    int w = rate / 50, n = (int)(secs * rate);
    double lo = 1e30, hi = 0, mean = energy(&m, 0, n) / (2. * n);
    for (int i = 0; i + w <= n; i += w) {
        double e = energy(&m, i, w);
        if (e < lo) lo = e;
        if (e > hi) hi = e;
    }
    double e = energy(&m, n - w, w);                      /* the very end of the set time */
    if (e < lo) lo = e;
    if (e > hi) hi = e;
    assert(10 * log10(hi / lo) <= 3);
    for (int i = n + rate / 100; i < m.frames; i++)
        assert((double)m.l[i] * m.l[i] <= mean * 1e-4 && (double)m.r[i] * m.r[i] <= mean * 1e-4);
    assert(m.l[m.frames - 1] == 0 && m.r[m.frames - 1] == 0 && m.frames <= n + rate / 200 + 1);
    imp_free(&m); imp_free(&again);
}

static double corr(const float *a, int na, const float *b, int nb) {
    double ab = 0, aa = 0, bb = 0;
    for (int i = 0; i < na || i < nb; i++) {
        double x = i < na ? a[i] : 0, y = i < nb ? b[i] : 0;
        ab += x * y; aa += x * x; bb += y * y;
    }
    return ab / sqrt(aa * bb);
}

static void objects(int rate) {
    static const char *const NAME[NIMPOBJ] = { "spring", "plate", "pipe", "can" };
    Impulse m[NIMPOBJ], again;
    for (int o = 0; o < NIMPOBJ; o++) {
        double t0 = ms();
        int ok = imp_object(&m[o], rate, o);
        double t1 = ms();
        int ok2 = imp_object(&again, rate, o);
        assert(ok && ok2);
        sound(&m[o], rate); same(&m[o], &again);
        printf("  (made in %.1f ms)\n", t1 - t0);
        loudness(NAME[o], &m[o], rate);
        assert(fabs(corr(m[o].l, m[o].frames, m[o].r, m[o].frames)) < .9);
        assert(m[o].l[m[o].frames - 1] == 0 && m[o].r[m[o].frames - 1] == 0);
        imp_free(&again);
    }
    for (int a = 0; a < NIMPOBJ; a++)
        for (int b = a + 1; b < NIMPOBJ; b++) {
            assert(fabs(corr(m[a].l, m[a].frames, m[b].l, m[b].frames)) < .5);
            assert(fabs(corr(m[a].r, m[a].frames, m[b].r, m[b].frames)) < .5);
        }
    for (int o = 0; o < NIMPOBJ; o++) imp_free(&m[o]);
}

/* samples no sound has (a damaged float file): whatever comes in, what leaves
 * imp_level is finite and within the limit */
static void damaged(int rate) {
    static float l[4800], r[4800];
    static const float BAD[] = { NAN, INFINITY, -INFINITY, 1e30f, FLT_MAX };
    for (int j = 0; j < 7; j++) {
        for (int i = 0; i < 4800; i++) l[i] = r[i] = j == 5 ? 1e30f : j == 6 ? (i & 1 ? -FLT_MAX : FLT_MAX) : 100;
        if (j < 5) (j & 1 ? r : l)[1234] = BAD[j];
        Impulse m = { l, r, 4800 };
        imp_level(&m, rate);
        for (int i = 0; i < 4800; i++) assert(isfinite(l[i]) && isfinite(r[i]));
        double top = highest(&m);
        printf("  damaged %d: highest %+.2f dB\n", j, top);
        assert(top <= LIMIT);
    }
}

/* a resonance as sharp as they come (a user's file): the tone limit wins */
static void tone_limit(int rate) {
    static float l[48000], r[48000];
    for (int i = 0; i < rate; i++) {
        l[i] = (float)(exp(-3.0 * i / rate) * sin(2 * PI * 60 * i / rate));
        r[i] = .5f * l[i];
    }
    Impulse m = { l, r, rate };
    imp_level(&m, rate);
    double top = highest(&m);
    printf("  60 Hz sine: highest %+.2f dB\n", top);
    assert(top <= LIMIT && top > 11.8);
    assert(fabsf(r[1000] - .5f * l[1000]) < 1e-6f);       /* one gain for both ears */

    /* and between two bins of any FFT size that is a power of two */
    for (int i = 0; i < rate; i++) l[i] = r[i] = (float)sin(2 * PI * 1000.0917 * i / rate);
    imp_level(&m, rate);
    top = highest(&m);
    printf("  held 1000.09 Hz: highest %+.2f dB\n", top);
    assert(top <= LIMIT && top > 11.8);

    memset(l, 0, sizeof l); memset(r, 0, sizeof r);       /* silence stays silence */
    imp_level(&m, rate);
    for (int i = 0; i < rate; i++) assert(l[i] == 0 && r[i] == 0);
}

int main(void) {
    static const int RATE[] = { 44100, 48000 };
    setvbuf(stdout, NULL, _IOLBF, 0);      /* keep the figures when a check fails */
    swell_frames();
    for (int i = 0; i < 2; i++) {
        int rate = RATE[i];
        printf("%d Hz\n", rate);
        swell(rate, 120, 1);
        swell(rate, 174, .5f);
        swell(rate, 60, 1);
        burst(rate, .15f); burst(rate, .25f); burst(rate, .4f);
        objects(rate);
        tone_limit(rate);
        damaged(rate);
    }
    puts("impulse_test: ok");
    return 0;
}
