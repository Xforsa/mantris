/* MANTRIS - the eight unusual engines: SWARM, ORBIT, RAIN, INSECT, BOW, BLOW, CHAOS, BYTE. They run inside a synth voice
   (so they get the filter, the envelopes, the LFOs and the matrix) and keep their own state here. MIT License. */
#ifndef MANTRIS_XENG_H
#define MANTRIS_XENG_H
#include "mantris.h"

#define XN 24                       /* particles, planets, drops, insects: at most this many per voice */
#define XNP 9                       /* the engine's own values: slots 0..8 */

/* the slots of each engine (aliases of slots 0..8 of track_t.p) */
enum { XW_COUNT, XW_CHAOS, XW_PULL, XW_SPREAD, XW_SHAPE, XW_EMIT, XW_LIFE, XW_TARGET, XW_WIDTH };          /* SWARM */
enum { XR_PLANETS, XR_CYCLE, XR_RATIOS, XR_DEGREES, XR_TIMBRE, XR_DECAY, XR_ECC, XR_DRIFT, XR_WIDTH };      /* ORBIT */
enum { XN_SURF, XN_DENS, XN_SIZE, XN_SCAT, XN_WIND, XN_SYNC, XN_DECAY, XN_BED, XN_WIDTH };                 /* RAIN */
enum { XI_SPEC, XI_RATE, XI_PULSE, XI_BUZZ, XI_CROWD, XI_DIST, XI_SYNC, XI_WANDER, XI_WIDTH };             /* INSECT */
enum { XB_PRESS, XB_SPEED, XB_POS, XB_BODY, XB_BRIGHT, XB_VIB, XB_ATTACK, XB_NOISE, XB_WIDTH };            /* BOW */
enum { XF_BREATH, XF_NOISE, XF_JET, XF_BORE, XF_VIB, XF_BRIGHT, XF_ATTACK, XF_CHIFF, XF_WIDTH };            /* BLOW */
enum { XC_SYS, XC_CHAOS, XC_TONE, XC_FOLD, XC_SPEED, XC_STEREO, XC_INDEX, XC_DRIFT, XC_WIDTH };            /* CHAOS */
enum { XY_FORM, XY_A, XY_B, XY_C, XY_BITS, XY_OCT, XY_SMOOTH, XY_SYNC, XY_WIDTH };                          /* BYTE */
enum { XK_MODEL, XK_HARD, XK_BELL, XK_BARK, XK_DECAY, XK_TREM, XK_TRATE, XK_STRETCH, XK_WIDTH };          /* KEYS */
enum { XO_REG, XO_PERC, XO_PDEC, XO_CLICK, XO_DRIVE, XO_ROTOR, XO_MODEL, XO_VIB, XO_WIDTH };               /* ORGAN */
enum { XS_SECTION, XS_BRIGHT, XS_BLOOM, XS_BITE, XS_ENS, XS_OCT, XS_SWELL, XS_VIB, XS_WIDTH };            /* STRINGS */
enum { XH_WAVE, XH_PW, XH_PWM, XH_ARP, XH_SPEED, XH_BITS, XH_VIB, XH_DROP, XH_WIDTH };                     /* CHIP */
enum { XM_MAT, XM_OMBAK, XM_HARD, XM_DECAY, XM_DAMP, XM_STRETCH, XM_MALLET, XM_BEND, XM_WIDTH };          /* METAL */
enum { XV_SET, XV_MOVE, XV_SPEED, XV_SPRAY, XV_PITCH, XV_REV, XV_SHAPE, XV_COUNT, XV_WIDTH };            /* CANVAS */
#define NEM 4                                   /* CANVAS emitters; their column, lane, size and density live in free slots */
extern const int CV_X[NEM], CV_Y[NEM], CV_SZ[NEM], CV_DN[NEM];
#define NVSET 3
#define NVMOVE 5
#define NVPITCH 5
#define NVG 24
enum { XP_A, XP_B, XP_C, XP_D, XP_BLEND, XP_PATH, XP_SPEED, XP_SIZE, XP_AMT };                     /* COMPASS */
#define XP_X 9                                  /* COMPASS: the orbit's centre (free slots) */
#define XP_Y 13
#define NPSPEC 12
#define NPBLEND 4
#define NPPATH 6
#define NPH 16
extern const char *const PSPEC_NAMES[NPSPEC], *const PBLEND_NAMES[NPBLEND], *const PPATH_NAMES[NPPATH];
float compass_partial(int spec, int k);   /* the amplitude of harmonic k+1 in a corner's spectrum */
enum { XQ_SRC, XQ_SLICES, XQ_MODE, XQ_SLICE, XQ_SPEED, XQ_REV, XQ_STUT, XQ_LEN, XQ_WIDTH, XQ_VAR };               /* CHOP */

