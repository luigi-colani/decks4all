/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* Partitioned convolution: a mono stream through a stereo impulse response of
 * any length (the impulse effects). No SDL, no threads. */
#ifndef CONVOLVE_H
#define CONVOLVE_H

#define CV_PART 512                       /* frames per part = delay of the output */

typedef struct CvKernel CvKernel;         /* spectra of one stereo impulse */
CvKernel *cv_kernel(const float *l, const float *r, int frames);   /* NULL: no memory */
void      cv_kernel_free(CvKernel *k);
int       cv_kernel_frames(const CvKernel *k);

typedef struct Conv Conv;                 /* input history of one slot */
Conv *conv_new(int max_frames);           /* longest impulse it will play; NULL: no memory */
void  conv_free(Conv *c);
void  conv_reset(Conv *c);                /* constant time: marks the history as empty */
/* out = in * k, delayed by CV_PART; `in` is mono, `out_lr` interleaved stereo
 * (2 * n floats, not the same memory as `in`). Never allocates.
 * With `next`, cross-fades from k to next over two parts and returns 1 once it
 * has arrived at next: from then on pass next as k (the old k may be freed).
 * `next` stays the same until then. k may be NULL (silence). */
int   conv_run(Conv *c, const CvKernel *k, const CvKernel *next, const float *in, float *out_lr, int n);

#endif
