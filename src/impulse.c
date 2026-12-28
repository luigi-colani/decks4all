/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* The impulses of SWELL, BURST and IMP-RESPONSE, made from noise, decaying sines and
 * all-pass chains. The random numbers start from a fixed seed, so a sound is
 * the same every time.
 *
 * SWELL   noise, filtered like a reverb, rising by 40 dB and more, closed within 2 ms,
 *         3 ms after the beat
 * BURST   the same noise, level, closed within 5 ms
 * SPRING  three echo loops full of all-passes: every echo is a longer chirp
 * PLATE   200 decaying sines, spread unevenly up to 9 kHz
 * PIPE    the harmonics of 110 Hz, the odd ones stronger: a hollow tone
 * CAN     short, broad resonances from 400 Hz to 3 kHz
 * a file  the first second of its sound, the rate converted by windowed sinc
 *
 * Loudness (level): from the spectrum of the finished impulse, pink noise comes
 * out as loud as it went in, unless that lifted a single tone by more than
 * 12 dB; then the 12 dB win and the sound is quieter. */
#include "impulse.h"
#include "convolve.h"
#include "fxparam.h"
#include "../third_party/dr_wav.h"       /* implementation in third.c */
#include <errno.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define PI    3.14159265358979323846
#define LIMIT 3.981                       /* 12 dB */

static float noise(uint32_t *s) {         /* -1 .. 1 */
    *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5;
    return (float)*s / 2147483648.f - 1.f;
}
static float unit(uint32_t *s) { return .5f * noise(s) + .5f; }

/* two-pole Butterworth low-pass or high-pass, over a whole buffer */
static void filter(float *x, int n, double hz, int rate, int high) {
    double w = 2 * PI * hz / rate, c = cos(w), al = sin(w) / sqrt(2), a0 = 1 + al;
    float b1 = (float)((high ? -(1 + c) : 1 - c) / a0), b0 = (float)(fabs(b1) / 2);
    float a1 = (float)(-2 * c / a0), a2 = (float)((1 - al) / a0), s1 = 0, s2 = 0;
    for (int i = 0; i < n; i++) {
        float in = x[i], out = b0 * in + s1;
        s1 = b1 * in - a1 * out + s2;
        s2 = b0 * in - a2 * out;
        x[i] = out;
    }
}

/* the last `len` samples down to exact zero */
static void fade_out(Impulse *m, int len) {
    if (len > m->frames) len = m->frames;
    for (int i = 0; i < len; i++) {
        float g = len > 1 ? (float)i / (len - 1) : 0;
        m->l[m->frames - 1 - i] *= g; m->r[m->frames - 1 - i] *= g;
    }
}

static int make(Impulse *m, int frames) { /* silence to add to */
    m->l = calloc(2 * (size_t)frames, sizeof *m->l);
    m->r = m->l ? m->l + frames : NULL;
    m->frames = m->l ? frames : 0;
    return m->l != NULL;
}

void imp_free(Impulse *m) {
    free(m->l);
    m->l = m->r = NULL; m->frames = 0;
}

/* ---- loudness ---------------------------------------------------------------- */
/* complex FFT in place; w holds cos, -sin of the stage of half-length h at h .. 2h-1 */
static void fft(float *re, float *im, const float *wr, const float *wi, int n) {
    for (int i = 1, j = 0; i < n; i++) {
        int b = n >> 1;
        for (; j & b; b >>= 1) j ^= b;
        j |= b;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int h = 1; h < n; h <<= 1)
        for (int s = 0; s < n; s += 2 * h)
            for (int j = 0; j < h; j++) {
                float *ar = re + s + j, *ai = im + s + j;
                float tr = ar[h] * wr[h + j] - ai[h] * wi[h + j], ti = ar[h] * wi[h + j] + ai[h] * wr[h + j];
                ar[h] = *ar - tr; ai[h] = *ai - ti;
                *ar += tr; *ai += ti;
            }
}

/* highest value of the power spectrum p[0 .. half], also between its bins: a
 * parabola through the logarithms around each high local maximum */
static double highest(const float *p, int half, double top) {
    for (int k = 0; k <= half; k++) {
        double b = p[k], a = p[k ? k - 1 : 1], c = p[k < half ? k + 1 : half - 1];
        if (b < .5 * top || b < a || b < c) continue;
        if (b > top) top = b;
        if (a <= 0 || c <= 0) continue;
        double la = log(a), lb = log(b), lc = log(c), bend = la - 2 * lb + lc;
        if (bend < 0) top = fmax(top, exp(lb - (la - lc) * (la - lc) / (8 * bend)));
    }
    return top;
}

