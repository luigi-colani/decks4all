/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* Stick effect settings (see fxparam.h). One table describes every row of
 * the Effect settings page; the defaults are today's sound. */
#include "fxparam.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

/* a row of an effect: choices with their texts and numbers, or a range of
 * percentages (pct_step != 0: base + i * step, shown as "N %", number N / 100) */
typedef struct {
    const char *name;
    unsigned char n, def;                 /* choices, default choice */
    short pct_base, pct_step;
    const char *const *text;              /* choice texts */
    const float *num;                     /* choice numbers */
} Own;

static const char *const T_RES[]   = { "SOFT", "NORMAL", "SHARP" };
static const float       N_RES[]   = { 1.2f, .66f, .35f };
static const char *const T_RLEN[]  = { "SHORT", "NORMAL", "LONG" };
static const float       N_RLEN[]  = { .70f, .80f, .88f };
static const char *const T_RBRI[]  = { "DARK", "NORMAL", "BRIGHT" };
static const float       N_RBRI[]  = { .60f, .32f, .12f };
static const char *const T_BEAT[]  = { "FROM THE STICK", "1/2 BEAT", "1/4 BEAT", "1/8 BEAT", "1/16 BEAT" };
static const float       N_BEAT[]  = { 0, .5f, .25f, .125f, .0625f };
static const char *const T_CRUSH[] = { "BOTH", "BITS ONLY", "SAMPLE RATE ONLY" };
static const float       N_CRUSH[] = { 0, 1, 2 };
static const char *const T_SWEEP[] = { "2 BEATS", "4 BEATS", "8 BEATS", "16 BEATS" };
static const float       N_SWEEP[] = { 2, 4, 8, 16 };
static const char *const T_FB[]    = { "LOW", "NORMAL", "HIGH" };
static const float       N_FB[]    = { .4f, 1, 1.2f };
static const char *const T_NTYPE[] = { "WHITE", "PURPLE", "BROWN", "PERLIN" };
static const float       N_NTYPE[] = { 0, 1, 2, 3 };
static const char *const T_WLEN[]  = { "4 s", "8 s", "15 s" };
static const float       N_WLEN[]  = { 4, 8, 15 };
static const char *const T_WBRI[]  = { "DARK", "NORMAL", "BRIGHT" };
static const float       N_WBRI[]  = { .5f, .25f, .1f };
static const char *const T_FFADE[] = { "0.2 s", "1 s", "4 s" };
static const float       N_FFADE[] = { .2f, 1, 4 };
static const char *const T_FREP[]  = { "25 ms", "50 ms", "100 ms", "200 ms", "350 ms", "500 ms" };
static const float       N_FREP[]  = { .025f, .05f, .1f, .2f, .35f, .5f };
static const char *const T_SLEN[]  = { "1/2 BEAT", "1 BEAT", "2 BEATS" };
static const float       N_SLEN[]  = { .5f, 1, 2 };                        /* beats */
static const char *const T_BLEN[]  = { "0.15 s", "0.25 s", "0.4 s" };
static const float       N_BLEN[]  = { .15f, .25f, .4f };                  /* seconds */
static const char *const T_SOUND[] = { "SPRING", "METAL PLATE", "PIPE", "TIN CAN" };
static const float       N_SOUND[] = { 0, 1, 2, 3 };

