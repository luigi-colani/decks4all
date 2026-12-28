/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* The thread that makes impulses (src/impbank.c), against a second thread that
 * does at the four ports what the audio callback does (src/fx.c): it says what
 * it wants every block, takes what is ready and gives the old one away. No
 * audio device. Run it plain and under the address and thread checkers. */
#include "od2.h"
#include "impbank.h"
#include "impulse.h"
#include "fxparam.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <utime.h>
#include <sys/stat.h>

#define RATE  16000                      /* short impulses: the checkers are slow */
#define GAP_MS  250                      /* from one swell of a slot to the next */
#define NP    IMPBANK_PORTS
#define BLOCK_MS 8                       /* wants change this often; taken every ms */
#define HOLD  16                         /* items waiting to be given away */
#define SWELLS 256

Engine g_eng;                            /* what impbank.c takes from the app */
void od2_log(const char *fmt, ...) { (void)fmt; }

/* IMPBANK_SLOW=10 gives a slow machine or checker ten times as long wherever
 * something must have happened by then */
static int slow = 1;
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)

/* ---- the audio side ------------------------------------------------------ */
static ImpPort port[NP];
static ImpPort *ports[NP];

typedef struct {
    ImpItem *cur, *give[HOLD];
    int ngive;
    Uint32 swell_at[SWELLS];             /* when a swell arrived */
    int nswell;
} Slot;
static Slot slot[NP];

enum { AU_GLIDE, AU_RANDOM, AU_FIXED, AU_FILES };
static atomic_int au_mode, au_quit;
static uint64_t au_want[NP];             /* AU_FIXED; written before the mode is set */

static unsigned rnd(unsigned *r) { *r ^= *r << 13; *r ^= *r >> 17; *r ^= *r << 5; return *r; }

static uint64_t key(int type, int arg, int frames) {
    return imp_pack((ImpKey){ type, arg, frames }, 0);
}
static uint64_t swell(double bpm) { return key(FX_SWELL, 0, imp_swell_frames(bpm, 1.f, RATE)); }

static void audio_block(int i) {
    Slot *s = &slot[i];
    ImpItem *it = atomic_exchange_explicit(&port[i].ready, NULL, memory_order_acquire);
    if (it) {
        if (it->key.type == FX_SWELL && s->nswell < SWELLS) s->swell_at[s->nswell++] = SDL_GetTicks();
        if (s->cur) {
            if (s->ngive < HOLD) s->give[s->ngive++] = s->cur;
            else { CHECK(0, "slot %d: `done` is not emptied", i); imp_item_free(s->cur); }
        }
        s->cur = it;
    }
    if (s->ngive && !atomic_load_explicit(&port[i].done, memory_order_relaxed))
        atomic_store_explicit(&port[i].done, s->give[--s->ngive], memory_order_release);
}

static int audio(void *unused) {
    (void)unused;
    unsigned r = 0x2545f491u;
    double bpm = 100;
    while (!atomic_load(&au_quit)) {
        int mode = atomic_load(&au_mode);
        bpm += .7; if (bpm > 170) bpm = 100;              /* a tempo being bent */
        for (int i = 0; i < NP; i++) {
            uint64_t w = au_want[i];
            if (mode == AU_GLIDE) w = swell(bpm + i);
            else if (mode == AU_FILES) w = key(FX_OBJECT, fxparam_sound_key(), 0);
            else if (mode == AU_RANDOM) {
                double t = 80 + rnd(&r) % 100;
                switch (rnd(&r) % 4) {
                case 0:  w = 0; break;
                case 1:  w = swell(t); break;
                case 2:  w = key(FX_BURST, 0, RATE / 10 + (int)(rnd(&r) % 4) * RATE / 10); break;
                default: w = key(FX_OBJECT, (int)(rnd(&r) % NIMPOBJ), 0); break;
                }
            }
            atomic_store_explicit(&port[i].want, w, memory_order_relaxed);
        }
        for (int ms = 0; ms < BLOCK_MS; ms++) {
            for (int i = 0; i < NP; i++) audio_block(i);   /* close to when it came */
            SDL_Delay(1);
        }
    }
    return 0;
}