#define NSWT 7
#define NORAT 6
#define NODEG 6
#define NSURF 5
#define NRSYNC 4
#define NSPEC 6
#define NBODY 4
#define NBORE 4
#define NCSYS 3
#define NBYTE 8
#define NKEYM 5
#define NOREG 8
#define NOMOD 3
#define NSECT 5
#define NCHW 7
#define NCARP 7
#define NCSPD 5
#define NMMAT 6
#define NQSRC 4
#define NQSTUT 5
extern const char *const SWT_NAMES[NSWT], *const ORAT_NAMES[NORAT], *const ODEG_NAMES[NODEG], *const SURF_NAMES[NSURF];
extern const char *const RSYNC_NAMES[NRSYNC], *const SPEC_NAMES[NSPEC], *const BODY_NAMES[NBODY], *const BORE_NAMES[NBORE];
extern const char *const CSYS_NAMES[NCSYS], *const BYTE_NAMES[NBYTE];
extern const char *const KEYM_NAMES[NKEYM], *const OREG_NAMES[NOREG], *const OMOD_NAMES[NOMOD], *const SECT_NAMES[NSECT];
extern const char *const CHW_NAMES[NCHW], *const CARP_NAMES[NCARP], *const CSPD_NAMES[NCSPD], *const MMAT_NAMES[NMMAT];
extern const char *const QSRC_NAMES[NQSRC], *const QSTUT_NAMES[NQSTUT];
extern const char *const VSET_NAMES[NVSET], *const VMOVE_NAMES[NVMOVE], *const VPITCH_NAMES[NVPITCH];

typedef struct {
  float ph[XN], lr[XN], tg[XN], vel[XN], a[XN], age[XN], life[XN], pan[XN], inc[XN];
  float next;
} x_swarm;
typedef struct {
  double beat; float ang[6], ph[6], mph[6], env[6], f[6], pan[6], hv[6]; int hits;
} x_orbit;
typedef struct {
  float f, ph, slope, env, dec, pan, z[3][2], c[3][2], g[3], ex; int type, on;
} x_drop;
typedef struct {
  double beat; float next, bed, bed2, wph; int last; x_drop d[12];
} x_rain;
typedef struct {
  double beat; float ph[6], aph[6], det[6], pan[6], off[6], z[6][2], wph[6], g[6], lp, cp[6];
} x_insect;
typedef struct {
  int w; float lp, bowv, vph, bz[2][2], dc[2];
} x_wave;                                 /* BOW and BLOW: the delay lines are the voice's string buffer */
typedef struct {
  float ph, pos, dc[2], sm[4], oct, xf; int sy, sy0;
} x_chaos;
typedef struct {
  double tt; float lp, dc;
} x_byte;
typedef struct {
  float ph[6], env[6], dec[6], amp[6], rat[6], mph, menv, mdec, nz, lp, lp2, dc;
} x_keys;
typedef struct {
  float ph[9], pph, penv, pdec, click, cz[2], lp, dc, onset;
} x_organ;
typedef struct {
  float ph[4], fenv, flp[2][2], fz[3][2], vph, age, dc;
} x_strings;
typedef struct {
  float ph, ph2, arpt, vage, drop, hold; int step; uint32_t lfsr; float nzv;
} x_chip;
typedef struct {
  float z[12][2], c[12][2], g[12], pan[12], exc, excn, bend, bendd;
} x_metal;
typedef struct {
  float pos, start, end, rate, seg, segpos, fade, gain; int rev, slice;
} x_chop;
typedef struct {
  float pos[NVG], rate[NVG], age[NVG], len[NVG], amp[NVG], pan[NVG]; signed char em[NVG], rev[NVG];
  float next[NEM];
} x_canvas;
typedef struct {
  float th, amp[NPH], tgt[NPH], ph, x, y, age, dc;
} x_compass;
typedef struct {
  int note, eng; float gate_s;
  union { x_swarm sw; x_orbit orb; x_rain rn; x_insect in; x_wave wv; x_chaos ch; x_byte by;
          x_keys ky; x_organ og; x_strings st; x_chip cp; x_metal mt; x_chop qc; x_canvas cv; x_compass cp2; } u;
} xstate;