static const Own R_RES   = { "Resonance",        3, 1,   0,  0, T_RES,   N_RES };
static const Own R_REP   = { "Repeats",         14, 7,  20,  5, NULL,    NULL };
static const Own R_ELOUD = { "Loudness",        16, 10, 25,  5, NULL,    NULL };
static const Own R_RLEN  = { "Length",           3, 1,   0,  0, T_RLEN,  N_RLEN };
static const Own R_RBRI  = { "Brightness",       3, 1,   0,  0, T_RBRI,  N_RBRI };
static const Own R_BEAT  = { "Beat length",      5, 0,   0,  0, T_BEAT,  N_BEAT };
static const Own R_OPEN  = { "Open time",        3, 1,  25, 25, NULL,    NULL };
static const Own R_CRUSH = { "Type",             3, 0,   0,  0, T_CRUSH, N_CRUSH };
static const Own R_SWEEP = { "Sweep",            4, 2,   0,  0, T_SWEEP, N_SWEEP };
static const Own R_FB    = { "Feedback",         3, 1,   0,  0, T_FB,    N_FB };
static const Own R_NLOUD = { "Loudness",         8, 3,  25, 25, NULL,    NULL };
static const Own R_NTYPE = { "Noise type",       4, 0,   0,  0, T_NTYPE, N_NTYPE };
static const Own R_NWIDE = { "Width",            5, 0,   0, 25, NULL,    NULL };
static const Own R_WLEN  = { "Length",           3, 1,   0,  0, T_WLEN,  N_WLEN };
static const Own R_WBRI  = { "Brightness",       3, 1,   0,  0, T_WBRI,  N_WBRI };
static const Own R_FTRK  = { "Track underneath", 3, 0,   0, 50, NULL,    NULL };
static const Own R_FFADE = { "Fade-out",         3, 1,   0,  0, T_FFADE, N_FFADE };
static const Own R_FREP  = { "Repeat time",      6, 2,   0,  0, T_FREP,  N_FREP };
static const Own R_SLEN  = { "Length",           3, 1,   0,  0, T_SLEN,  N_SLEN };
static const Own R_STRK  = { "Track underneath", 3, 1,   0, 50, NULL,    NULL };
static const Own R_BLEN  = { "Length",           3, 1,   0,  0, T_BLEN,  N_BLEN };
static const Own R_BTRK  = { "Track underneath", 3, 2,   0, 50, NULL,    NULL };
static const Own R_SOUND = { "Sound",            4, 0,   0,  0, T_SOUND, N_SOUND };   /* and the files */

/* the own rows of each effect, in page order (contiguous, then NULL) */
static const Own *const OWN[NFX][FXP_OWN] = {
    [FX_LPF]    = { &R_RES },
    [FX_HPF]    = { &R_RES },
    [FX_ECHO]   = { &R_REP, &R_ELOUD },
    [FX_REVERB] = { &R_RLEN, &R_RBRI },
    [FX_ROLL]   = { &R_BEAT },
    [FX_GATE]   = { &R_BEAT, &R_OPEN },
    [FX_CRUSH]  = { &R_CRUSH },
    [FX_FLANGER] = { &R_SWEEP, &R_FB },
    [FX_NOISE]  = { &R_NLOUD, &R_BTRK, &R_NTYPE, &R_NWIDE },
    [FX_WASH]   = { &R_WLEN, &R_WBRI },
    [FX_FREEZE] = { &R_FTRK, &R_FFADE, &R_FREP },
    [FX_SWELL]  = { &R_SLEN, &R_STRK },
    [FX_BURST]  = { &R_BLEN, &R_BTRK },
    [FX_OBJECT] = { &R_SOUND, &R_FTRK },
};

const char *FX_NAMES[NFX] = {
    "OFF", "LOW-PASS", "HIGH-PASS", "ECHO", "REVERB", "ROLL", "GATE", "CRUSH", "FLANGER", "NOISE",
    "WASH-OUT", "FREEZE", "SWELL", "BURST", "RESPONSE" };
static const char *const KEY[NFX] = {
    "", "lpf", "hpf", "echo", "reverb", "roll", "gate", "crush", "flanger", "noise", "wash", "freeze",
    "swell", "burst", "object" };
static const char *const CURVE_TXT[NFXCURVE] = { "LINEAR", "SOFT", "HARD", "SWITCH" };

/* the defaults: today's sound (curve LINEAR, FREEZE SWITCH; maximum 100 %) */
#define FXP_DEFAULTS {                                                              \
    [FX_OFF]     = { FXC_LINEAR, 100, { 0, 0 } },                                  \
    [FX_LPF]     = { FXC_LINEAR, 100, { 1, 0 } },                                  \
    [FX_HPF]     = { FXC_LINEAR, 100, { 1, 0 } },                                  \
    [FX_ECHO]    = { FXC_LINEAR, 100, { 7, 10 } },                                 \
    [FX_REVERB]  = { FXC_LINEAR, 100, { 1, 1 } },                                  \
    [FX_ROLL]    = { FXC_LINEAR, 100, { 0, 0 } },                                  \
    [FX_GATE]    = { FXC_LINEAR, 100, { 0, 1 } },                                  \
    [FX_CRUSH]   = { FXC_LINEAR, 100, { 0, 0 } },                                  \
    [FX_FLANGER] = { FXC_LINEAR, 100, { 2, 1 } },                                  \
    [FX_NOISE]   = { FXC_LINEAR, 100, { 3, 2, 0, 0 } },                                  \
    [FX_WASH]    = { FXC_LINEAR, 100, { 1, 1 } },                                  \
    [FX_FREEZE]  = { FXC_SWITCH, 100, { 0, 1, 2 } },                               \
    [FX_SWELL]   = { FXC_LINEAR, 100, { 1, 1 } },                                  \
    [FX_BURST]   = { FXC_LINEAR, 100, { 1, 2 } },                                  \
    [FX_OBJECT]  = { FXC_LINEAR, 100, { 0, 0 } },                                  \
}
static const FxParam FXP_DEF[NFX] = FXP_DEFAULTS;
FxParam g_fxp[NFX] = FXP_DEFAULTS;

