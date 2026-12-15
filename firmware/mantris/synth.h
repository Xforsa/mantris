/* MANTRIS - the synth engines' parameter slots and shared state. MIT License. */
#ifndef MANTRIS_SYNTH_H
#define MANTRIS_SYNTH_H
#include "mantris.h"

/* slots of track_t.p[] for every synth engine (the same layout, each engine reads its own part) */
enum {
  SL_A_TAB, SL_A_POS, SL_A_WMODE, SL_A_WARP, SL_A_LVL, SL_A_OCT,
  SL_B_TAB, SL_B_POS, SL_B_WMODE, SL_B_WARP, SL_B_LVL, SL_B_SEMI,
  SL_UNI, SL_DETUNE, SL_BLEND, SL_SPREAD, SL_SUB, SL_NOISE, SL_B_FINE, SL_GLIDE,
  SL_FTYPE, SL_CUT, SL_RES, SL_DRIVE, SL_FENV, SL_KEYTRK,
  SL_A1, SL_D1, SL_S1, SL_R1, SL_A2, SL_D2, SL_S2, SL_R2,
  SL_L1SHAPE, SL_L1RATE, SL_L1SYNC, SL_L2SHAPE, SL_L2RATE, SL_L2SYNC,
  SL_MSRC0 = 40, SL_MDST0 = 48, SL_MAMT0 = 56,
  SL_MAC0 = 64,
  SL_VMODE = 68, SL_VELS, SL_EA, SL_EB, SL_EC, SL_ED, SL_LEVEL, SL_ACCENT,
  SL_A_W2, SL_A_W2A, SL_B_W2, SL_B_W2A,                       /* WAVE: the second warp of each oscillator (0 = none) */
};
/* engine aliases of the first slots */
enum { FM_R1 = 0, FM_R2, FM_R3, FM_R4, FM_L1, FM_L2, FM_L3, FM_L4, FM_D1, FM_D2, FM_D3, FM_D4 };        /* + SL_EA algo, SL_EB feedback */
enum { V_VOWA = 0, V_VOWB, V_MORPH, V_SHIFT, V_BREATH, V_VIBD, V_VIBR, V_TALK, V_SIZE };
enum { PL_MODE = 0, PL_BRIGHT, PL_DECAY, PL_POS, PL_EXC, PL_DAMP };
enum { PD_ENS = SL_EA, PD_ENSR = SL_EB, PD_PWM = SL_EC };
enum { G_POS = 0, G_SPRAY, G_SIZE, G_DENS, G_PRAND, G_REV, G_SPREAD, G_SRC, G_SCAN, G_EMIT };

int fm_carrier(int alg, int op);
int fm_mods(int alg, int op);                                       /* bit j: op j modulates this op */                                    /* an op the ear hears, not a modulator */
#define NFTYPE 11
#define NWARP 10
#define NLFO 8
#define NLSYNC 12
#define NMSRC 14
#define NMDST 29
extern const char *const FTYPE_NAMES[NFTYPE], *const WARP_NAMES[NWARP], *const LFO_NAMES[NLFO], *const LSYNC_NAMES[NLSYNC];
extern const char *const MSRC_NAMES[NMSRC], *const MDST_NAMES[NMDST], *const VMODE_NAMES[3];
extern const char *const PLUCK_NAMES[7], *const GSRC_NAMES[4], *const VOWEL_NAMES[5], *const ALGO_NAMES[11];
enum { D_NONE, D_PITCH, D_CUT, D_RES, D_DRIVE, D_AMP, D_PAN, D_L1R, D_L2R, D_SLOT0 };

static inline int choice(float v, int n) { int i = (int)(v * (float)(n - 1) + 0.5f); return i < 0 ? 0 : (i >= n ? n - 1 : i); }
static inline float choice_v(int i, int n) { return n > 1 ? (float)i / (float)(n - 1) : 0.0f; }

/* the picture: where the grains are (audio writes) */
#define GVN 24
extern volatile float GVIS[NT][GVN];      /* position 0..1, negative = none */
extern volatile float GVAMP[NT][GVN];
#define GMAX 400000                    /* 8.3 seconds */
extern float GSRC[NT][GMAX];
extern volatile int GLEN[NT];
void grain_texture(int t, int kind);       /* control flow: fill a track's grain source */
extern volatile float LFOV[NT][2];
/* THE SOUND AS IT IS NOW, for the pictures and the bars under the knobs (audio writes): every parameter with the LFOs,
   the envelopes, the matrix, the macros, the automation and the step's locks in it; the matrix's fourteen sources; the
   strongest the voices were before their filter (0 dB of the spectrum); the ensemble's phase; the instrument alone,
   before the track's effects */
extern volatile float PLIVE[NT][NP], MSRCV[NT][NMSRC], PREF[NT], ENSPH[NT];
extern volatile int PLIVE_ON[NT];
extern volatile float PNOW[NT], PKEY[NT];   /* the newest voice's pitch as it sounds (glide, LFO, matrix) and its key, in semitones */
extern volatile float UPH[NT][8];         /* the unison voices against the middle one, 0..1 of a cycle; [7]: oscillator B against A */
extern float SRING[NT][TRN];
extern volatile float PADPW[NT];
extern volatile float VFCUT[NT], VFRES[NT], VENV[NT][2], FMAMP[NT][4], VMORPH[NT], VVOX[NT][8][3];   /* VVOX: each voice's pitch now (-1 off), level, key held */ extern volatile int VFTYPE[NT], VSTG[NT][2];   /* the newest voice's filter and envelopes, for the pictures */         /* the LFOs now, -1..1 (audio writes) */
#endif