/* a damaged float file may hold anything. NaN or infinity would turn the whole
 * spectrum into NaN, which looks like silence, and huge samples would overflow
 * it: the first become 0, and a huge impulse is brought down to 1 beforehand
 * (not the others, so that their rounding stays what it was) */
static void tame(Impulse *m) {
    float peak = 0;
    for (int ch = 0; ch < 2; ch++) {
        float *x = ch ? m->r : m->l;
        for (int i = 0; i < m->frames; i++) {
            if (!isfinite(x[i])) x[i] = 0;
            peak = fmaxf(peak, fabsf(x[i]));
        }
    }
    if (peak <= 1e6f) return;
    for (int i = 0; i < m->frames; i++) { m->l[i] /= peak; m->r[i] /= peak; }
}

static int level(Impulse *m, int rate) {
    tame(m);
    /* 4 times the impulse or more, so that no resonance hides between two bins;
     * 65536 or more, so that the low end of the pink noise is finely weighed */
    int n = 1 << 16;
    while (n < 4 * m->frames) n <<= 1;
    int half = n / 2;
    float *re = calloc(4 * (size_t)n + 2 * (size_t)(half + 1), sizeof *re);
    if (!re) return 0;
    float *im = re + n, *wr = im + n, *wi = wr + n, *pl = wi + n, *pr = pl + half + 1;
    for (int j = 0; j < half; j++) {
        wr[half + j] = (float)cos(PI * j / half); wi[half + j] = (float)-sin(PI * j / half);
    }
    for (int h = half / 2; h; h /= 2)
        for (int j = 0; j < h; j++) { wr[h + j] = wr[2 * h + 2 * j]; wi[h + j] = wi[2 * h + 2 * j]; }
    memcpy(re, m->l, (size_t)m->frames * sizeof *re);     /* L + i * R in one go */
    memcpy(im, m->r, (size_t)m->frames * sizeof *im);
    fft(re, im, wr, wi, n);

    double sum = 0, weight = 0;
    for (int k = 0; k <= half; k++) {
        int j = (n - k) & (n - 1);
        float ar = re[k] + re[j], ai = im[k] - im[j], br = im[k] + im[j], bi = re[j] - re[k];
        pl[k] = .25f * (ar * ar + ai * ai);
        pr[k] = .25f * (br * br + bi * bi);
        double hz = (double)k * rate / n;
        if (hz < 20 || hz > 20000) continue;
        sum += .5 * ((double)pl[k] + pr[k]) / k;          /* pink: power falls as 1/f */
        weight += 1.0 / k;
    }
    double top = highest(pr, half, highest(pl, half, 0));
    if (top > 0) {                                        /* silence stays silence */
        double g = LIMIT / sqrt(top);
        if (sum > 0) g = fmin(g, sqrt(weight / sum));
        for (int i = 0; i < m->frames; i++) { m->l[i] *= (float)g; m->r[i] *= (float)g; }
    }
    free(re);
    return 1;
}

void imp_level(Impulse *m, int rate) {
    if (level(m, rate)) return;
    /* unlevelled it could be painfully loud */
    memset(m->l, 0, (size_t)m->frames * sizeof *m->l);
    memset(m->r, 0, (size_t)m->frames * sizeof *m->r);
}

static int finish(Impulse *m, int rate) {
    if (level(m, rate)) return 1;
    imp_free(m);
    return 0;
}

/* ---- SWELL and BURST --------------------------------------------------------- */
static void reverb_noise(Impulse *m, int rate, uint32_t seed) {
    for (int ch = 0; ch < 2; ch++) {
        float *x = ch ? m->r : m->l;
        for (int i = 0; i < m->frames; i++) x[i] = noise(&seed);
        filter(x, m->frames, 100, rate, 1);               /* no rumble, no hiss */
        filter(x, m->frames, 9000, rate, 0);
    }
}

int imp_swell_frames(double bpm, float beats, int rate) {
    if (!(bpm >= 1)) bpm = 120;
    double secs = beats * 60.0 / bpm;
    /* A little over 1 s counts as 1 s: 2 beats at 120 BPM are exactly that, and
     * a synced or analysed tempo lies a hair to either side. The convolver still
     * takes it: imp_swell cuts CV_PART (512) off and adds only 3 ms. */
    while (secs > 1.005) secs /= 2;
    return (int)(secs * rate + .5);
}

/* 40 dB up over the whole length, and 6 dB more in the last 30 ms: noise is
 * uneven, and without that push the loudest moment can come before the beat */
