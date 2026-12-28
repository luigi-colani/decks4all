/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* The thread that makes the impulses the effect slots ask for (impport.h). */
#ifndef IMPBANK_H
#define IMPBANK_H
#include "impport.h"

#define IMPBANK_PORTS 4                  /* two decks, two stick actions */

/* serves the four slots of g_eng; `rate` as given to fx_init */
void impbank_start(int rate);
void impbank_start_ports(ImpPort **p, int n, int rate);
/* Joins the thread and frees what still waits in `ready` and `done`. What a
 * slot holds itself is the slot's (fx_drop_impulses). Fine without a start. */
void impbank_stop(void);

#endif
