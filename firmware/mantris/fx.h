/* MANTRIS - effects (audio flow). MIT License. */
#ifndef MANTRIS_FX_H
#define MANTRIS_FX_H
#include "mantris.h"
extern const char *const DIST_NAMES[6];
extern double KICK_TICK;
const float *kick_dry(int t);              /* (audio) the track's own kicks in this block, before its inserts */
extern float TRK_ENV[NT];
extern double NOTE_TICK[NT];      /* the tick of each track's last note (GATE: NOTE) */
extern const float FX_DEF[FX_COUNT][4];
void fx_track(int t, float *L, float *R, int n);
void fx_master(float *kL, float *kR, float *dL, float *dR, float *mL, float *mR, float *sD, float *sR, float *outL, float *outR, int n);
float fx_curve(int c, float x);
#endif
