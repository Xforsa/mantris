/* MANTRIS - the sequencer's hand-over to the tracks (audio flow only). MIT License. */
#ifndef MANTRIS_SEQ_H
#define MANTRIS_SEQ_H
#include "mantris.h"

typedef struct { int frame; float vel; uint32_t lock; uint8_t on, note, row, legato; } bev;
#define NBEV 128
extern bev BEV[NT][NBEV];     /* this block's notes per track, in time order */
extern int BEVN[NT];
extern volatile float REC_SKIP[NT][NROW]; extern volatile uint32_t REC_SKIPN[NT][NROW];      /* a step just recorded ahead of its time: the tick it is not to be played at */
extern int AUT_S[NT][2];      /* this block's automation: slot or -1, and value */
extern float AUT_V[NT][2];
/* a lane whose slot is AUT_TRICKS plays the tricks: byte 1 none, 2..17 trick 0..15, 18 BUILD (rising) */
#define AUT_TRICKS 0x100
extern volatile uint32_t SEQ_TRICK, SEQ_BUILDN, SEQ_LANDN, SEQ_BSTOPN; extern double SEQ_BUILD_AT, SEQ_LAND_AT;
/* a knob turned (or a trick pad pressed) over a lane of the playing clip: that lane rests until the clip starts again.
   AUT_HOLD[t] = lanes (bits 0, 1) | AUT_LAUNCH[t] << 8 at the time (control writes, audio reads) */
void seq_moved(const int *map);            /* the scenes changed places: what plays goes on from its new row */
int scene_blank(int s);                     /* (tools.c) no clip in it */
#define CLIP_STAY 0xFF                     /* a clip request: what waited for the bar does not happen */
extern volatile uint32_t AUT_HOLD[NT], AUT_LAUNCH[NT];

typedef struct {
  float bpm, step_sec;        /* a sixteenth in seconds */
  double tps;                 /* ticks per sample */
  double tick0;               /* the block's first tick */
  int playing, started;
} seq_info;
extern seq_info SEQ;

void seq_block(int n);
void seq_all_off(void);
double seq_tick_now(void);
#endif
