/* decks4all -- Copyright (C) 2026 Kim Schultz (@kimschultz.jpg, kimschultz.com.br)
 * SPDX-License-Identifier: GPL-3.0-or-later -- see LICENSE */
/* Stick effect settings: the rows of Settings > Effect settings, their
 * values, defaults and the stick curve (src/fxparam.c). No SDL here, so the
 * unit test builds without it. */
#ifndef FXPARAM_H
#define FXPARAM_H

#include <stddef.h>
#include <stdio.h>

/* the stick effects; OFF is no effect. New ones are appended: the numbers are saved. */
enum { FX_OFF, FX_LPF, FX_HPF, FX_ECHO, FX_REVERB, FX_ROLL, FX_GATE, FX_CRUSH, FX_FLANGER, FX_NOISE,
       FX_WASH, FX_FREEZE, FX_SWELL, FX_BURST, FX_OBJECT, NFX };

/* the stick curve: LINEAR x, SOFT x^2, HARD 1-(1-x)^2, SWITCH on/off */
enum { FXC_LINEAR, FXC_SOFT, FXC_HARD, FXC_SWITCH, NFXCURVE };

typedef struct { int curve, max, p[3]; } FxParam;   /* max in %, p: index into the row's choices */
extern FxParam g_fxp[NFX];
extern const char *FX_NAMES[NFX];                   /* the effects' full names */

void  fxparam_defaults(void);
void  fxparam_reset(int type);
int   fxparam_rows(int type);                        /* effect, curve, maximum, own rows, reset */
const char *fxparam_row_name(int type, int row);
void  fxparam_row_value(int type, int row, char *b, size_t n);
void  fxparam_row_change(int *type, int row, int dir);   /* row 0 changes *type, never to FX_OFF */
int   fxparam_row_repeats(int type, int row);        /* 1: a held LEFT / RIGHT goes on changing it */
int   fxparam_row_is_reset(int type, int row);
const char *fxparam_help(int type);                  /* the effect's line under the page, or NULL */
float fxparam_num(int type, int i);                  /* the number behind p[i] */
float fxparam_shape(int type, float x, int *on);     /* 0..1 -> curve, then maximum; *on: SWITCH state */
float fxparam_limit(int type, float x);              /* maximum only */
int   fxparam_load(const char *key, int v);          /* 1: the key was an effect key */
void  fxparam_save(FILE *f);

#endif