static int ok(int type) { return type >= 0 && type < NFX ? type : FX_OFF; }

static char g_files[FXP_FILES][FXP_NAME];
static int g_nfiles;
static char g_file[FXP_NAME];                        /* chosen; "": a built-in sound */
static atomic_int g_filekey;                         /* its sound key, 0: a built-in sound */
static atomic_int g_fstate;
static int g_keys = 3;                               /* the last file key given */

/* a WAV file in the folder itself: no path, not hidden, no line break (it is
 * saved as a line) */
int fxparam_file_name(const char *s) {
    size_t n = strlen(s);
    if (n < 5 || n >= FXP_NAME || s[0] == '.') return 0;
    for (size_t i = 0; i < n; i++) if ((unsigned char)s[i] < 32 || s[i] == '/') return 0;
#ifdef _WIN32
    if (strchr(s, '\\')) return 0;
#endif
    const char *e = s + n - 4;                       /* .wav in any case */
    return e[0] == '.' && (e[1] | 32) == 'w' && (e[2] | 32) == 'a' && (e[3] | 32) == 'v';
}

/* a new key for the chosen file; the 24 bits of an impulse key's arg */
static void new_key(void) {
    g_keys = g_keys < 0xffffff ? g_keys + 1 : 4;
    atomic_store(&g_fstate, 0);
    atomic_store(&g_filekey, g_keys);
}

void fxparam_choose(const char *name) {
    if (!name || !fxparam_file_name(name)) name = "";
    if (!strcmp(name, g_file)) return;
    snprintf(g_file, sizeof g_file, "%s", name);
    if (g_file[0]) { new_key(); g_fxp[FX_OBJECT].p[0] = 0; }   /* older versions: SPRING */
    else { atomic_store(&g_filekey, 0); atomic_store(&g_fstate, 0); }
}

const char *fxparam_file(void) { return g_file; }
void fxparam_file_touch(void) { if (g_file[0]) new_key(); }
void fxparam_file_state(int state) { atomic_store(&g_fstate, state); }

void fxparam_files(const char *const *names, int n) {
    g_nfiles = 0;
    for (int i = 0; i < n && g_nfiles < FXP_FILES; i++)
        if (fxparam_file_name(names[i])) snprintf(g_files[g_nfiles++], FXP_NAME, "%s", names[i]);
}

static int nown(int type) {
    int n = 0;
    for (int j = 0; j < FXP_OWN; j++) if (OWN[type][j]) n++;
    return n;
}

/* a stored index in range, else the row's default */
static int pidx(const Own *r, int i) { return i >= 0 && i < r->n ? i : r->def; }

static void choice_text(const Own *r, int i, char *b, size_t n) {
    if (r->pct_step) snprintf(b, n, "%d %%", r->pct_base + i * r->pct_step);
    else snprintf(b, n, "%s", r->text[i]);
}

static float choice_num(const Own *r, int i) {
    return r->pct_step ? (r->pct_base + i * r->pct_step) / 100.f : r->num[i];
}

int fxparam_sound_key(void) {
    int k = atomic_load(&g_filekey);
    return k ? k : pidx(&R_SOUND, g_fxp[FX_OBJECT].p[0]);
}

/* LEFT / RIGHT on the Sound row, through the built-in sounds and then the
 * files; from a file that is gone as from SPRING */
static void sound_step(int dir) {
    int *p = &g_fxp[FX_OBJECT].p[0];
    int n = R_SOUND.n + g_nfiles, cur = g_file[0] ? 0 : pidx(&R_SOUND, *p);
    for (int i = 0; g_file[0] && i < g_nfiles; i++) if (!strcmp(g_file, g_files[i])) cur = R_SOUND.n + i;
    int next = (cur + dir + n) % n;
    if (next < R_SOUND.n) { *p = next; fxparam_choose(""); }
    else fxparam_choose(g_files[next - R_SOUND.n]);
}