static void rise(Impulse *m, int rate) {
    int n = m->frames, push = rate * 3 / 100;
    for (int i = 0; i < n; i++) {
        float g = (float)pow(10, -2.0 * (n - 1 - i) / (n - 1));
        if (i >= n - push) g *= 1 + (float)(i - (n - push)) / push;
        m->l[i] *= g; m->r[i] *= g;
    }
}

int imp_swell(Impulse *m, int rate, int frames) {
    /* The convolver adds CV_PART. The end comes 3 ms after that, so that the
     * loudest moment, which lies before the close, is on the beat. */
    int close = rate / 500, n = frames - CV_PART + 3 * rate / 1000;
    if (n > rate) n = rate;
    if (n < 2 * close) n = 2 * close;
    if (!make(m, n)) return 0;
    reverb_noise(m, rate, 0x5e19);
    rise(m, rate);
    fade_out(m, close);                                   /* 2 ms */
    return finish(m, rate);
}

int imp_burst(Impulse *m, int rate, float secs) {
    int close = rate / 200, n = (int)(secs * rate + .5f) + close;
    if (n > rate) n = rate;
    if (n < close) n = close;
    if (!make(m, n)) return 0;
    reverb_noise(m, rate, 0xb005f);
    fade_out(m, close);
    return finish(m, rate);
}

/* ---- IMP-RESPONSE ------------------------------------------------------------------ */
/* a decaying sine added to both ears, each with its own level and phase */
static void mode(Impulse *m, int rate, double hz, double t60, double al, double pl, double ar, double pr) {
    double w = 2 * PI * hz / rate, d = pow(10, -3 / (t60 * rate));
    float c = (float)(d * cos(w)), s = (float)(d * sin(w)), x = 1, y = 0;
    float ls = (float)(al * cos(pl)), lc = (float)(al * sin(pl)), rs = (float)(ar * cos(pr)), rc = (float)(ar * sin(pr));
    for (int i = 0; i < m->frames; i++) {
        m->l[i] += ls * y + lc * x;
        m->r[i] += rs * y + rc * x;
        float t = c * x - s * y;
        y = s * x + c * y; x = t;
        if (x * x + y * y < 1e-12f) break;                /* -120 dB: no denormals */
    }
}

#define STAGES 60                         /* all-passes in one spring loop */
#define STRETCH 5                         /* z^-5: the chirp lies below rate / 10 */

/* One spring: an echo loop with a chain of all-passes in it, which lets the
 * low frequencies through sooner than the high ones. One echo time at a go,
 * so each stage runs over a whole stretch of samples. */
static int spring(float *out, int n, int rate, double secs, float a, int start) {
    int len = (int)(secs * rate);
    float *x = malloc((size_t)len * sizeof *x);
    if (!x) return 0;
    float st[STAGES][STRETCH] = { { 0 } };
    float fb = (float)pow(10, -3 * secs / .8);           /* rings for 0.8 s */
    for (int t = 0; t < n; t += len) {
        int m = n - t < len ? n - t : len;
        for (int i = 0; i < m; i++) x[i] = (t + i == start) + (t ? fb * out[t - len + i] : 0);
        for (int s = 0; s < STAGES; s++)
            for (int i = 0, k = t % STRETCH; i < m; i++) {
                float in = x[i], o = a * in + st[s][k];
                st[s][k] = in - a * o;
                x[i] = o;
                k = k + 1 < STRETCH ? k + 1 : 0;
            }
        memcpy(out + t, x, (size_t)m * sizeof *x);
    }
    free(x);
    filter(out, n, 4800, rate, 0);
    filter(out, n, 100, rate, 1);
    return 1;
}

static int springs(Impulse *m, int rate) {
    static const double SECS[3] = { .047, .057, .037 };
    static const float  A[3] = { .62f, .56f, .68f };
    static const float  L[3] = { 1, .7f, .25f }, R[3] = { .25f, -.7f, 1 };
    float *s = malloc((size_t)m->frames * sizeof *s);
    if (!s) return 0;
    for (int j = 0; j < 3; j++) {
        if (!spring(s, m->frames, rate, SECS[j], A[j], rate * j / 500)) { free(s); return 0; }
        for (int i = 0; i < m->frames; i++) { m->l[i] += L[j] * s[i]; m->r[i] += R[j] * s[i]; }
    }
    free(s);
    return 1;
}

static void plate(Impulse *m, int rate) {
    uint32_t seed = 0x97a7e;
    for (int k = 0; k < 200; k++) {
        double u = (k + unit(&seed)) / 200, hz = 140 * pow(9000 / 140.0, u);
        double a = pow(hz / 1000, .3) * (.6 + .4 * unit(&seed)), t60 = 1.3 - .7 * u;
        double pl = 2 * PI * unit(&seed), pr = 2 * PI * unit(&seed);
        mode(m, rate, hz, t60, a, pl, a, pr);
    }
}