static SDL_Thread *au;
static void audio_start(int mode) {
    for (int i = 0; i < NP; i++) slot[i].nswell = 0;
    atomic_store(&au_quit, 0);
    atomic_store(&au_mode, mode);
    au = SDL_CreateThread(audio, "audio", NULL);
    assert(au);
}
static void audio_stop(void) { atomic_store(&au_quit, 1); SDL_WaitThread(au, NULL); }
static void slots_free(void) {
    for (int i = 0; i < NP; i++) {
        imp_item_free(slot[i].cur); slot[i].cur = NULL;
        while (slot[i].ngive) imp_item_free(slot[i].give[--slot[i].ngive]);
    }
}

/* no second holds more than 5 new swells of one slot, and no two are closer
 * than the throttle's time (5 ms for seeing them late) */
static void not_too_often(const char *what) {
    for (int i = 0; i < NP; i++) {
        const Slot *s = &slot[i];
        for (int k = 1; k < s->nswell; k++)
            CHECK((int)(s->swell_at[k] - s->swell_at[k - 1]) >= GAP_MS - 5 * slow, "%s, slot %d: swells %u ms apart",
                  what, i, (unsigned)(s->swell_at[k] - s->swell_at[k - 1]));
        for (int k = 5; k < s->nswell; k++)
            CHECK(s->swell_at[k] - s->swell_at[k - 5] >= 1000, "%s, slot %d: 6 swells within %u ms",
                  what, i, (unsigned)(s->swell_at[k] - s->swell_at[k - 5]));
    }
}

/* every slot holds what it wants now; call with the audio thread stopped */
static void all_arrived(const char *what) {
    for (int i = 0; i < NP; i++) {
        ImpKey k = imp_unpack(au_want[i]);
        ImpItem *it = slot[i].cur;
        CHECK(it && it->key.type == k.type && it->key.arg == k.arg && it->key.frames == k.frames,
              "%s, slot %d: wanted %d/%d/%d, has %d/%d/%d", what, i, k.type, k.arg, k.frames,
              it ? it->key.type : -1, it ? it->key.arg : -1, it ? it->key.frames : -1);
    }
}

/* ---- the tests ----------------------------------------------------------- */

/* a tempo that moves all the time, every slot on SWELL: a few a second each,
 * no slot goes without, and the last tempo arrives */
static void tempo_glide(void) {
    impbank_start_ports(ports, NP, RATE, 0);
    audio_start(AU_GLIDE);
    SDL_Delay(2200);
    audio_stop();
    not_too_often("glide");
    for (int i = 0; i < NP; i++) {
        CHECK(slot[i].nswell >= (slow > 1 ? 1 : 5), "glide, slot %d: only %d swells in 2.2 s", i, slot[i].nswell);
        printf("glide: slot %d, %d swells in 2.2 s\n", i, slot[i].nswell);
        au_want[i] = swell(91 + 13 * i);
    }
    audio_start(AU_FIXED);
    SDL_Delay(1000 * slow);
    audio_stop();
    all_arrived("after the glide");
    impbank_stop();
    slots_free();
    CHECK(!imp_live(), "glide: %d impulses left", imp_live());
}

/* type and tempo at random every block */
static void random_changes(void) {
    impbank_start_ports(ports, NP, RATE, 0);
    audio_start(AU_RANDOM);
    SDL_Delay(5000);
    audio_stop();
    not_too_often("random");
    for (int i = 0; i < NP; i++) {
        CHECK(slot[i].nswell >= (slow > 1 ? 1 : 3), "random, slot %d: only %d swells in 5 s", i, slot[i].nswell);
        printf("random: slot %d, %d swells in 5 s\n", i, slot[i].nswell);
    }
    au_want[0] = swell(128); au_want[1] = key(FX_BURST, 0, RATE / 4);
    au_want[2] = key(FX_OBJECT, IMP_PIPE, 0); au_want[3] = swell(174);
    audio_start(AU_FIXED);
    SDL_Delay(1000 * slow);
    audio_stop();
    all_arrived("after random changes");
    impbank_stop();
    slots_free();
    CHECK(!imp_live(), "random: %d impulses left", imp_live());
}

/* Here this thread is the audio thread. Right after a swell: the next swell
 * waits, other types and `done` do not. */