extern const float O_RAT[NORAT][6], O_CYC[5], I_GRID[4]; extern const int O_DEG[NODEG][6];
#define CNL 16
#define NCMOVE 7
extern const char *const CMOVE_NAMES[NCMOVE];
extern volatile float CHPOS[NT];          /* CHAOS: which loop sounds now, 0 .. 16, between two: on the way from one to the next */
void chaos_shape(int sy, float c, float pos, float ph, float *x, float *y);   /* the loop as it sounds, on the screen: about -1 .. 1 */
extern volatile uint32_t BYTE_T[NT]; extern volatile float BYTE_R[NT];         /* BYTE: the counter now, and how fast it counts */
extern const int CHIP_ARP[NCARP][4];
extern volatile float XVIS[NT][XN][3];    /* what the picture draws: per engine its own meaning (audio writes) */

void xeng_init(float sr);
uint32_t byte_formula(int f, uint32_t t, uint32_t a, uint32_t b, uint32_t c);   /* BYTE: one sample (any flow) */
void xeng_defaults(int e, float *p);      /* the engine's own values when it is put on a track */
void xeng_start(int t, xstate *x, int eng, const float *xp, int note, float vel, float *buf, int fresh);
void xeng_control(int t, xstate *x, int eng, const float *xp, float hz, int gate, int vis);
void xeng_run(int t, xstate *x, int eng, const float *xp, float hz, int gate, float *buf, float *l, float *r);
/* the second six: KEYS, ORGAN, STRINGS, CHIP, METAL, CHOP (xeng2.c) */
void xeng2_init(float sr);
void xeng2_defaults(int e, float *p);
void xeng2_start(int t, xstate *x, int eng, const float *xp, int note, float vel, int fresh);
void xeng2_control(int t, xstate *x, int eng, const float *xp, float hz, int gate, int vis);
void xeng2_run(int t, xstate *x, int eng, const float *xp, float hz, int gate, float *l, float *r);
const uint8_t *organ_reg(int r);          /* the nine drawbars of a registration, 0..8 */
void chop_texture(int t, int kind, int var);   /* control flow: fill a CHOP track's source (0 VOICE, 1 BREAK, 2 STABS), four of each */
void canvas_texture(int t, int set);      /* control flow: four lanes of sound for CANVAS (0 AIR, 1 RHYTHM) */
extern volatile uint32_t EMBORN[NT][NEM];           /* CANVAS: grains each emitter has thrown */
extern volatile float EMX[NT][NEM], EMY[NT][NEM];   /* where the emitters are now (audio writes) */
extern volatile int GKIND[NT];            /* what the track's source holds now: -1 unknown, 100+k CHOP kinds, 3 recorded */
extern volatile float XROT[NT][2];        /* ORGAN rotor phases, KEYS tremolo phase (audio writes, the picture reads) */
#endif