static void tube(Impulse *m, int rate) {
    uint32_t seed = 0x919e;
    for (int k = 1; k <= 40; k++) {
        /* equal height at every resonance: what decays sooner starts louder */
        double t60 = .25 / (1 + k / 30.0), a = (k & 1 ? 1 : .35) * (1 + k / 30.0);
        double p = .5 * noise(&seed), q = p + 2 * noise(&seed);
        mode(m, rate, 110 * k, t60, a, p, a, q);
        mode(m, rate, 110.6 * k, t60, .25 * a, 0, -.25 * a, 0);   /* a little width */
    }
}

static void can(Impulse *m, int rate) {
    static const double HZ[] = { 430, 610, 790, 1020, 1180, 1390, 1710, 1960, 2350, 2720 };
    uint32_t seed = 0xca9;
    for (int k = 0; k < 10; k++) {
        double a = (k & 1 ? .7 : 1) * (.8 + .2 * unit(&seed));
        double pl = .6 * noise(&seed), pr = pl + 1.5 * noise(&seed);
        mode(m, rate, HZ[k], .07 - .003 * k, a, pl, a, pr);
    }
}

int imp_object(Impulse *m, int rate, int object) {
    static const float SECS[NIMPOBJ] = { 1, 1, .6f, .2f };
    if (object < 0 || object >= NIMPOBJ) object = IMP_SPRING;
    if (!make(m, (int)(SECS[object] * rate))) return 0;
    switch (object) {
    case IMP_SPRING: if (!springs(m, rate)) { imp_free(m); return 0; } break;
    case IMP_PLATE:  plate(m, rate); break;
    case IMP_PIPE:   tube(m, rate); break;
    default:         can(m, rate); break;
    }
    fade_out(m, m->frames / 8);
    return finish(m, rate);
}

/* ---- the user's own files ------------------------------------------------------ */
#define SEARCH 10                         /* s: a sound that starts later is not looked for */
#define CHUNK 1024                        /* frames read at a time */
#define ZEROS 16                          /* of the sinc, to each side */
#define STEPS 512                         /* of its table, from one zero to the next */

/* Reads the first SEARCH + 1 s (or the whole file), and takes the start of the
 * sound from the peak of all of that: a hiss before the hit is silence too,
 * however long it lasts. Then the second behind the start is used.
 * x: room for (SEARCH + 1) * sr + CHUNK + 1 stereo frames. The number of
 * frames used, from *start on; 0: nothing but silence. */
static int read_start(drwav *w, int sr, float *x, float *tmp, int *start, int *goes_on) {
    int ch = w->channels, have = 0, s = 0;
    float peak = 0;
    while (have < (SEARCH + 1) * sr + 1) {        /* one frame more: does it go on? */
        int got = (int)drwav_read_pcm_frames_f32(w, CHUNK, tmp);
        if (got <= 0) break;
        for (int i = 0; i < got; i++, have++)
            for (int c = 0; c < 2; c++) {
                float v = tmp[(size_t)i * ch + (c < ch ? c : 0)];
                if (!isfinite(v)) v = 0;             /* a damaged float file */
                x[2 * have + c] = v;
                peak = fmaxf(peak, fabsf(v));
            }
    }
    while (s < have && s < SEARCH * sr && !(fmaxf(fabsf(x[2 * s]), fabsf(x[2 * s + 1])) > peak * .001f)) s++;
    if (s >= have || s >= SEARCH * sr) return 0;
    *start = s;
    *goes_on = have - s > sr;
    return *goes_on ? sr : have - s;
}

/* one channel from `from` samples a second to `to`, by a sinc under a Blackman
 * window (table: ZEROS * STEPS + 1 values from the middle out). Going down it
 * also keeps out what the lower rate cannot hold: it cuts at 0.92 of that
 * rate's half, so that it is well shut just above the half. */
static void convert(const float *in, int n, int from, float *out, int m, int to, const float *table) {
    double step = (double)from / to, fc = to < from ? .92 * to / from : 1, half = ZEROS / fc;
    for (int i = 0; i < m; i++) {
        double t = i * step, sum = 0;
        int a = (int)ceil(t - half), b = (int)floor(t + half);
        for (int j = a < 0 ? 0 : a; j <= b && j < n; j++) {
            double u = fabs(t - j) * fc * STEPS;
            int k = (int)u;
            if (k >= ZEROS * STEPS) continue;
            sum += in[2 * j] * (table[k] + (u - k) * (table[k + 1] - table[k]));
        }
        out[i] = (float)(sum * fc);
    }
}

