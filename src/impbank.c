/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* Impulses take milliseconds to calculate and need memory, so the audio
 * callback only says what it wants (impport.h) and one thread of low priority
 * makes it. The audio thread never wakes this one: waking takes a lock. It
 * looks by itself, every 20 ms while a slot wants something and every 200 ms
 * otherwise. Each look goes round all slots and makes at most one impulse for
 * each, so none waits behind another's work.
 *
 * An offline render runs faster or slower than time, so it has no thread: the
 * render thread looks before each block (impbank_render), and the wait between
 * two swells is counted in rendered frames. That is as close to the live app as
 * a render that repeats exactly can be: there too an impulse arrives a moment
 * after it is asked for, here one block.
 *
 * A tempo that moves asks SWELL for a new length with nearly every block; a
 * slot gets a new one at most every 250 ms, always for what it wants then.
 *
 * The waits are SDL_Delay in short steps, not a timed semaphore: SDL times that
 * one by the wall clock, and the handheld's clock can be set while it runs
 * (sysclock.c), which would leave the thread asleep for the hours it was off. */
#include "od2.h"
#include "impbank.h"
#include "impulse.h"

#define LOOK_MS   20
#define IDLE_MS  200
#define SWELL_MS 250

static struct {
    SDL_Thread *thread;
    atomic_int quit;
    ImpPort *port[IMPBANK_PORTS];
    int n, rate, offline;
    uint64_t frames;                     /* offline: rendered so far */
    Uint32 due[IMPBANK_PORTS];           /* no new swell for the slot before this */
} g_bank;

static int quitting(void) { return atomic_load_explicit(&g_bank.quit, memory_order_relaxed); }

/* one slot, at `now` in ms; 1 if it wants something */
static int serve(int i, Uint32 now) {
    ImpPort *p = g_bank.port[i];
    imp_drop(p);                         /* also when the slot has to wait */
    uint64_t want = atomic_load_explicit(&p->want, memory_order_relaxed);
    if (!want) return 0;
    if (imp_unpack(want).type == FX_SWELL && !SDL_TICKS_PASSED(now, g_bank.due[i])) return 1;
    /* the want that was checked, not a newer one */
    if (imp_make(p, want, g_bank.rate) && imp_unpack(want).type == FX_SWELL) g_bank.due[i] = now + SWELL_MS;
    return 1;
}

static int bank_main(void *unused) {
    (void)unused;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    while (!quitting()) {
        int busy = 0;
        for (int i = 0; i < g_bank.n && !quitting(); i++) busy |= serve(i, SDL_GetTicks());
        for (int ms = busy ? LOOK_MS : IDLE_MS; ms > 0 && !quitting(); ms -= LOOK_MS) SDL_Delay(LOOK_MS);
    }
    return 0;
}

void impbank_render(int frames) {
    if (!g_bank.offline) return;
    Uint32 now = (Uint32)(g_bank.frames * 1000 / (uint64_t)g_bank.rate);
    for (int i = 0; i < g_bank.n; i++) serve(i, now);
    g_bank.frames += (uint64_t)frames;
}

void impbank_start_ports(ImpPort **p, int n, int rate, int offline) {
    impbank_stop();
    g_bank.n = n < IMPBANK_PORTS ? n : IMPBANK_PORTS;
    g_bank.rate = rate;
    g_bank.offline = offline;
    g_bank.frames = 0;
    Uint32 now = offline ? 0 : SDL_GetTicks();
    for (int i = 0; i < g_bank.n; i++) { g_bank.port[i] = p[i]; g_bank.due[i] = now; }
    if (offline) return;
    atomic_store(&g_bank.quit, 0);
    g_bank.thread = SDL_CreateThread(bank_main, "od2-impulses", NULL);
    /* without it SWELL, BURST and OBJECT leave the track as it is */
    if (!g_bank.thread) od2_log("impulses: no thread: %s", SDL_GetError());
}

void impbank_start(int rate, int offline) {
    ImpPort *p[IMPBANK_PORTS];
    for (int i = 0; i < IMPBANK_PORTS; i++) p[i] = &g_eng.deck[i / 2].fx[i % 2].imp;
    impbank_start_ports(p, IMPBANK_PORTS, rate, offline);
}

void impbank_stop(void) {
    if (g_bank.thread) {
        atomic_store(&g_bank.quit, 1);
        SDL_WaitThread(g_bank.thread, NULL);
        g_bank.thread = NULL;
    }
    for (int i = 0; i < g_bank.n; i++) {
        ImpPort *p = g_bank.port[i];
        imp_item_free(atomic_exchange(&p->ready, NULL));
        imp_drop(p);
        p->made = 0;                     /* after a new start: make it again */
    }
    g_bank.n = 0;
    g_bank.offline = 0;
}