static ImpItem *wait_ready(int i, int ms) {
    Uint32 end = SDL_GetTicks() + (Uint32)(ms * slow);
    ImpItem *it;
    while (!(it = atomic_exchange(&port[i].ready, NULL)) && !SDL_TICKS_PASSED(SDL_GetTicks(), end)) SDL_Delay(1);
    return it;
}
static void what_is_throttled(void) {
    impbank_start_ports(ports, NP, RATE, 0);
    atomic_store(&port[1].want, swell(120));
    ImpItem *a = wait_ready(1, 500);
    Uint32 t0 = SDL_GetTicks();
    CHECK(a, "throttle: no first swell");
    atomic_store(&port[1].want, swell(140));
    atomic_store(&port[1].done, a);
    SDL_Delay(100);
    CHECK(slow > 1 || !atomic_load(&port[1].ready), "throttle: the next swell did not wait");
    CHECK(!atomic_load(&port[1].done), "throttle: `done` waits with the swell");
    ImpItem *b = wait_ready(1, 1000);
    Uint32 gap = SDL_GetTicks() - t0;
    CHECK(b && b->key.frames == imp_swell_frames(140, 1.f, RATE), "throttle: the second swell did not arrive");
    CHECK((int)gap >= GAP_MS - 5 * slow, "throttle: the next swell after %u ms", (unsigned)gap);
    imp_item_free(b);

    /* another type, straight after a swell: at once; and again */
    for (int n = 0; n < 2; n++) {
        t0 = SDL_GetTicks();
        atomic_store(&port[1].want, key(FX_OBJECT, n, 0));
        b = wait_ready(1, 1000);
        gap = SDL_GetTicks() - t0;
        CHECK(b && b->key.type == FX_OBJECT && b->key.arg == n && gap < 150u * (unsigned)slow, "throttle: object %d after %u ms", n, (unsigned)gap);
        imp_item_free(b);
    }

    /* nothing wanted: looks seldom, but still empties `done` */
    atomic_store(&port[1].want, swell(100));
    ImpItem *c = wait_ready(1, 1000);
    CHECK(c, "idle: no swell");
    atomic_store(&port[1].want, 0);
    SDL_Delay(100);
    atomic_store(&port[1].done, c);
    SDL_Delay(400 * slow);
    CHECK(!atomic_load(&port[1].done), "idle: `done` is not emptied");

    /* stop does not sit out the long wait, and takes what waits in both places */
    atomic_store(&port[2].want, key(FX_OBJECT, 0, 0));
    SDL_Delay(400 * slow);               /* made, not taken */
    atomic_store(&port[2].want, 0);
    SDL_Delay(400);                      /* asleep for the long wait */
    t0 = SDL_GetTicks();
    impbank_stop();
    gap = SDL_GetTicks() - t0;
    CHECK(gap < 120u * (unsigned)slow, "stop took %u ms", (unsigned)gap);
    CHECK(!atomic_load(&port[2].ready), "stop: `ready` not freed");
    CHECK(!imp_live(), "throttle: %d impulses left", imp_live());
}

/* 50 times, stopped at any moment */
static void start_and_stop(void) {
    impbank_stop();                      /* without a start */
    unsigned r = 99;
    for (int n = 0; n < 50; n++) {
        impbank_start_ports(ports, NP, RATE, 0);
        if (n % 10 == 9) impbank_start_ports(ports, NP, RATE, 0);       /* twice */
        for (int i = 0; i < NP; i++)
            atomic_store(&port[i].want, i & 1 ? swell(100 + n) : key(FX_OBJECT, n % NIMPOBJ, 0));
        SDL_Delay(rnd(&r) % 40);
        impbank_stop();
        CHECK(!imp_live(), "start %d: %d impulses left", n, imp_live());
        for (int i = 0; i < NP; i++)
            CHECK(!atomic_load(&port[i].ready) && !atomic_load(&port[i].done), "start %d: port %d not empty", n, i);
    }
    /* the same want after a stop is made again */
    impbank_start_ports(ports, NP, RATE, 0);
    ImpItem *it = wait_ready(0, 1000);
    CHECK(it, "start after stop: nothing made");
    imp_item_free(it);
    impbank_stop();
    impbank_stop();                      /* twice */
    for (int i = 0; i < NP; i++) atomic_store(&port[i].want, 0);
    CHECK(!imp_live(), "start and stop: %d impulses left", imp_live());
}

/* the app's start serves the four slots of the engine */
static void the_apps_slots(void) {
    impbank_start(RATE, 0);
    for (int i = 0; i < 4; i++) atomic_store(&g_eng.deck[i / 2].fx[i % 2].imp.want, key(FX_OBJECT, i, 0));
    SDL_Delay(1000 * slow);
    for (int i = 0; i < 4; i++) {
        ImpItem *it = atomic_exchange(&g_eng.deck[i / 2].fx[i % 2].imp.ready, NULL);
        CHECK(it && it->key.arg == i, "slot %d of the engine: nothing made", i);
        imp_item_free(it);
    }
    impbank_stop();
    CHECK(!imp_live(), "engine's slots: %d impulses left", imp_live());
}

