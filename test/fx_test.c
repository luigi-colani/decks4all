/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* Stick effects and their settings (src/fx.c): with untouched settings the
 * sound is bit for bit the one of test/fx_reference.inc (src/fx.c of 48f7b76,
 * before the settings), and every setting can be heard. No SDL is linked.
 * WASH-OUT and FREEZE are not covered here. */
#include "../src/od2.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define fx_init      ref_fx_init
#define fx_process   ref_fx_process
#define fx_filter_hz ref_fx_filter_hz
#define fx_division  ref_fx_division
#define FX_NAMES     ref_FX_NAMES
#define FX_SHORT     ref_FX_SHORT
#include "fx_reference.inc"
#undef fx_init
#undef fx_process
#undef fx_filter_hz
#undef fx_division
#undef FX_NAMES
#undef FX_SHORT

#define RATE  44100
#define BLOCK 512
#define SEC(x) ((int)((x) * RATE))

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

typedef void (*Init)(FxSlot *, int);
typedef void (*Process)(FxSlot *, int, float, float *, int, double, double, int);

/* one stick gesture on one effect: rise s from 0 to `top`, held until
 * `release`, then let go. From the release the dispatcher is given `after`. */
typedef struct { int type, after; float top, rise, release; double bpm; } Run;

static void render(Init init, Process process, Run r, const float *in, float *out, int frames) {
    static FxSlot s;
    init(&s, RATE);
    s.rng = 0x12345678u;                 /* the noise must not depend on an address */
    memcpy(out, in, sizeof(float) * 2 * (size_t)frames);
    for (int i = 0; i < frames; i += BLOCK) {
        int n = frames - i < BLOCK ? frames - i : BLOCK;
        float t = (float)i / RATE;
        int held = t < r.release;
        float a = !held ? 0 : t < r.rise ? r.top * t / r.rise : r.top;
        process(&s, held ? r.type : r.after, a, out + 2 * i, n, r.bpm, i * r.bpm / 60.0 / RATE, RATE);
    }
    free(s.eb); free(s.ro); free(s.rb);
}

static float *buffer(int frames) {
    float *p = calloc((size_t)frames * 2, sizeof(float));
    assert(p);
    return p;
}

/* a kick on each beat plus noise at -12 dBFS */
static float *music(int frames, double bpm) {
    float *p = buffer(frames);
    uint32_t r = 0xC0FFEEu;
    double beat = 60.0 / bpm;
    for (int i = 0; i < frames; i++) {
        double t = fmod((double)i / RATE, beat);
        float kick = (float)(0.6 * sin(2 * M_PI * 55 * t) * exp(-18 * t));
        for (int c = 0; c < 2; c++) p[2 * i + c] = kick + 0.25f * frand(&r);
    }
    return p;
}

/* how many values own row j of effect t has; leaves the defaults in place */
static int choices(int t, int j) {
    fxparam_defaults();
    int def = g_fxp[t].p[j], n = 0, u = t;
    do { fxparam_row_change(&u, 3 + j, +1); n++; } while (g_fxp[t].p[j] != def && n < 100);
    fxparam_defaults();
    return n;
}
static int own_rows(int t) { return fxparam_rows(t) - 4; }

/* ---- untouched settings sound as before ----------------------------------- */
static void same(Run r, int frames) {
    float *in = music(frames, r.bpm), *a = buffer(frames), *b = buffer(frames);
    fxparam_defaults();
    render(fx_init, fx_process, r, in, a, frames);
    render(ref_fx_init, ref_fx_process, r, in, b, frames);
    CHECK(!memcmp(a, b, sizeof(float) * 2 * (size_t)frames),
          "same_sound: %s at %.0f BPM differs from the reference", FX_NAMES[r.type], r.bpm);
    CHECK(memcmp(a, in, sizeof(float) * 2 * (size_t)frames), "same_sound: %s does nothing", FX_NAMES[r.type]);
    free(in); free(a); free(b);
}

static void same_sound(void) {
    for (int t = FX_LPF; t <= FX_NOISE; t++) same((Run){ t, t, 1, 3, 4, 124 }, SEC(8));
    /* the spill-over ends where it did, also on a slow deck */
    for (int t = FX_ECHO; t <= FX_REVERB; t++) {
        same((Run){ t, t, .2f, .5f, 3, 60 }, SEC(16));
        same((Run){ t, t, .2f, .5f, 3, 40 }, SEC(16));
    }
}

