/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* Impulse responses of the impulse effects, calculated and levelled. No SDL,
 * no threads; they allocate and take milliseconds, so never in the audio
 * callback. */
#ifndef IMPULSE_H
#define IMPULSE_H

enum { IMP_SPRING, IMP_PLATE, IMP_PIPE, IMP_CAN, NIMPOBJ };
typedef struct { float *l, *r; int frames; } Impulse;   /* from here: one block, r behind l */

/* the three makers: levelled, the same on every call; 0 = no memory */
int  imp_swell(Impulse *m, int rate, int frames);       /* peak at frames - CV_PART */
int  imp_burst(Impulse *m, int rate, float secs);
int  imp_object(Impulse *m, int rate, int object);
void imp_level(Impulse *m, int rate);                   /* the two loudness rules; silenced if no memory */
void imp_free(Impulse *m);                              /* one of the makers' */
int  imp_swell_frames(double bpm, float beats, int rate);   /* bpm <= 0: 120; halved until <= 1 s */

#endif