void fxparam_defaults(void) {
    memcpy(g_fxp, FXP_DEF, sizeof g_fxp);
    fxparam_choose("");
}

void fxparam_reset(int type) {
    type = ok(type);
    g_fxp[type] = FXP_DEF[type];
    if (type == FX_OBJECT) fxparam_choose("");
}

/* effect, curve, maximum, own rows, reset */
int fxparam_rows(int type) { return 3 + nown(ok(type)) + 1; }

const char *fxparam_row_name(int type, int row) {
    type = ok(type);
    int own = nown(type);
    if (row == 0) return "Effect";
    if (row == 1) return "Stick curve";
    if (row == 2) return "Maximum strength";
    if (row >= 3 && row < 3 + own) return OWN[type][row - 3]->name;
    if (row == 3 + own) return "Reset this effect";
    return "";
}

void fxparam_row_value(int type, int row, char *b, size_t n) {
    type = ok(type);
    const FxParam *p = &g_fxp[type];
    int own = nown(type);
    if (row == 0) snprintf(b, n, "%s", FX_NAMES[type]);
    else if (row == 1) snprintf(b, n, "%s", CURVE_TXT[p->curve >= 0 && p->curve < NFXCURVE ? p->curve : FXC_LINEAR]);
    else if (row == 2) snprintf(b, n, "%d %%", p->max);
    else if (row >= 3 && row < 3 + own) {
        const Own *r = OWN[type][row - 3];
        if (r == &R_SOUND && g_file[0]) snprintf(b, n, "%.*s", (int)strlen(g_file) - 4, g_file);
        else choice_text(r, pidx(r, p->p[row - 3]), b, n);
    }
    else if (row == 3 + own) snprintf(b, n, "PRESS");
    else if (n) b[0] = 0;
}

/* row 0 walks the effects (never OFF); the maximum stops at 10 and 100, all
 * other rows wrap; the reset row does nothing (the page presses it) */
void fxparam_row_change(int *type, int row, int dir) {
    if (!type) return;
    dir = dir > 0 ? 1 : -1;
    int t = ok(*type);
    int own = nown(t);
    FxParam *p = &g_fxp[t];
    const int L = NFX - 1;   /* the effects, OFF left out */
    if (row == 0) {
        int k = t ? t - 1 : (dir > 0 ? -1 : L);
        *type = (k + dir + L) % L + 1;
    }
    else if (row == 1) p->curve = (p->curve + dir + NFXCURVE) % NFXCURVE;
    else if (row == 2) {
        p->max += 5 * dir;
        if (p->max < 10) p->max = 10;
        if (p->max > 100) p->max = 100;
    }
    else if (row >= 3 && row < 3 + own) {
        const Own *r = OWN[t][row - 3];
        if (r == &R_SOUND) sound_step(dir);
        else p->p[row - 3] = (pidx(r, p->p[row - 3]) + dir + r->n) % r->n;
    }
}

/* the maximum and the percentage lists longer than three choices */
int fxparam_row_repeats(int type, int row) {
    type = ok(type);
    if (row == 2) return 1;
    if (row < 3 || row >= 3 + nown(type)) return 0;
    const Own *r = OWN[type][row - 3];
    return r->pct_step && r->n > 3;
}

int fxparam_row_is_reset(int type, int row) { return row == fxparam_rows(type) - 1; }

/* what is wrong with the chosen file; a long name is cut here, so that the
 * message behind it stays on the screen */
static const char *file_help(int state) {
    static char b[96];
    int n = (int)strlen(g_file), cut = n > 40;
    if (cut) for (n = 38; n && (g_file[n] & 0xc0) == 0x80; n--) { }   /* not inside a letter */
    snprintf(b, sizeof b, "%.*s%s %s: SPRING plays.", n, g_file, cut ? "\xE2\x80\xA6" : "",
             state == 1 ? "not found" : "cannot be read");
    return b;
}

