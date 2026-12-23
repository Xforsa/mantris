/* MANTRIS - DRUM slots: eight per sound, the sound = the row. MIT License. */
#ifndef MANTRIS_DRUM_H
#define MANTRIS_DRUM_H
#include "mantris.h"
#define NDTYPE 9
#define DSLOTS 8
#define NDMODEL 5
enum { DK_TYPE, DK_MODEL, DK_TUNE, DK_DECAY, DK_COLOR, DK_SNAP, DK_LEVEL, DK_PAN };
/* the whole kit: a second kit B, how far toward it, how much a hard hit leans to it, how much each hit wanders */
enum { DK_KITB = 72, DK_MORPH, DK_VMORPH, DK_RMORPH };
enum { DT_KICK, DT_SNARE, DT_RIM, DT_HAT, DT_CLAP, DT_TOM, DT_PERC, DT_CYMBAL, DT_FX };
extern const char *const DTYPE_NAMES[NDTYPE];
extern const char *const DMODEL_NAMES[NDTYPE][NDMODEL];
static inline int choice8(float v, int n) { int i = (int)(v * (float)(n - 1) + 0.5f); return i < 0 ? 0 : (i >= n ? n - 1 : i); }
void drum_hit(int t, int r, float vel, int semis);
void drum_render(int t, float *L, float *R, float *K, int n);
void drum_all_off(int t);
int drum_active(int t);
float drum_even(float type, float model);
int drum_type(int t, int r);
#endif