static void each_setting_is_heard(void) {
    int frames = SEC(8);
    float *in = music(frames, 124), *def = buffer(frames), *out = buffer(frames);
    for (int t = FX_LPF; t <= FX_NOISE; t++) {
        Run r = { t, t, 1, 3, 4, 124 };
        fxparam_defaults();
        render(fx_init, fx_process, r, in, def, frames);
        CHECK(own_rows(t) > 0, "%s has no own row", FX_NAMES[t]);
        for (int j = 0; j < own_rows(t); j++) {
            int n = choices(t, j), d = g_fxp[t].p[j];
            for (int v = 0; v < n; v++) {
                if (v == d) continue;
                fxparam_defaults();
                g_fxp[t].p[j] = v;
                render(fx_init, fx_process, r, in, out, frames);
                char val[32];
                fxparam_row_value(t, 3 + j, val, sizeof val);
                CHECK(memcmp(out, def, sizeof(float) * 2 * (size_t)frames),
                      "heard: %s, %s = %s sounds like the default", FX_NAMES[t], fxparam_row_name(t, 3 + j), val);
            }
        }
    }
    fxparam_defaults();
    free(in); free(def); free(out);
}

static void bounds(void) {
    int frames = SEC(4);
    float *in = music(frames, 124), *out = buffer(frames);
    float worst = 0;
    for (int t = FX_LPF; t <= FX_NOISE; t++) {
        int n0 = own_rows(t) > 0 ? choices(t, 0) : 1, n1 = own_rows(t) > 1 ? choices(t, 1) : 1;
        for (int u = 0; u < n0; u++)
            for (int v = 0; v < n1; v++) {
                fxparam_defaults();
                g_fxp[t].p[0] = u; g_fxp[t].p[1] = v;
                render(fx_init, fx_process, (Run){ t, t, 1, 0, 99, 124 }, in, out, frames);
                float peak = 0;
                int finite = 1;
                for (int i = 0; i < 2 * frames; i++) {
                    if (!isfinite(out[i])) finite = 0;
                    else if (fabsf(out[i]) > peak) peak = fabsf(out[i]);
                }
                CHECK(finite && peak < 8, "bounds: %s p = %d, %d: peak %g finite %d", FX_NAMES[t], u, v, peak, finite);
                if (peak > worst) worst = peak;
            }
    }
    printf("bounds: largest sample %.2f\n", worst);
    fxparam_defaults();
    free(in); free(out);
}

/* largest output / input of a slow 20 Hz .. 16 kHz sine sweep, stick at half */
static float sweep_gain(int type, int res) {
    int frames = SEC(20);
    float *in = buffer(frames), *out = buffer(frames);
    double ph = 0;
    for (int i = 0; i < frames; i++) {
        ph += 2 * M_PI * 20 * pow(800, (double)i / frames) / RATE;
        in[2 * i] = in[2 * i + 1] = (float)(0.25 * sin(ph));
    }
    fxparam_defaults();
    g_fxp[type].p[0] = res;
    render(fx_init, fx_process, (Run){ type, type, .5f, 0, 99, 124 }, in, out, frames);
    float peak = 0;
    for (int i = SEC(.5); i < frames; i++) if (fabsf(out[2 * i]) > peak) peak = fabsf(out[2 * i]);
    fxparam_defaults();
    free(in); free(out);
    return peak / 0.25f;
}

static void resonance(void) {
    for (int t = FX_LPF; t <= FX_HPF; t++) {
        float soft = sweep_gain(t, 0), sharp = sweep_gain(t, 2);
        printf("resonance: %s SOFT %.3f, SHARP %.3f (%.1f dB)\n", FX_NAMES[t], soft, sharp, 20 * log10f(sharp));
        CHECK(sharp <= 2.0f, "resonance: %s SHARP gain %.3f", FX_NAMES[t], sharp);
        CHECK(sharp > soft * 1.2f, "resonance: %s SHARP %.3f is not sharper than SOFT %.3f", FX_NAMES[t], sharp, soft);
    }
}

/* repeats 85 %, 60 BPM, 1/2 beat: the tail dies away, it is not cut off. The
 * same when the dispatcher is handed another type after the release. */
static void echo_rings_out(int after) {
    float release = 3;
    int frames = SEC(release + 27);
    float *in = music(frames, 60), *out = buffer(frames);
    fxparam_defaults();
    g_fxp[FX_ECHO].p[0] = 13;
    char val[32];
    fxparam_row_value(FX_ECHO, 3, val, sizeof val);
    assert(!strcmp(val, "85 %"));
    render(fx_init, fx_process, (Run){ FX_ECHO, after, .2f, .5f, release, 60 }, in, out, frames);
    int cut = 0;                          /* from here on the output is the input */
    float peak = 0, last = 0;
    for (int i = 0; i < 2 * frames; i++) {
        float e = fabsf(out[i] - in[i]);
        if (e > 0) cut = i / 2 + 1;
        if (e > peak) peak = e;
    }
    for (int i = cut - SEC(.5); i < cut; i++)         /* one delay time */
        for (int c = 0; c < 2; c++) if (fabsf(out[2 * i + c] - in[2 * i + c]) > last) last = fabsf(out[2 * i + c] - in[2 * i + c]);
    float db = 20 * log10f(last / peak), rang = (float)cut / RATE - release;
    printf("echo ring-out (after = %s): %.2f s after the release, last repeat %.1f dB\n", FX_NAMES[after], rang, db);
    CHECK(db <= -55, "ring-out: cut at %.1f dB", db);
    CHECK(rang <= 25.5f, "ring-out: still going after %.2f s", rang);
    fxparam_defaults();
    free(in); free(out);
}