/* offline: no thread, the render serves before each block, and the throttle
 * counts rendered time, however fast or slowly that runs */
static void offline_render(void) {
    impbank_start_ports(ports, NP, RATE, 1);
    atomic_store(&port[0].want, swell(120));
    SDL_Delay(100);
    CHECK(!atomic_load(&port[0].ready), "offline: a thread is running");
    impbank_render(160);                                   /* 10 ms */
    ImpItem *a = atomic_exchange(&port[0].ready, NULL);
    CHECK(a, "offline: not made before the block");
    atomic_store(&port[0].want, swell(140));
    atomic_store(&port[0].done, a);
    int ms = 10;
    ImpItem *b = NULL;
    while (!b && ms < 1000) {
        impbank_render(160);
        CHECK(!atomic_load(&port[0].done), "offline: `done` not emptied");
        if (!(b = atomic_exchange(&port[0].ready, NULL))) ms += 10;
    }
    CHECK(b && ms == GAP_MS, "offline: the next swell at %d ms", ms);
    imp_item_free(b);
    atomic_store(&port[0].want, key(FX_OBJECT, 0, 0));
    impbank_render(160);                                   /* made, not taken */
    impbank_stop();
    CHECK(!atomic_load(&port[0].ready) && !imp_live(), "offline: %d impulses left", imp_live());
    atomic_store(&port[0].want, 0);
}

/* ---- the user's own files ------------------------------------------------- */
static char dir[128];

/* 16 bit mono at RATE: `frames` of a tone, or with bytes == 0 an empty file */
static void file(const char *name, int frames) {
    char p[600];
    snprintf(p, sizeof p, "%s/%s", dir, name);
    FILE *f = fopen(p, "wb");
    assert(f);
    if (frames) {
        unsigned h[11] = { 0x46464952, 36 + 2 * (unsigned)frames, 0x45564157, 0x20746d66, 16, 1 | 1 << 16,
                           RATE, 2 * RATE, 2 | 16 << 16, 0x61746164, 2 * (unsigned)frames };
        fwrite(h, 4, 11, f);
        for (int i = 0; i < frames; i++) { short v = (short)(i % 40 < 20 ? 9000 : -9000); fwrite(&v, 2, 1, f); }
    }
    fclose(f);
}
static void gone(const char *name) {
    char p[600];
    snprintf(p, sizeof p, "%s/%s", dir, name);
    unlink(p);
}
static void choose(const char *name) { fxparam_choose(name); impbank_file_sync(); }

/* what port 0 gets for the chosen sound: its length, or -1 */
static int ask(int sound, int ms) {
    atomic_store(&port[0].want, key(FX_OBJECT, sound, 0));
    ImpItem *it = wait_ready(0, ms);
    int n = it && it->key.arg == sound ? cv_kernel_frames(it->k) : -1;
    imp_item_free(it);
    return n;
}
static int says(const char *what) {
    for (int ms = 0; ms < 500 * slow; ms += 10) {         /* the state follows the impulse */
        if (strstr(fxparam_help(FX_OBJECT), what)) return 1;
        SDL_Delay(10);
    }
    return 0;
}