const char *fxparam_help(int type) {
    type = ok(type);
    int fixed = (type == FX_ROLL || type == FX_GATE) && fxparam_num(type, 0) > 0;   /* Beat length */
    switch (type) {
    case FX_LPF: case FX_HPF: return "With a maximum of 85 % or less the filter never mutes the deck.";
    case FX_ECHO: case FX_ROLL: case FX_GATE:
        if (!fixed) return "The strength picks the beat: 1/2, then 1/4 from 35 %, 1/8 from 60 %, 1/16 from 85 %.";
        return type == FX_ROLL ? "The beat length is fixed: the push only switches the roll on."
                               : "The beat length is fixed: the push sets how deep the gate cuts.";
    case FX_FREEZE: {     /* the time follows Repeat time: see freeze_catch in fx.c */
        float rep = fxparam_num(FX_FREEZE, 2);
        return rep > .4f  ? "Catches the first 0.7 s after the push, then holds it."
             : rep > .3f  ? "Catches the first 0.5 s after the push, then holds it."
             : rep > .15f ? "Catches the first 0.3 s after the push, then holds it."
                          : "Catches the first 0.25 s after the push, then holds it.";
    }
    case FX_SWELL: return "At most 1 s: longer lengths are halved. A maximum of 50 % never fades the track.";
    case FX_OBJECT: if (g_file[0] && atomic_load(&g_fstate)) return file_help(atomic_load(&g_fstate));
    /* fall through */
    case FX_BURST: return "A maximum of 50 % never fades the track.";
    default: return NULL;
    }
}

float fxparam_num(int type, int i) {
    type = ok(type);
    if (i < 0 || i >= FXP_OWN || !OWN[type][i]) return 0;
    const Own *r = OWN[type][i];
    return choice_num(r, pidx(r, g_fxp[type].p[i]));
}

static float clamp01(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }

float fxparam_shape(int type, float x, int *on) {
    const FxParam *p = &g_fxp[ok(type)];
    float y;
    x = clamp01(x);
    switch (p->curve) {
    case FXC_SOFT:  y = x * x; break;
    case FXC_HARD:  { float c = 1 - x; y = 1 - c * c; } break;
    case FXC_SWITCH: {   /* on above 50 %, off below 40 %: no flutter between */
        int s = on ? *on : 0;
        if (x > .5f) s = 1;
        else if (x < .4f) s = 0;
        if (on) *on = s;
        y = (float)s;
        break;
    }
    default: y = x; break;
    }
    return y * p->max / 100.f;
}

float fxparam_limit(int type, float x) {
    return clamp01(x) * g_fxp[ok(type)].max / 100.f;
}

/* "fxp_<name>_curve", "_max", "_1" to "_4"; 1 when the key was one of this
 * effect's keys (and was stored, valid or defaulted) */
int fxparam_load(const char *key, int v) {
    if (!key || strncmp(key, "fxp_", 4)) return 0;
    const char *s = key + 4;
    const char *u = strchr(s, '_');
    if (!u) return 0;
    int t = 0;
    for (int k = 1; k < NFX && !t; k++)
        if (strlen(KEY[k]) == (size_t)(u - s) && !strncmp(KEY[k], s, u - s)) t = k;
    if (!t) return 0;
    FxParam *p = &g_fxp[t];
    const char *what = u + 1;
    if (!strcmp(what, "curve")) {
        p->curve = v >= 0 && v < NFXCURVE ? v : FXP_DEF[t].curve;
        return 1;
    }
    if (!strcmp(what, "max")) {
        p->max = v >= 10 && v <= 100 && v % 5 == 0 ? v : FXP_DEF[t].max;
        return 1;
    }
    if (what[0] >= '1' && what[0] < '1' + FXP_OWN && !what[1]) {
        int j = what[0] - '1';
        const Own *r = OWN[t][j];
        if (!r) return 0;
        p->p[j] = v >= 0 && v < r->n ? v : r->def;
        return 1;
    }
    return 0;
}

void fxparam_save(FILE *f) {
    if (!f) return;
    for (int t = 1; t < NFX; t++) {
        const FxParam *p = &g_fxp[t];
        fprintf(f, "fxp_%s_curve = %d\n", KEY[t], p->curve);
        fprintf(f, "fxp_%s_max = %d\n", KEY[t], p->max);
        for (int j = 0; j < nown(t); j++) fprintf(f, "fxp_%s_%d = %d\n", KEY[t], j + 1, p->p[j]);
        if (t == FX_OBJECT) fprintf(f, "fxp_%s_file = %s\n", KEY[t], g_file);
    }
}
