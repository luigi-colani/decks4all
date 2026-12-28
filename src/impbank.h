/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* The thread that makes the impulses the effect slots ask for (impport.h). */
#ifndef IMPBANK_H
#define IMPBANK_H
#include "impport.h"

#define IMPBANK_PORTS 4                  /* two decks, two stick actions */

/* Serves the four slots of g_eng; `rate` as given to fx_init. Offline there is
 * no thread: the render calls impbank_render before each block, so that the
 * same script gives the same bytes. */
void impbank_start(int rate, int offline);
void impbank_start_ports(ImpPort **p, int n, int rate, int offline);
/* Offline only, never in the audio callback: makes what is wanted, then counts
 * the `frames` about to be rendered. */
void impbank_render(int frames);
/* Joins the thread and frees what still waits in `ready` and `done`. What a
 * slot holds itself is the slot's (fx_drop_impulses). Fine without a start. */
void impbank_stop(void);

#endif