static void own_files(void) {
    strcpy(dir, "/tmp/impbank-test-XXXXXX");
    char *made = mkdtemp(dir);
    assert(made);
    char folder[200], p[400];
    snprintf(folder, sizeof folder, "%s/impulses", dir);
    fxparam_defaults();
    CHECK(impbank_scan(folder) == 0 && !access(folder, F_OK), "scan: the folder is not made");
    strcpy(dir, folder);

    /* the list: WAV files only, sorted without regard to case, no hidden ones, no folders */
    file("beta.wav", 500); file("Alpha.WAV", 300); file("gamma.Wav", 700); file(".hidden.wav", 100);
    file("notes.txt", 100);
    file("a\001b.wav", 100);              /* no name for the row: takes no place in the list */
    snprintf(p, sizeof p, "%s/zz.wav", dir);
    CHECK(!mkdir(p, 0755), "scan: mkdir");
    CHECK(impbank_scan(dir) == 3, "scan: %d files", impbank_scan(dir));
    int t = FX_OBJECT;
    static const char *const ORDER[] = { "Alpha.WAV", "beta.wav", "gamma.Wav", "" };
    fxparam_row_change(&t, 3, -1); fxparam_row_change(&t, 3, -1); fxparam_row_change(&t, 3, -1);   /* the first file */
    for (int i = 0; i < 4; i++) {
        CHECK(!strcmp(fxparam_file(), ORDER[i]), "scan: place %d is \"%s\"", i, fxparam_file());
        fxparam_row_change(&t, 3, +1);
    }
    rmdir(p);

    /* 40 files: the first 32 by name */
    for (int i = 0; i < 40; i++) { snprintf(p, sizeof p, "n%02d.wav", 39 - i); file(p, 10); }
    CHECK(impbank_scan(dir) == 32, "scan: not 32");
    fxparam_defaults();                  /* from SPRING */
    fxparam_row_change(&t, 3, -1);
    CHECK(!strcmp(fxparam_file(), "n28.wav"), "scan: the last of 32 is %s", fxparam_file());
    for (int i = 0; i < 40; i++) { snprintf(p, sizeof p, "n%02d.wav", i); gone(p); }
    fxparam_defaults();
    impbank_scan(dir);

    impbank_start_ports(ports, NP, RATE, 0);
    choose("beta.wav");
    int k = fxparam_sound_key(), n = ask(k, 1000);
    CHECK(n == 500, "file: %d frames", n);

    /* a key that is not the chosen file's is left alone, and made once it is */
    atomic_store(&port[0].want, key(FX_OBJECT, k + 1, 0));
    SDL_Delay(150 * slow);
    CHECK(!atomic_load(&port[0].ready), "file: a key that is not current was served");
    choose("Alpha.WAV");
    n = ask(fxparam_sound_key(), 1000);
    CHECK(fxparam_sound_key() == k + 1 && n == 300, "file: after the choice %d frames", n);

    /* replaced under the same name: a scan gives a new key and the new sound */
    k = fxparam_sound_key();
    impbank_scan(dir);
    CHECK(fxparam_sound_key() == k, "replace: an unchanged file got a new key");
    file("Alpha.WAV", 900);
    impbank_scan(dir);
    n = ask(fxparam_sound_key(), 1000);
    CHECK(fxparam_sound_key() > k && n == 900, "replace: %d frames", n);
    /* the same size at another time */
    k = fxparam_sound_key();
    snprintf(p, sizeof p, "%s/Alpha.WAV", dir);
    struct utimbuf then = { 1000000, 1000000 };
    CHECK(!utime(p, &then), "replace: utime");
    impbank_scan(dir);
    CHECK(fxparam_sound_key() > k, "replace: the changed time is not seen");

    /* gone: a new key, SPRING under it, and the help line says so; back again */
    k = fxparam_sound_key();
    gone("Alpha.WAV");
    impbank_scan(dir);
    CHECK(fxparam_sound_key() > k && says("Alpha.WAV not found"), "gone: %s", fxparam_help(FX_OBJECT));
    n = ask(fxparam_sound_key(), 2000);
    CHECK(n == RATE, "gone: %d frames, not SPRING", n);
    CHECK(says("Alpha.WAV not found"), "gone: %s", fxparam_help(FX_OBJECT));
    k = fxparam_sound_key();
    file("Alpha.WAV", 400);
    impbank_scan(dir);
    n = ask(fxparam_sound_key(), 1000);
    CHECK(fxparam_sound_key() > k && n == 400 && says("never fades"), "back: %d frames, %s", n, fxparam_help(FX_OBJECT));

    /* cannot be read, and the next choice does not inherit that */
    file("broken.wav", 0);
    impbank_scan(dir);
    choose("broken.wav");
    n = ask(fxparam_sound_key(), 2000);
    CHECK(n == RATE && says("broken.wav cannot be read"), "broken: %d frames, %s", n, fxparam_help(FX_OBJECT));
    choose("beta.wav");
    CHECK(strstr(fxparam_help(FX_OBJECT), "never fades"), "broken: the old state stayed");
    n = ask(fxparam_sound_key(), 1000);
    CHECK(n == 500 && says("never fades"), "broken: then %d frames", n);
    atomic_store(&port[0].want, 0);

    /* no slot asks: the file is looked at all the same, once */
    file("broken.wav", 0);
    fxparam_choose(""); impbank_file_sync();
    choose("broken.wav");
    CHECK(says("broken.wav cannot be read"), "unasked: %s", fxparam_help(FX_OBJECT));
    fxparam_file_state(0);
    SDL_Delay(600 * slow);
    CHECK(strstr(fxparam_help(FX_OBJECT), "never fades"), "unasked: looked at again");
    CHECK(!imp_live() || slot[0].cur, "unasked: an item was made");
    /* a newer choice does not get the old one's answer */
    for (int i = 0; i < 20; i++) {
        choose("");
        choose("broken.wav");
        SDL_Delay(i * 17 % 60);
        choose("beta.wav");
        CHECK(strstr(fxparam_help(FX_OBJECT), "never fades"), "late answer %d: %s", i, fxparam_help(FX_OBJECT));
    }
    SDL_Delay(600 * slow);
    CHECK(strstr(fxparam_help(FX_OBJECT), "never fades"), "late answer: %s", fxparam_help(FX_OBJECT));

    /* files chosen, scanned and replaced while every slot asks for the current one */
    audio_start(AU_FILES);
    static const char *const CYCLE[] = { "beta.wav", "gamma.Wav", "broken.wav", "nothing.wav", "Alpha.WAV" };
    unsigned r = 5;
    for (int i = 0; i < 300; i++) {
        choose(CYCLE[rnd(&r) % 5]);
        if (i % 7 == 3) file("gamma.Wav", 100 + i);
        if (i % 5 == 0) impbank_scan(dir);
        SDL_Delay(rnd(&r) % 8);
    }
    choose("beta.wav");
    SDL_Delay(1000 * slow);
    audio_stop();
    for (int i = 0; i < NP; i++)
        CHECK(slot[i].cur && slot[i].cur->key.arg == fxparam_sound_key() && cv_kernel_frames(slot[i].cur->k) == 500,
              "files changing, slot %d: not the chosen file", i);
    CHECK(strstr(fxparam_help(FX_OBJECT), "never fades"), "files changing: %s", fxparam_help(FX_OBJECT));
    impbank_stop();
    slots_free();
    CHECK(!imp_live(), "files: %d impulses left", imp_live());
    for (int i = 0; i < NP; i++) atomic_store(&port[i].want, 0);

    /* offline: the render looks, within a few blocks, and only once */
    impbank_start_ports(ports, NP, RATE, 1);
    choose("");
    choose("broken.wav");
    for (int i = 0; i < 3; i++) impbank_render(160);
    CHECK(strstr(fxparam_help(FX_OBJECT), "cannot be read"), "offline, unasked: %s", fxparam_help(FX_OBJECT));
    fxparam_file_state(0);
    for (int i = 0; i < 50; i++) impbank_render(160);
    CHECK(strstr(fxparam_help(FX_OBJECT), "never fades") && !imp_live(), "offline: looked at again");
    /* a slot that asks at once: what is made for it is the look */
    choose("");
    choose("broken.wav");
    atomic_store(&port[0].want, key(FX_OBJECT, fxparam_sound_key(), 0));
    impbank_render(160);
    CHECK(strstr(fxparam_help(FX_OBJECT), "cannot be read"), "offline, asked: %s", fxparam_help(FX_OBJECT));
    fxparam_file_state(0);
    for (int i = 0; i < 50; i++) impbank_render(160);
    CHECK(strstr(fxparam_help(FX_OBJECT), "never fades"), "offline, asked: read twice");
    impbank_stop();
    CHECK(!imp_live(), "offline files: %d impulses left", imp_live());
    atomic_store(&port[0].want, 0);

    fxparam_defaults();
    impbank_file_sync();
    /* no data folder that can be written: nothing happens */
    CHECK(impbank_scan("/proc/no/impulses") == 0 && !*fxparam_file(), "scan: no folder");
    gone("beta.wav"); gone("gamma.Wav"); gone("broken.wav"); gone("Alpha.WAV"); gone(".hidden.wav"); gone("notes.txt");
    rmdir(dir);
    *strrchr(dir, '/') = 0;
    rmdir(dir);
}

int main(void) {
    const char *e = getenv("IMPBANK_SLOW");
    if (e && atoi(e) > 1) slow = atoi(e);
    for (int i = 0; i < NP; i++) ports[i] = &port[i];
    what_is_throttled();
    tempo_glide();
    random_changes();
    start_and_stop();
    the_apps_slots();
    offline_render();
    own_files();
    if (fails) printf("impbank_test: %d failed\n", fails);
    else printf("impbank_test: passed\n");
    return fails != 0;
}