int imp_wav(Impulse *m, int rate, const char *path) {
    struct stat st;
    if (stat(path, &st)) return errno == ENOENT || errno == ENOTDIR ? 0 : -1;
    drwav w;
    if (!S_ISREG(st.st_mode) || !drwav_init_file(&w, path, NULL)) return -1;   /* a pipe would block */
    int sr = (int)w.sampleRate, ch = w.channels, start = 0, goes_on = 0, n = 0, made = 0;
    float *x = NULL, *tmp = NULL, *table = NULL;
    if (sr >= 1000 && sr <= 384000 && ch >= 1 && ch <= 256) {
        x = malloc(2 * ((size_t)(SEARCH + 1) * sr + CHUNK + 1) * sizeof *x);
        tmp = malloc((size_t)CHUNK * ch * sizeof *tmp);
        if (x && tmp) n = read_start(&w, sr, x, tmp, &start, &goes_on);
    }
    drwav_uninit(&w);
    int frames = n ? (int)((double)n * rate / sr + .5) : 0;
    if (frames > rate) frames = rate;
    if (frames && make(m, frames)) {
        const float *from = x + 2 * (size_t)start;
        if (sr == rate) {
            for (int i = 0; i < frames; i++) { m->l[i] = from[2 * i]; m->r[i] = from[2 * i + 1]; }
            made = 1;
        }
        else if ((table = malloc((ZEROS * STEPS + 1) * sizeof *table)) != NULL) {
            for (int i = 0; i <= ZEROS * STEPS; i++) {
                double u = PI * i / STEPS, v = (double)i / (ZEROS * STEPS);
                table[i] = (float)((i ? sin(u) / u : 1) * (.42 + .5 * cos(PI * v) + .08 * cos(2 * PI * v)));
            }
            convert(from, n, sr, m->l, frames, rate, table);
            convert(from + 1, n, sr, m->r, frames, rate, table);
            made = 1;
        }
        if (!made) imp_free(m);
        else {
            if (goes_on) fade_out(m, rate / 20);          /* a cut end */
            made = finish(m, rate);
        }
    }
    free(x); free(tmp); free(table);
    return made ? 1 : -1;
}

/* ---- serving a slot ------------------------------------------------------------ */
static atomic_int g_live;

int imp_live(void) { return atomic_load(&g_live); }

void imp_item_free(ImpItem *it) {
    if (!it) return;
    cv_kernel_free(it->k);
    free(it);
    atomic_fetch_sub(&g_live, 1);
}

static ImpItem *item(ImpKey key, int rate, const char *file, int *state) {
    Impulse m;
    int ok = 0;
    if (key.type == FX_SWELL) ok = imp_swell(&m, rate, key.frames);
    else if (key.type == FX_BURST) ok = imp_burst(&m, rate, (float)key.frames / rate);
    else if (key.type == FX_OBJECT && key.arg < NIMPOBJ) ok = imp_object(&m, rate, key.arg);
    else if (key.type == FX_OBJECT) {
        int r = file ? imp_wav(&m, rate, file) : 0;
        if (state) *state = r > 0 ? 0 : r ? 2 : 1;
        ok = r > 0 || imp_object(&m, rate, IMP_SPRING);
    }
    if (!ok) return NULL;
    ImpItem *it = malloc(sizeof *it);
    if (it) {
        it->key = key;
        it->k = cv_kernel(m.l, m.r, m.frames);
        if (it->k) atomic_fetch_add(&g_live, 1);
        else { free(it); it = NULL; }
    }
    imp_free(&m);
    return it;
}

void imp_drop(ImpPort *p) {
    /* acquire: the audio thread's last reads of the item are over before it is freed */
    imp_item_free(atomic_exchange_explicit(&p->done, NULL, memory_order_acquire));
}

int imp_make(ImpPort *p, uint64_t want, int rate, const char *file, int *state) {
    if (!want || want == p->made) return 0;
    p->made = want;                       /* also on failure: no retry in a loop */
    ImpItem *it = item(imp_unpack(want), rate, file, state);
    if (!it) return 0;
    /* release: the audio thread sees the finished item. An older one it has not
     * taken comes back to us here (acquire), and is ours to free. */
    imp_item_free(atomic_exchange_explicit(&p->ready, it, memory_order_acq_rel));
    return 1;
}

int imp_serve(ImpPort *p, int rate, const char *file, int *state) {
    imp_drop(p);
    /* relaxed: the number is all there is to it, it publishes no memory */
    return imp_make(p, atomic_load_explicit(&p->want, memory_order_relaxed), rate, file, state);
}