/* a fixed 1/4 beat loops with that period wherever the stick is */
static void roll_fixed_length(float amount) {
    int frames = SEC(4), period = (int)(60.0 / 124 / 4 * RATE);
    float *in = music(frames, 124), *out = buffer(frames);
    fxparam_defaults();
    g_fxp[FX_ROLL].p[0] = 2;
    char val[32];
    fxparam_row_value(FX_ROLL, 3, val, sizeof val);
    assert(!strcmp(val, "1/4 BEAT"));
    render(fx_init, fx_process, (Run){ FX_ROLL, FX_ROLL, amount, 0, 99, 124 }, in, out, frames);
    int off = 0;
    for (int i = SEC(1); i + period < frames; i++) if (out[2 * i] != out[2 * (i + period)]) off++;
    CHECK(!off, "roll 1/4 at %.1f: %d samples do not repeat after %d", amount, off, period);
    CHECK(memcmp(out + 2 * SEC(1), in + 2 * SEC(1), sizeof(float) * 2 * (size_t)period), "roll is not looping");
    fxparam_defaults();
    free(in); free(out);
}

static void gate_open_time(void) {
    int frames = SEC(4);
    float *in = buffer(frames), *out = buffer(frames);
    for (int i = 0; i < 2 * frames; i++) in[i] = .5f;
    for (int v = 0; v < 3; v++) {
        fxparam_defaults();
        g_fxp[FX_GATE].p[1] = v;
        float want = fxparam_num(FX_GATE, 1);
        render(fx_init, fx_process, (Run){ FX_GATE, FX_GATE, 1, 0, 99, 124 }, in, out, frames);
        int open = 0;
        for (int i = SEC(1); i < frames; i++) if (out[2 * i] > .25f) open++;
        float share = (float)open / (frames - SEC(1));
        CHECK(fabsf(want - (v + 1) * .25f) < 1e-6f && fabsf(share - want) <= .05f,
              "gate: open time %.2f gives share %.3f", want, share);
    }
    fxparam_defaults();
    free(in); free(out);
}

static void division_of(void) {
    fxparam_defaults();
    CHECK(fx_division_of(FX_ECHO, .80f) == .125f, "division_of echo");
    CHECK(fx_division_of(FX_ROLL, .2f) == .5f && fx_division_of(FX_GATE, .9f) == .0625f, "division_of from the stick");
    g_fxp[FX_ROLL].p[0] = 4;
    CHECK(fx_division_of(FX_ROLL, .2f) == .0625f, "division_of roll 1/16");
    CHECK(fx_division_of(FX_GATE, .2f) == .5f, "division_of: roll's row does not move gate");
    g_fxp[FX_GATE].p[0] = 2;
    CHECK(fx_division_of(FX_GATE, .9f) == .25f, "division_of gate 1/4");
    CHECK(fx_division_of(FX_ECHO, .80f) == .125f, "division_of: echo stays on the stick");
    fxparam_defaults();
}

/* the last 12 % of the filters' travel fades to silence */
static void filter_cut(void) {
    int frames = SEC(2);
    float *in = music(frames, 124), *out = buffer(frames);
    for (int t = FX_LPF; t <= FX_HPF; t++) {
        float amount[2] = { .85f, 1 };
        for (int k = 0; k < 2; k++) {
            fxparam_defaults();
            render(fx_init, fx_process, (Run){ t, t, amount[k], 0, 99, 124 }, in, out, frames);
            float peak = 0;
            for (int i = 2 * SEC(.5); i < 2 * frames; i++) if (fabsf(out[i]) > peak) peak = fabsf(out[i]);
            /* the fade ends at a rounding remainder, not at exactly 0 */
            CHECK(k ? peak < 1e-5f : peak > .01f, "filter cut: %s at %.2f: peak %g", FX_NAMES[t], amount[k], peak);
        }
    }
    free(in); free(out);
}

int main(void) {
    same_sound();
    each_setting_is_heard();
    bounds();
    resonance();
    echo_rings_out(FX_ECHO);
    echo_rings_out(FX_OFF);
    roll_fixed_length(.2f);
    roll_fixed_length(1.0f);
    gate_open_time();
    division_of();
    filter_cut();
    if (fails) { printf("fx_test: %d failed\n", fails); return 1; }
    printf("fx_test: passed\n");
    return 0;
}
