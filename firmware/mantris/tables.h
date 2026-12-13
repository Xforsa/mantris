/* MANTRIS - wavetables. MIT License. */
#ifndef MANTRIS_TABLES_H
#define MANTRIS_TABLES_H
#include "mantris.h"
#define NTAB 29       /* 24 made, DRAWN, LAB 1-4 */
#define T_DRAWN 24
#define T_LAB 25
#define NLAB 4
#define NLABP 12      /* a LAB table's recipe: SOURCE A, SOURCE B, MODE, AMOUNT, TILT, ODD/EVEN, SMOOTH, SHIFT, FOLD, CRUSH, PHASE, SWEEP */
#define NLMODE 8
#define NLSWEEP 6
enum { LP_SRCA, LP_SRCB, LP_MODE, LP_AMT, LP_TILT, LP_ODD, LP_SMOOTH, LP_SHIFT, LP_FOLD, LP_CRUSH, LP_PHASE, LP_SWEEP };
extern const char *const LMODE_NAMES[NLMODE], *const LSWEEP_NAMES[NLSWEEP];
float lab_get(int u, int i);              /* 0..1 */
void lab_set(int u, int i, float v);      /* (drawing flow) the table is rebuilt soon */
void lab_reset(int u);                    /* back to its first recipe */
void lab_step(void);                      /* (drawing flow) build two frames of a changed table */
extern volatile int LAB_DIRTY;            /* a bit per LAB table */
#define NF 8          /* frames per table: the position morphs between them */
#define NMIP 9        /* band-limited copies: 511, 256, 128 .. 2 harmonics */
#define TL 1024
extern float WT[NTAB][NF][NMIP][TL];
extern const char *const TABLE_NAMES[NTAB];
void fft(float *re, float *im, int n, int inverse);
void table_draw(const float *pts, int n);

/* the copy for this pitch: dt = cycles per sample */
static inline int wt_mip(float dt)
{
  float h = dt * (float)TL;               /* 1.0 = the table's harmonics reach Nyquist at m 0 */
  if (h <= 1.0f) return 0;
  int m = (int)(vd_log2(h) + 0.999f);
  return m >= NMIP ? NMIP - 1 : m;
}
static inline float wt_read(int t, float pos, int mip, float ph)
{
  float fp = pos * (float)(NF - 1); int f0 = (int)fp; float fm = fp - (float)f0;
  if (f0 >= NF - 1) { f0 = NF - 1; fm = 0; }
  float x = ph * (float)TL; int i = (int)x; float m = x - (float)i; i &= TL - 1; int j = (i + 1) & (TL - 1);
  const float *a = WT[t][f0][mip];
  float va = a[i] + (a[j] - a[i]) * m;
  if (fm <= 0) return va;
  const float *b = WT[t][f0 + 1][mip];
  float vb = b[i] + (b[j] - b[i]) * m;
  return va + (vb - va) * fm;
}
#endif
