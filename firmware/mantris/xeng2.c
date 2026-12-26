/* MANTRIS - the second six engines. Like xeng.c they run inside a synth voice and keep their own state.
   KEYS     electric and acoustic keys: a tine, a reed, a sticky reed, a felt piano, a grand; bark, tremolo, autopan
   ORGAN    nine drawbars in eight registrations, percussion, key click, drive, a rotor, the scanner vibrato
   STRINGS  the string machine: strings, cello, choir, brass that blooms and bites, everything at once; the ensemble
   CHIP     the game chip: pulse with sweep, saw, triangle, noise, sync and ring, fast arpeggios, the drum drop
   METAL    struck metal in pairs that beat: gamelan bars, gong, kalimba, bell, singing bowl, steel pan
   CHOP     a slicing sampler: a voice, a break, chord stabs, a resample or the input, on keys or pitched
   MIT License. */
#include "xeng.h"
#include "synth.h"
#include "seq.h"

const char *const KEYM_NAMES[NKEYM] = { "TINE", "REED", "STICKY", "FELT", "GRAND" };
const char *const OREG_NAMES[NOREG] = { "JAZZ", "BALLAD", "GOSPEL", "ROCK", "FULL", "FLUTE", "REED", "SQUEAL" };
const char *const OMOD_NAMES[NOMOD] = { "WHEELS", "COMBO", "PIPES" };
const char *const SECT_NAMES[NSECT] = { "STRINGS", "CELLO", "CHOIR", "BRASS", "EVERYTHING" };
const char *const CHW_NAMES[NCHW] = { "PULSE", "SAW", "TRIANGLE", "NOISE", "SYNC", "RING", "PULSE+SAW" };
const int CHIP_ARP[NCARP][4] = { { 0, 0, 0, 0 }, { 0, 12, 0, 12 }, { 0, 4, 7, 12 }, { 0, 3, 7, 12 }, { 0, 4, 7, 10 }, { 0, 7, 12, 7 }, { 0, 2, 0, 2 } };
const char *const CARP_NAMES[NCARP] = { "OFF", "OCTAVE", "MAJOR", "MINOR", "SEVENTH", "POWER", "TRILL" };
const char *const CSPD_NAMES[NCSPD] = { "1/16", "1/32", "1/64", "50 HZ", "60 HZ" };
const char *const MMAT_NAMES[NMMAT] = { "GAMELAN", "GONG", "KALIMBA", "BELL", "BOWL", "STEEL PAN" };
const char *const QSRC_NAMES[NQSRC] = { "VOICE", "BREAK", "STABS", "MY SAMPLE" };
const char *const QSTUT_NAMES[NQSTUT] = { "OFF", "1/2", "1/4", "1/8", "1/16" };

const char *const VSET_NAMES[NVSET] = { "AIR", "RHYTHM", "MY SAMPLE" };
const char *const VMOVE_NAMES[NVMOVE] = { "STILL", "DRIFT", "ORBIT", "BOUNCE", "WANDER" };
const char *const VPITCH_NAMES[NVPITCH] = { "AS PLAYED", "OCTAVES", "FIFTHS", "CHORD", "SHIMMER" };
const int CV_X[NEM] = { 9, 10, 11, 12 }, CV_Y[NEM] = { 13, 14, 15, 18 }, CV_SZ[NEM] = { 70, 71, 72, 73 }, CV_DN[NEM] = { 76, 77, 78, 79 };
volatile float EMX[NT][NEM], EMY[NT][NEM]; volatile uint32_t EMBORN[NT][NEM];
static float EM_PH[NT][NEM], EM_VX[NT][NEM], EM_VY[NT][NEM], EM_BX[NT][NEM], EM_BY[NT][NEM];
const char *const PSPEC_NAMES[NPSPEC] = { "SAW", "SQUARE", "SINE", "ORGAN", "BELL", "VOICE AH", "VOICE OO", "GLASS", "HOLLOW", "BRASS", "METAL", "BUZZ" };
const char *const PBLEND_NAMES[NPBLEND] = { "MIX", "RING", "PHASE", "BEND" };
const char *const PPATH_NAMES[NPPATH] = { "STILL", "CIRCLE", "EIGHT", "DIAMOND", "SWEEP", "WANDER" };
float compass_partial(int spec, int k)
{
  float n = (float)(k + 1);
  switch (spec) {
  case 0: return 1.0f / n;
  case 1: return (k & 1) ? 0 : 1.0f / n;
  case 2: return k == 0 ? 1.0f : 0;
  case 3: { static const float O[NPH] = { 1, 0.8f, 0.6f, 0.7f, 0, 0.4f, 0, 0.5f, 0, 0, 0, 0.2f, 0, 0, 0, 0.25f }; return O[k]; }
  case 4: { static const float B[NPH] = { 0.6f, 0.1f, 0.5f, 0, 0.7f, 0, 0.3f, 0, 0.45f, 0, 0, 0.3f, 0, 0.2f, 0, 0.1f }; return B[k]; }
  case 5: { float f = n * 220.0f; return (0.9f * vd_exp2(-((f - 750) * (f - 750)) / 60000.0f) + 0.6f * vd_exp2(-((f - 1200) * (f - 1200)) / 80000.0f) + 0.15f) / (0.6f + n * 0.15f); }
  case 6: { float f = n * 220.0f; return (vd_exp2(-((f - 400) * (f - 400)) / 30000.0f) + 0.4f * vd_exp2(-((f - 800) * (f - 800)) / 40000.0f) + 0.05f) / (0.5f + n * 0.2f); }
  case 7: return (k == 0 ? 0.5f : 0) + (k >= 6 && k <= 12 ? 0.35f / (1.0f + vd_absf(n - 9.0f) * 0.4f) : 0);
  case 8: return (k & 1) ? 0 : 1.0f / (n * n) + (k == 2 ? 0.3f : 0);
  case 9: return n <= 6 ? 0.4f + 0.1f * n : 1.0f / (n - 4.0f);
  case 10: return (k * 7 + 3) % 5 < 2 ? 0.6f / vd_sqrt(n) : 0.05f;
  default: return 0.8f;
  }
}
volatile int GKIND[NT] = { -1, -1, -1, -1, -1, -1, -1, -1 };
volatile float XROT[NT][2];
static float SR = 48000.0f, ISR = 1.0f / 48000.0f;
#define CR 16

static inline float urand(int t) { return (float)(trand(t) >> 8) * (1.0f / 16777216.0f); }
static inline float frand(int t) { return urand(t) * 2.0f - 1.0f; }
static inline float wrap1(float x) { return x - (float)(int)x; }

void xeng2_init(float sr) { SR = sr; ISR = 1.0f / sr; }

void xeng2_defaults(int e, float *p)
{
  for (int i = 0; i < 20; i++) p[i] = 0;
  switch (e) {
  case E_KEYS: p[XK_MODEL] = 0; p[XK_HARD] = 0.5f; p[XK_BELL] = 0.4f; p[XK_BARK] = 0.3f; p[XK_DECAY] = 0.5f; p[XK_TREM] = 0.2f;
    p[XK_TRATE] = 0.4f; p[XK_STRETCH] = 0.3f; p[XK_WIDTH] = 0.5f; break;
  case E_ORGAN: p[XO_REG] = 0; p[XO_PERC] = choice_v(2, 3); p[XO_PDEC] = 0.4f; p[XO_CLICK] = 0.4f; p[XO_DRIVE] = 0.25f;
    p[XO_ROTOR] = choice_v(1, 3); p[XO_MODEL] = 0; p[XO_VIB] = 0.3f; p[XO_WIDTH] = 0.7f; break;
  case E_STRINGS: p[XS_SECTION] = 0; p[XS_BRIGHT] = 0.5f; p[XS_BLOOM] = 0.4f; p[XS_BITE] = 0.3f; p[XS_ENS] = 0.6f; p[XS_OCT] = 0.3f;
    p[XS_SWELL] = 0.3f; p[XS_VIB] = 0.2f; p[XS_WIDTH] = 0.7f; break;
  case E_CHIP: p[XH_WAVE] = 0; p[XH_PW] = 0.5f; p[XH_PWM] = 0.3f; p[XH_ARP] = 0; p[XH_SPEED] = choice_v(1, NCSPD); p[XH_BITS] = 0.3f;
    p[XH_VIB] = 0.3f; p[XH_DROP] = 0; p[XH_WIDTH] = 0.3f; break;
  case E_METAL: p[XM_MAT] = 0; p[XM_OMBAK] = 0.45f; p[XM_HARD] = 0.6f; p[XM_DECAY] = 0.5f; p[XM_DAMP] = 0.3f; p[XM_STRETCH] = 0.5f;
    p[XM_MALLET] = 0.3f; p[XM_BEND] = 0.5f; p[XM_WIDTH] = 0.8f; break;
  case E_CANVAS: p[XV_SET] = 0; p[XV_MOVE] = choice_v(1, NVMOVE); p[XV_SPEED] = 0.3f; p[XV_SPRAY] = 0.25f; p[XV_PITCH] = 0;
    p[XV_REV] = 0.15f; p[XV_SHAPE] = 0.3f; p[XV_COUNT] = choice_v(2, 4); p[XV_WIDTH] = 0.8f;
    { static const float X0[NEM] = { 0.15f, 0.55f, 0.3f, 0.8f }, Y0[NEM] = { 0, 1.0f / 3, 2.0f / 3, 1 };
      for (int k = 0; k < NEM; k++) { p[CV_X[k]] = X0[k]; p[CV_Y[k]] = Y0[k]; p[CV_SZ[k]] = 0.35f + 0.1f * (float)k; p[CV_DN[k]] = 0.45f; } }
    break;
  case E_COMPASS: p[XP_A] = choice_v(0, NPSPEC); p[XP_B] = choice_v(5, NPSPEC); p[XP_C] = choice_v(7, NPSPEC); p[XP_D] = choice_v(1, NPSPEC);
    p[XP_BLEND] = 0; p[XP_PATH] = choice_v(1, NPPATH); p[XP_SPEED] = 0.35f; p[XP_SIZE] = 0.5f; p[XP_AMT] = 0.3f; p[XP_X] = 0.5f; p[XP_Y] = 0.5f; break;
  case E_CHOP: p[XQ_SRC] = 0; p[XQ_SLICES] = 1; p[XQ_MODE] = 0; p[XQ_SLICE] = 0; p[XQ_SPEED] = 0.5f; p[XQ_REV] = 0; p[XQ_STUT] = 0;
    p[XQ_LEN] = 1; p[XQ_WIDTH] = 0.3f; break;
  }
}

/* ---- KEYS ------------------------------------------------------------------------------------------------------- */
/* partial ratios per model; FELT and GRAND are stretched by STRETCH (piano inharmonicity) */
static const float K_RAT[NKEYM][6] = {
  { 1, 2, 3, 4.02f, 7.1f, 9.0f }, { 1, 2, 3, 4, 5, 6 }, { 1, 2, 3.01f, 5.4f, 6, 8.3f }, { 1, 2, 3, 4, 5, 6 }, { 1, 2, 3, 4, 5, 6 } };
static const float K_AMP[NKEYM][6] = {
  { 1, 0.12f, 0.05f, 0.04f, 0.25f, 0.06f }, { 1, 0.6f, 0.45f, 0.3f, 0.2f, 0.12f }, { 1, 0.5f, 0.35f, 0.3f, 0.1f, 0.2f },
  { 1, 0.35f, 0.15f, 0.08f, 0.04f, 0.02f }, { 1, 0.6f, 0.4f, 0.28f, 0.2f, 0.14f } };

/* ---- ORGAN ------------------------------------------------------------------------------------------------------ */
static const float O_FOOT[9] = { 0.5f, 1.5f, 1, 2, 3, 4, 5, 6, 8 };
static const uint8_t O_REG[NOREG][9] = {
  { 8, 8, 8, 0, 0, 0, 0, 0, 0 }, { 8, 3, 8, 0, 0, 0, 0, 0, 0 }, { 8, 8, 8, 6, 0, 0, 0, 0, 4 }, { 8, 8, 8, 8, 0, 0, 0, 0, 8 },
  { 8, 8, 8, 8, 8, 8, 8, 8, 8 }, { 0, 0, 8, 4, 0, 0, 0, 0, 0 }, { 0, 0, 8, 0, 8, 0, 6, 0, 0 }, { 8, 0, 0, 0, 0, 0, 8, 8, 8 } };
const uint8_t *organ_reg(int r) { return O_REG[r < 0 ? 0 : r >= NOREG ? NOREG - 1 : r]; }
static float ROT_H[NT], ROT_D[NT], ROT_SH[NT], ROT_SD[NT];          /* rotor phases and speeds (audio flow) */
static float TREM_PH[NT];

/* ---- METAL ------------------------------------------------------------------------------------------------------ */
static const float M_RAT[NMMAT][6] = {
  { 1, 2.76f, 5.40f, 8.93f, 13.34f, 18.64f }, { 1, 1.52f, 2.0f, 2.41f, 3.0f, 3.98f }, { 1, 2.0f, 3.02f, 5.9f, 9.5f, 16.7f },
  { 0.5f, 1, 1.2f, 1.5f, 2.0f, 2.5f }, { 1, 2.71f, 5.12f, 8.27f, 12.1f, 16.5f }, { 1, 2, 3, 4, 5.02f, 6 } };
static const float M_AMP[NMMAT][6] = {
  { 1, 0.5f, 0.25f, 0.12f, 0.06f, 0.03f }, { 1, 0.7f, 0.6f, 0.4f, 0.3f, 0.2f }, { 1, 0.08f, 0.15f, 0.3f, 0.12f, 0.08f },
  { 0.7f, 1, 0.6f, 0.4f, 0.5f, 0.25f }, { 1, 0.45f, 0.3f, 0.2f, 0.1f, 0.05f }, { 1, 0.6f, 0.35f, 0.25f, 0.1f, 0.06f } };
static const float M_DEC[NMMAT] = { 5.0f, 8.0f, 2.5f, 6.0f, 12.0f, 2.2f };

static void metal_tune(x_metal *s, const float *xp, float hz, int mat)
{
  float st = (xp[XM_STRETCH] - 0.5f) * 0.3f, omb = xp[XM_OMBAK] * xp[XM_OMBAK] * 9.0f;
  float dec = M_DEC[mat] * (0.15f + xp[XM_DECAY] * xp[XM_DECAY] * 2.5f), damp = xp[XM_DAMP];
  for (int k = 0; k < 12; k++) {
    int m = k % 6, side = k / 6;
    float r = M_RAT[mat][m]; r = r > 1 ? 1 + (r - 1) * (1 + st) : r;
    float f = hz * r * s->bend + (side ? omb * (r < 1 ? 1 : r) * 0.5f + omb * 0.5f : 0);
    if (f > SR * 0.45f || f < 20) { s->g[k] = 0; continue; }
    float tk = dec / (1.0f + (float)m * (0.3f + damp * 2.5f));
    float rr = 1.0f - 6.91f / (tk * SR);
    float w = f * ISR;
    s->c[k][0] = 2.0f * rr * vd_sin(w + 0.25f); s->c[k][1] = -rr * rr;
    float hard = 0.2f + xp[XM_HARD] * 0.8f;
    float a = M_AMP[mat][m] * (m == 0 ? 1 : hard) / (1.0f + (float)m * (1.0f - hard));
    s->g[k] = a * vd_absf(vd_sin(w)) * 0.5f;
  }
}

/* ---- CHOP ------------------------------------------------------------------------------------------------------- */
static const int Q_SL[3] = { 4, 8, 16 };
static const float Q_ST[NQSTUT] = { 0, 2, 4, 8, 16 };

void xeng2_start(int t, xstate *x, int eng, const float *xp, int note, float vel, int fresh)
{
  float hz = vd_mtof((float)note);
  switch (eng) {
  case E_KEYS: { x_keys *s = &x->u.ky;
    int m = choice(xp[XK_MODEL], NKEYM);
    float key = clampf(((float)note - 36.0f) / 60.0f, 0, 1);
    float dec = (1.0f + xp[XK_DECAY] * xp[XK_DECAY] * 12.0f) * (1.3f - key);
    float B = (m >= 3 ? xp[XK_STRETCH] * 0.0012f : 0) * (0.3f + key * 2.0f);
    float hard = clampf(xp[XK_HARD] * 0.6f + vel * 0.6f, 0, 1.2f);
    for (int k = 0; k < 6; k++) {
      float n = K_RAT[m][k];
      s->rat[k] = m >= 3 ? n * vd_sqrt(1.0f + B * n * n) : n;
      float tk = dec / (1.0f + (float)k * (m == 0 && k == 4 ? 6.0f : 0.8f));
      s->dec[k] = 1.0f - 6.91f / (tk * SR / CR);
      s->amp[k] = K_AMP[m][k] * (k == 0 ? 1 : hard * (m == 0 && k == 4 ? xp[XK_BELL] * 2.0f : 1));
      if (fresh) s->ph[k] = 0;
      s->env[k] = 1;
    }
    s->menv = 0.4f + hard * (m == 0 ? 2.2f : m == 1 ? 1.2f : 0.6f) * (0.3f + xp[XK_BELL]);
    s->mdec = 1.0f - 6.91f / ((0.05f + 0.25f * (1 - hard * 0.5f)) * SR / CR);
    s->nz = m >= 3 ? 0.25f * hard : 0.05f * hard;
    if (fresh) { s->mph = 0; s->lp = s->lp2 = s->dc = 0; }
    break; }
  case E_ORGAN: { x_organ *s = &x->u.og;
    if (fresh) { for (int k = 0; k < 9; k++) s->ph[k] = urand(t); s->pph = 0; s->lp = s->dc = 0; s->cz[0] = s->cz[1] = 0; }
    s->penv = choice(xp[XO_PERC], 3) ? 1.0f : 0.0f;
    s->pdec = 1.0f - 6.91f / ((0.15f + xp[XO_PDEC] * 1.2f) * SR / CR);
    s->click = xp[XO_CLICK] * (0.6f + vel * 0.4f); s->onset = 0;
    break; }
  case E_STRINGS: { x_strings *s = &x->u.st;
    if (fresh) { for (int k = 0; k < 4; k++) s->ph[k] = urand(t); for (int i = 0; i < 2; i++) s->flp[i][0] = s->flp[i][1] = 0;
      for (int i = 0; i < 3; i++) s->fz[i][0] = s->fz[i][1] = 0; s->dc = 0; }
    s->fenv = 0; s->age = 0; s->vph = urand(t);
    break; }
  case E_CHIP: { x_chip *s = &x->u.cp;
    if (fresh) { s->ph = 0; s->ph2 = 0; s->lfsr = 0x7FFFu; s->nzv = 0; s->hold = 0; }
    s->arpt = 0; s->step = 0; s->vage = 0; s->drop = xp[XH_DROP] * 36.0f;
    break; }
  case E_METAL: { x_metal *s = &x->u.mt;
    int mat = choice(xp[XM_MAT], NMMAT);
    s->bend = 1.0f + (xp[XM_BEND] - 0.5f) * (mat == 1 ? 0.12f : 0.04f); s->bendd = 1.0f - 6.91f / (0.4f * SR / CR);
    if (fresh) for (int k = 0; k < 12; k++) s->z[k][0] = s->z[k][1] = 0;
    for (int k = 0; k < 12; k++) s->pan[k] = (k < 6 ? -1.0f : 1.0f) * xp[XM_WIDTH] * 0.8f + frand(t) * 0.15f;
    metal_tune(s, xp, hz, mat);
    s->exc = (0.0004f + (1.0f - xp[XM_HARD]) * 0.004f) * SR * (1.4f - vel * 0.4f);
    s->excn = 0;
    break; }
  case E_COMPASS: { x_compass *s = &x->u.cp2;
    if (fresh) { s->th = 0; for (int k = 0; k < NPH; k++) s->amp[k] = 0; s->dc = 0; }
    s->age = 0; s->ph = choice(xp[XP_PATH], NPPATH) == 5 ? urand(t) : 0;
    (void)hz; (void)vel; (void)note;
    break; }
  case E_CANVAS: { x_canvas *s = &x->u.cv;
    if (fresh) for (int g = 0; g < NVG; g++) s->age[g] = s->len[g] = 0;
    for (int k = 0; k < NEM; k++) s->next[k] = (float)k * 0.004f * SR;     /* every emitter speaks at once, a hair apart */
    (void)hz; (void)vel; (void)note;
    break; }
  case E_CHOP: { x_chop *s = &x->u.qc;
    int len = GLEN[t]; if (len < 1000) { s->gain = 0; s->end = 0; break; }
    int ns = Q_SL[choice(xp[XQ_SLICES], 3)];
    int md = choice(xp[XQ_MODE], 3);        /* KEYS: each key its slice. WHOLE: all of it, the keys pitch it. PITCHED: one slice */
    if (md == 1) ns = 1;
    int sl = md == 0 ? ((note - 48) % ns + ns + choice(xp[XQ_SLICE], 16)) % ns : choice(xp[XQ_SLICE], 16) % ns;
    float sz = (float)len / (float)ns;
    s->slice = sl;
    s->start = sz * (float)sl; s->end = s->start + sz * (0.08f + 0.92f * xp[XQ_LEN]);
    float sp = vd_exp2((xp[XQ_SPEED] - 0.5f) * 2.0f);
    s->rate = md ? sp * vd_exp2(((float)note - 60.0f) / 12.0f) : sp;
    s->rev = urand(t) < xp[XQ_REV];
    int st = choice(xp[XQ_STUT], NQSTUT);
    s->seg = st ? (s->end - s->start) / Q_ST[st] : 0;
    s->pos = 0; s->segpos = 0; s->fade = 0; s->gain = 1;
    break; }
  }
}

void xeng2_control(int t, xstate *x, int eng, const float *xp, float hz, int gate, int vis)
{
  float dt = (float)CR * ISR;
  float bps = (SEQ.bpm > 20 ? SEQ.bpm : 120.0f) / 60.0f;
  switch (eng) {
  case E_KEYS: { x_keys *s = &x->u.ky;
    for (int k = 0; k < 6; k++) s->env[k] *= gate ? s->dec[k] : s->dec[k] * s->dec[k];
    s->menv *= s->mdec; s->nz *= 0.8f;
    if (vis) { TREM_PH[t] = wrap1(TREM_PH[t] + dt * (1.0f + xp[XK_TRATE] * 8.0f)); XROT[t][0] = TREM_PH[t]; }
    break; }
  case E_ORGAN: { x_organ *s = &x->u.og;
    s->penv *= s->pdec;
    if (vis) {
      int ro = choice(xp[XO_ROTOR], 3);
      /* the cabinet turns with the song: SLOW a turn of the horn every two beats, FAST three turns a beat; the drum under
         it the same, only slower to get there, so low registers move with the picture too. It still needs its second to speed up, then it falls in with the beat */
      float ht = ro == 2 ? 3.0f : ro == 1 ? 0.5f : 0, dt2 = ht, th = ht * bps, td = dt2 * bps;
      ROT_SH[t] += (th - ROT_SH[t]) * (th > ROT_SH[t] ? 0.0035f : 0.002f);     /* the horn speeds up in about a second */
      ROT_SD[t] += (td - ROT_SD[t]) * (td > ROT_SD[t] ? 0.0008f : 0.0005f);    /* the drum takes longer */
      float ph = 0, pd = 0;
      if (VZ.playing && ro) { double q = (double)VZ.tickf / PPQ; float d;
        if (vd_absf(ROT_SH[t] - th) < th * 0.05f) { d = (float)(q * ht - (double)(long)(q * ht)) - ROT_H[t]; if (d > 0.5f) d -= 1; if (d < -0.5f) d += 1; ph = d * 0.004f; }
        if (vd_absf(ROT_SD[t] - td) < td * 0.05f) { d = (float)(q * dt2 - (double)(long)(q * dt2)) - ROT_D[t]; if (d > 0.5f) d -= 1; if (d < -0.5f) d += 1; pd = d * 0.004f; } }
      ROT_H[t] = wrap1(ROT_H[t] + ROT_SH[t] * dt + ph + 1.0f); ROT_D[t] = wrap1(ROT_D[t] + ROT_SD[t] * dt + pd + 1.0f);
      { float rot = ROT_SH[t] > 0.05f ? 1.0f : ROT_SH[t] * 20.0f, horn = vd_sin(ROT_H[t]), w = xp[XO_WIDTH];          /* what each ear gets of the horn, the percussion and the click */
        XVIS[t][0][0] = 1.0f - rot * 0.35f * (1.0f + horn) * 0.5f * (1 + w); XVIS[t][0][1] = 1.0f - rot * 0.35f * (1.0f - horn) * 0.5f * (1 + w); XVIS[t][0][2] = s->penv; XVIS[t][1][0] = clampf(s->click, 0, 1); XVIS[t][1][1] = rot; XVIS[t][1][2] = 1; }
      XROT[t][0] = ROT_H[t]; XROT[t][1] = ROT_D[t];
    }
    break; }
  case E_STRINGS: { x_strings *s = &x->u.st;
    s->age += dt;
    int sec = choice(xp[XS_SECTION], NSECT);
    float bloom = 0.05f + xp[XS_BLOOM] * 1.5f;
    float target = gate ? 1.0f : 0.0f;
    s->fenv += (target - s->fenv) * (gate ? dt / bloom : dt / 0.4f);
    { float bite = xp[XS_BITE] * (sec == 3 || sec == 4 ? 1.0f : 0.55f) * vd_exp2(-s->age * 14.0f); s->fenv = clampf(s->fenv + bite * 0.08f, 0, 1.6f); }
    s->vph = wrap1(s->vph + dt * 5.3f);
    break; }
  case E_CHIP: { x_chip *s = &x->u.cp;
    s->vage += dt;
    int sp = choice(xp[XH_SPEED], NCSPD);
    float rate = sp == 3 ? 50.0f : sp == 4 ? 60.0f : bps * (sp == 0 ? 4.0f : sp == 1 ? 8.0f : 16.0f);
    s->arpt += dt * rate; while (s->arpt >= 1) { s->arpt -= 1; s->step++; }
    s->drop *= 1.0f - dt * 18.0f;
    if (vis) { XVIS[t][0][0] = (float)(s->step & 3); XVIS[t][0][1] = s->drop; XVIS[t][0][2] = s->vage; }
    break; }
  case E_METAL: { x_metal *s = &x->u.mt;
    float target = 1.0f;
    s->bend += (target - s->bend) * (1.0f - s->bendd);
    if (choice(xp[XM_MAT], NMMAT) == 1 || vd_absf(s->bend - 1.0f) > 0.0005f) metal_tune(s, xp, hz, choice(xp[XM_MAT], NMMAT));
    if (!gate) for (int k = 0; k < 12; k++) s->g[k] *= 1.0f;  /* metal rings on: the amp envelope's release decides */
    break; }
  case E_COMPASS: { x_compass *s = &x->u.cp2;
    const float *P = PCUR[t];
    s->age += dt;
    int path = choice(xp[XP_PATH], NPPATH);
    float sp = (0.05f + xp[XP_SPEED] * xp[XP_SPEED] * 2.0f) * bps * 0.25f, r = xp[XP_SIZE] * 0.5f;
    s->ph = wrap1(s->ph + dt * sp);
    float cxp = clampf(P[XP_X], 0, 1), cyp = clampf(P[XP_Y], 0, 1), a = s->ph, x = cxp, y = cyp;
    switch (path) {
    case 1: x += r * vd_sin(a); y += r * vd_sin(a + 0.25f); break;
    case 2: x += r * vd_sin(a); y += r * vd_sin(wrap1(a * 2.0f)) * 0.7f; break;
    case 3: { float q = a * 4.0f; int sgm = (int)q; float f = q - (float)sgm; static const float DX[5] = { 1, 0, -1, 0, 1 }, DY[5] = { 0, 1, 0, -1, 0 };
      x += r * (DX[sgm] + (DX[sgm + 1] - DX[sgm]) * f); y += r * (DY[sgm] + (DY[sgm + 1] - DY[sgm]) * f); break; }
    case 4: x += r * (a < 0.5f ? 4.0f * a - 1.0f : 3.0f - 4.0f * a); break;
    case 5: x += r * (0.7f * vd_sin(a) + 0.3f * vd_sin(wrap1(a * 3.7f + 0.2f))); y += r * (0.6f * vd_sin(wrap1(a * 1.3f + 0.5f)) + 0.4f * vd_sin(wrap1(a * 2.9f))); break;
    default: break;
    }
    s->x = clampf(x, 0, 1); s->y = clampf(y, 0, 1);
    if (vis) { XVIS[t][0][0] = s->x; XVIS[t][0][1] = s->y; XVIS[t][0][2] = 1; }
    int A = choice(xp[XP_A], NPSPEC), B = choice(xp[XP_B], NPSPEC), C = choice(xp[XP_C], NPSPEC), D = choice(xp[XP_D], NPSPEC);
    float wa = (1 - s->x) * (1 - s->y), wb = s->x * (1 - s->y), wc = (1 - s->x) * s->y, wd = s->x * s->y, sum = 0;
    for (int k = 0; k < NPH; k++) {
      float v = wa * compass_partial(A, k) + wb * compass_partial(B, k) + wc * compass_partial(C, k) + wd * compass_partial(D, k);
      if (hz * (float)(k + 1) > SR * 0.45f) v = 0;
      s->tgt[k] = v; sum += v;
      if (vis && k + 1 < XN) { XVIS[t][k + 1][0] = v; XVIS[t][k + 1][2] = 1; }
    }
    float nrm = sum > 0.01f ? 1.4f / (0.6f + sum) : 0;
    for (int k = 0; k < NPH; k++) { s->tgt[k] *= nrm; s->amp[k] += (s->tgt[k] - s->amp[k]) * 0.3f; }
    break; }
  case E_CANVAS: { x_canvas *s = &x->u.cv;
    const float *P = PCUR[t];
    int ne = 1 + choice(xp[XV_COUNT], 4), mv = choice(xp[XV_MOVE], NVMOVE);
    if (vis) {
      float sp = (0.02f + xp[XV_SPEED] * xp[XV_SPEED] * 0.8f) * bps;     /* cycles a second */
      for (int k = 0; k < NEM; k++) {
        float bx = clampf(P[CV_X[k]], 0, 1), by = clampf(P[CV_Y[k]], 0, 1), x0 = bx, y0 = by;
        EM_PH[t][k] = wrap1(EM_PH[t][k] + dt * sp * (1.0f + 0.13f * (float)k));
        float ph = EM_PH[t][k];
        switch (mv) {
        case 1: x0 = bx + 0.12f * vd_sin(ph) + 0.05f * vd_sin(wrap1(ph * 2.3f + 0.3f)); y0 = by + 0.08f * vd_sin(wrap1(ph * 1.7f + 0.6f)); break;
        case 2: x0 = bx + 0.14f * vd_sin(ph); y0 = by + 0.14f * vd_sin(ph + 0.25f); break;
        case 3: case 4: {
          if (EM_VX[t][k] == 0 && EM_VY[t][k] == 0) { EM_VX[t][k] = 0.6f + 0.1f * (float)k; EM_VY[t][k] = 0.45f - 0.2f * (float)k; EM_BX[t][k] = bx; EM_BY[t][k] = by; }
          if (mv == 4) { EM_VX[t][k] += frand(t) * 0.08f; EM_VY[t][k] += frand(t) * 0.08f;
            float m = vd_sqrt(EM_VX[t][k] * EM_VX[t][k] + EM_VY[t][k] * EM_VY[t][k]) + 1e-6f; EM_VX[t][k] *= 0.7f / m; EM_VY[t][k] *= 0.7f / m; }
          EM_BX[t][k] += EM_VX[t][k] * sp * dt * 0.5f; EM_BY[t][k] += EM_VY[t][k] * sp * dt * 0.5f;
          if (EM_BX[t][k] < 0) { EM_BX[t][k] = -EM_BX[t][k]; EM_VX[t][k] = vd_absf(EM_VX[t][k]); }
          if (EM_BX[t][k] > 1) { EM_BX[t][k] = 2 - EM_BX[t][k]; EM_VX[t][k] = -vd_absf(EM_VX[t][k]); }
          if (EM_BY[t][k] < 0) { EM_BY[t][k] = -EM_BY[t][k]; EM_VY[t][k] = vd_absf(EM_VY[t][k]); }
          if (EM_BY[t][k] > 1) { EM_BY[t][k] = 2 - EM_BY[t][k]; EM_VY[t][k] = -vd_absf(EM_VY[t][k]); }
          x0 = EM_BX[t][k]; y0 = EM_BY[t][k]; break; }
        default: EM_VX[t][k] = EM_VY[t][k] = 0; break;
        }
        if (mv < 3) EM_VX[t][k] = EM_VY[t][k] = 0;
        EMX[t][k] = clampf(x0, 0, 1); EMY[t][k] = clampf(y0, 0, 1);
        XVIS[t][k][0] = EMX[t][k]; XVIS[t][k][1] = EMY[t][k]; XVIS[t][k][2] = k < ne ? 1.0f : -1.0f;
      }
      int j = NEM;
      for (int g = 0; g < NVG && j < XN; g++) if (s->age[g] < s->len[g]) { int len = GLEN[t] > 0 ? GLEN[t] : 1, lane = len / 4;
        float pp = s->pos[g] + s->age[g] * s->rate[g] * (s->rev[g] ? -1.0f : 1.0f); int l4 = (int)(s->pos[g] / (float)(lane > 0 ? lane : 1));
        XVIS[t][j][0] = clampf((pp - (float)(l4 * lane)) / (float)(lane > 0 ? lane : 1), 0, 1); XVIS[t][j][1] = (float)l4 / 3.0f;
        XVIS[t][j][2] = vd_sin(clampf(s->age[g] / s->len[g], 0, 1) * 0.5f); j++; }
      for (; j < XN; j++) XVIS[t][j][2] = -1;
    }
    /* spawning: each emitter at its own density; a grain lives in the lane under the emitter */
    int len = GLEN[t]; if (len < 4000) break;          /* on through the release too: the amp envelope closes it */
    int lane = len / 4;
    static const float PX[NVPITCH][4] = { { 0, 0, 0, 0 }, { 0, 12, -12, 0 }, { 0, 7, 12, 19 }, { 0, 4, 7, 12 }, { 0, 0.12f, -0.12f, 12 } };
    int pm = choice(xp[XV_PITCH], NVPITCH);
    float base = hz / 261.6256f;
    for (int k = 0; k < ne; k++) {
      s->next[k] -= (float)CR; if (s->next[k] > 0) continue;
      float dn = clampf(P[CV_DN[k]], 0, 1), sz = clampf(P[CV_SZ[k]], 0, 1);
      float gps = 2.0f + dn * dn * 70.0f;
      s->next[k] += SR / gps * (0.7f + 0.6f * urand(t));
      int g = 0; float oldest = -1; for (int i = 0; i < NVG; i++) { if (s->age[i] >= s->len[i]) { g = i; oldest = -2; break; } if (s->age[i] > oldest) { oldest = s->age[i]; g = i; } }
      int l4 = clampi((int)(EMY[t][k] * 3.0f + 0.5f), 0, 3);
      float pos = (float)(l4 * lane) + (EMX[t][k] + frand(t) * xp[XV_SPRAY] * 0.25f) * (float)lane;
      float st = PX[pm][trand(t) & 3];
      if (pm == 3) { int deg = (int)(trand(t) % 4u); st = (float)(scale_fold((int)SONG.scale, (int)SONG.key, 60 + (int)PX[3][deg]) - 60); }
      s->rate[g] = base * vd_exp2(st / 12.0f);
      s->len[g] = (0.015f + sz * sz * 0.6f) * SR;
      float lo = (float)(l4 * lane), hi = (float)((l4 + 1) * lane) - s->len[g] * s->rate[g] - 4;
      s->pos[g] = clampf(pos, lo, hi > lo ? hi : lo);
      s->rev[g] = urand(t) < xp[XV_REV];
      if (s->rev[g]) s->pos[g] += s->len[g] * s->rate[g];
      s->age[g] = 0; s->amp[g] = 0.5f + 0.5f * urand(t);
      s->pan[g] = (EMX[t][k] * 2.0f - 1.0f) * xp[XV_WIDTH] * 0.8f + frand(t) * 0.2f * xp[XV_WIDTH];
      s->em[g] = (signed char)k; EMBORN[t][k]++;
    }
    break; }
  case E_CHOP: { x_chop *s = &x->u.qc;
    if (vis && GLEN[t] > 0) { float span = s->seg > 0 ? s->seg : s->end - s->start, loc = s->seg > 0 ? s->segpos : s->pos;
      XVIS[t][0][0] = (s->start + (s->rev ? span - loc : loc)) / (float)GLEN[t]; XVIS[t][0][1] = (float)s->slice; XVIS[t][0][2] = s->gain; }
    break; }
  }
  (void)hz;
}

static inline float softclip(float x) { return x / (1.0f + vd_absf(x)); }

void xeng2_run(int t, xstate *x, int eng, const float *xp, float hz, int gate, float *l, float *r)
{
  (void)gate;
  switch (eng) {
  case E_KEYS: { x_keys *s = &x->u.ky;
    int m = choice(xp[XK_MODEL], NKEYM);
    float dt = hz * ISR, o = 0;
    s->mph = wrap1(s->mph + dt);
    float mod = vd_sin(s->mph) * s->menv;
    for (int k = 0; k < 6; k++) {
      float f = dt * s->rat[k]; if (f > 0.45f) continue;
      s->ph[k] = wrap1(s->ph[k] + f);
      float pm = k == 0 ? mod * (m == 0 ? 0.35f : m == 2 ? 0.2f : 0.08f) : 0;
      o += vd_sin(s->ph[k] + pm) * s->amp[k] * s->env[k];
    }
    float n = frand(t) * s->nz; s->lp += (n - s->lp) * (m >= 3 ? 0.08f : 0.3f); o += s->lp;
    float bark = xp[XK_BARK];
    if (m == 1 || m == 2) o = softclip(o * (1.0f + bark * 5.0f) + 0.25f * bark * o * o) / (1.0f + bark * 1.5f);   /* the reed is asymmetric */
    else o = vd_tanh(o * (1.0f + bark * 3.0f)) / (1.0f + bark);
    s->dc += (o - s->dc) * 0.0005f; o -= s->dc;
    o *= 0.3f;
    float tp = vd_sin(TREM_PH[t]), tr = xp[XK_TREM], w = xp[XK_WIDTH];
    float am = 1.0f - tr * 0.5f * (1.0f + tp) * (1.0f - w);
    *l = o * am * (1.0f - tr * w * 0.9f * (0.5f + 0.5f * tp));
    *r = o * am * (1.0f - tr * w * 0.9f * (0.5f - 0.5f * tp));
    break; }
  case E_ORGAN: { x_organ *s = &x->u.og;
    int reg = choice(xp[XO_REG], NOREG), model = choice(xp[XO_MODEL], NOMOD), perc = choice(xp[XO_PERC], 3);
    float vd = xp[XO_VIB] <= 0.3f ? xp[XO_VIB] * 0.004f : 0.0012f + (xp[XO_VIB] - 0.3f) * 0.027f;   /* up to +-34 cents, the default as before */
    float vib = vd_sin(s->pph) * vd;
    s->pph = wrap1(s->pph + 6.9f * ISR);
    float horn = vd_sin(ROT_H[t]), drum = vd_sin(ROT_D[t]);
    float rot = ROT_SH[t] > 0.05f ? 1.0f : ROT_SH[t] * 20.0f;
    float dop = 1.0f + (horn * 0.0025f) * rot + vib;
    float dt = hz * ISR * dop, lo = 0, hi = 0;
    for (int k = 0; k < 9; k++) {
      float f = dt * O_FOOT[k]; if (f > 0.45f) continue;
      s->ph[k] = wrap1(s->ph[k] + f);
      float lv = (float)O_REG[reg][k] / 8.0f; if (lv <= 0 && !(perc && k == (perc == 1 ? 3 : 4))) continue;
      float w = vd_sin(s->ph[k]);
      if (model == 1) w = softclip(w * 2.5f) * 0.9f + 0.15f * vd_sin(s->ph[k] * 3.0f);
      float a = lv * lv * 0.2f;
      if (perc && k == (perc == 1 ? 3 : 4)) a += s->penv * 0.35f;
      if (k <= 2) lo += w * a; else hi += w * a;
    }
    if (model == 2) { float n = frand(t) * 0.015f; s->lp += (n - s->lp) * 0.05f; hi += s->lp; }
    if (s->click > 0.002f) {
      float n = frand(t) * s->click; float bp = n - s->cz[0]; s->cz[0] += bp * 0.3f; s->cz[1] += (s->cz[0] - s->cz[1]) * 0.3f;
      hi += (n - s->cz[1]) * 0.6f; s->click *= model == 2 ? 0.9995f : 0.997f;
    }
    float drive = xp[XO_DRIVE];
    lo = vd_tanh(lo * (1.0f + drive * 4.0f)) / (1.0f + drive * 1.2f);
    hi = vd_tanh(hi * (1.0f + drive * 4.0f)) / (1.0f + drive * 1.2f);
    float w = xp[XO_WIDTH];
    float hl = 1.0f - rot * 0.35f * (1.0f + horn) * 0.5f * (1 + w), hr = 1.0f - rot * 0.35f * (1.0f - horn) * 0.5f * (1 + w);
    float dl = 1.0f - rot * 0.2f * (0.5f + 0.5f * drum), dr = 1.0f - rot * 0.2f * (0.5f - 0.5f * drum);
    *l = (lo * dl + hi * hl) * 0.6f; *r = (lo * dr + hi * hr) * 0.6f;
    break; }
  case E_STRINGS: { x_strings *s = &x->u.st;
    int sec = choice(xp[XS_SECTION], NSECT);
    float vib = 1.0f + vd_sin(s->vph) * xp[XS_VIB] * 0.006f * clampf(s->age * 2.0f - 0.3f, 0, 1);
    if (sec == 3 || sec == 4) vib *= 1.0f - xp[XS_BITE] * 0.02f * vd_exp2(-s->age * 25.0f);     /* brass scoops up */
    float dt = hz * ISR * vib;
    float oct = xp[XS_OCT];
    float o8 = vd_saw(s->ph[0], dt), o8b = vd_saw(s->ph[1], dt * 1.004f);
    float o4 = dt * 2 < 0.45f ? vd_saw(s->ph[2], dt * 2) : 0, o16 = vd_saw(s->ph[3], dt * 0.5f);
    s->ph[0] = wrap1(s->ph[0] + dt); s->ph[1] = wrap1(s->ph[1] + dt * 1.004f); s->ph[2] = wrap1(s->ph[2] + dt * 2); s->ph[3] = wrap1(s->ph[3] + dt * 0.5f);
    float body = (o8 + o8b) * 0.5f + o4 * clampf(oct * 2.0f, 0, 1) * 0.5f + o16 * clampf(oct * 2.0f - 1.0f, 0, 1) * 0.7f;
    if (sec == 1) body = (o8 + o8b) * 0.4f + o16 * 0.8f;
    float bright = xp[XS_BRIGHT];
    float out = 0;
    /* strings and cello: a gentle two-pole low pass that follows the bloom */
    float fc = clampf((300.0f + 7000.0f * bright * bright) * (0.3f + 0.7f * clampf(s->fenv, 0, 1.6f)) / SR, 0.002f, 0.45f);
    float c = 1.0f - vd_exp2(-fc * 9.06f);
    s->flp[0][0] += (body - s->flp[0][0]) * c; s->flp[0][1] += (s->flp[0][0] - s->flp[0][1]) * c;
    float str = s->flp[0][1];
    /* brass: a steeper, opening filter with drive (the bite) */
    float fb = clampf((150.0f + 9000.0f * bright * s->fenv * s->fenv) / SR, 0.002f, 0.45f), cb = 1.0f - vd_exp2(-fb * 9.06f);
    float bin = softclip(body * (1.5f + xp[XS_BITE] * 3.0f));
    s->flp[1][0] += (bin - s->flp[1][0]) * cb; s->flp[1][1] += (s->flp[1][0] - s->flp[1][1]) * cb;
    float brass = s->flp[1][1];
    /* choir: three formants of 'ah' to 'oo' by BRIGHT, from a softer source */
    float cho = 0;
    if (sec == 2 || sec == 4) {
      static const float FA[3] = { 750, 1150, 2800 }, FO[3] = { 400, 800, 2600 };
      for (int i = 0; i < 3; i++) {
        float f = FO[i] + (FA[i] - FO[i]) * clampf(bright * (0.35f + 0.65f * s->fenv), 0, 1), q = 0.06f;      /* the mouth opens with the BLOOM */
        float w = 2.0f * vd_sin(clampf(f * ISR * 0.5f, 0, 0.2f));
        s->fz[i][0] += w * s->fz[i][1]; float hp = body - s->fz[i][0] - q * 10.0f * s->fz[i][1]; s->fz[i][1] += w * hp;
        cho += s->fz[i][1] * (i == 0 ? 0.9f : i == 1 ? 0.5f : 0.25f);
      }
      cho *= 0.6f;
    }
    switch (sec) { case 0: case 1: out = str; break; case 2: out = cho; break; case 3: out = brass; break;
      default: out = str * 0.6f + cho * 0.5f + brass * 0.5f; }
    s->dc += (out - s->dc) * 0.0005f; out -= s->dc;
    out *= 0.45f;
    *l = *r = out;
    break; }
  case E_CHIP: { x_chip *s = &x->u.cp;
    const int (*ARP)[4] = CHIP_ARP;
    int ar = choice(xp[XH_ARP], NCARP), wv = choice(xp[XH_WAVE], NCHW);
    float semi = (float)ARP[ar][s->step & 3] + s->drop * -1.0f;
    float vib = s->vage > 0.25f ? vd_sin(wrap1(s->vage * 6.0f)) * xp[XH_VIB] * 0.35f * clampf((s->vage - 0.25f) * 3.0f, 0, 1) : 0;
    float dt = hz * vd_exp2((semi + vib) / 12.0f) * ISR; if (dt > 0.45f) dt = 0.45f;
    float pw = 0.5f - xp[XH_PW] * 0.45f + vd_sin(wrap1(s->vage * (0.3f + xp[XH_PWM] * 2.0f))) * xp[XH_PWM] * 0.2f, pws = clampf(xp[XH_PW] + vd_sin(wrap1(s->vage * (0.3f + xp[XH_PWM] * 2.0f))) * xp[XH_PWM] * 0.4f, 0, 1);      /* SWEEP moves the sync and the ring too */
    pw = clampf(pw, 0.04f, 0.96f);
    float ph0 = s->ph;
    s->ph += dt; int wrapped = s->ph >= 1; if (wrapped) s->ph -= 1;
    float o;
    switch (wv) {
    case 0: o = s->ph < pw ? 1.0f : -1.0f; break;
    case 1: o = 2.0f * s->ph - 1.0f; break;
    case 2: { float tri = s->ph < 0.5f ? 4.0f * s->ph - 1.0f : 3.0f - 4.0f * s->ph; o = (float)(int)(tri * 8.0f) / 8.0f; break; }  /* 4-bit steps */
    case 3: { s->ph2 += dt * 8.0f; if (s->ph2 >= 1) { s->ph2 -= (float)(int)s->ph2; uint32_t b = ((s->lfsr ^ (s->lfsr >> 1)) & 1u); s->lfsr = (s->lfsr >> 1) | (b << 14); s->nzv = (s->lfsr & 1u) ? 1.0f : -1.0f; } o = s->nzv; break; }
    case 4: { s->ph2 += dt * (1.0f + pws * 3.0f); if (wrapped) s->ph2 = 0; s->ph2 -= (float)(int)s->ph2; o = 2.0f * s->ph2 - 1.0f; break; }
    case 5: { s->ph2 += dt * (1.5f + pws * 2.0f); s->ph2 -= (float)(int)s->ph2; float tri = s->ph < 0.5f ? 4.0f * s->ph - 1.0f : 3.0f - 4.0f * s->ph; o = tri * (s->ph2 < 0.5f ? 1.0f : -1.0f); break; }
    default: o = (s->ph < pw ? 0.6f : -0.6f) + (2.0f * s->ph - 1.0f) * 0.5f; break;
    }
    (void)ph0;
    /* the chip's own sample rate and bit depth */
    float bits = xp[XH_BITS];
    float lv = 4.0f + (1.0f - bits) * 60.0f; o = (float)(int)(o * lv) / lv;
    s->hold += 1; if (s->hold >= 1.0f + bits * 5.0f) { s->hold = 0; s->nzv = wv == 3 ? s->nzv : o; }
    if (wv != 3 && bits > 0.05f) o = s->nzv;
    o *= 0.22f;
    float w = xp[XH_WIDTH];
    *l = o * (1.0f - w * 0.5f * (0.5f + 0.5f * vd_sin(wrap1(s->vage * 0.7f)))); *r = o * (1.0f - w * 0.5f * (0.5f - 0.5f * vd_sin(wrap1(s->vage * 0.7f))));
    break; }
  case E_METAL: { x_metal *s = &x->u.mt;
    float ex = 0;
    if (s->excn < s->exc) { float u = s->excn / s->exc; ex = vd_sin(u * 0.5f) * 1.0f; s->excn += 1; }
    if (s->excn < s->exc * 3.0f) { ex += frand(t) * xp[XM_MALLET] * 0.5f * (1.0f - s->excn / (s->exc * 3.0f)); if (s->excn >= s->exc) s->excn += 1; }
    float L = 0, R = 0;
    for (int k = 0; k < 12; k++) {
      if (s->g[k] == 0) continue;
      float y = ex * s->g[k] + s->c[k][0] * s->z[k][0] + s->c[k][1] * s->z[k][1];
      s->z[k][1] = s->z[k][0]; s->z[k][0] = y < 1e-20f && y > -1e-20f ? 0 : y;
      float p = s->pan[k];
      L += y * (1.0f - p); R += y * (1.0f + p);
    }
    *l = L * 0.03f; *r = R * 0.03f;
    break; }
  case E_COMPASS: { x_compass *s = &x->u.cp2;
    int bl = choice(xp[XP_BLEND], NPBLEND); float am = xp[XP_AMT];
    float dt = hz * ISR; if (dt > 0.45f) dt = 0.45f;
    s->th = wrap1(s->th + dt);
    float th = s->th;
    if (bl == 2) th = wrap1(th + am * 0.35f * s->y * vd_sin(wrap1(th * 2.0f)));                     /* phase: the fundamental bends the rest */
    if (bl == 3) { float k = 0.5f - am * 0.45f * s->x; th = th < k ? th * 0.5f / k : 0.5f + (th - k) * 0.5f / (1.0f - k); }   /* bend: phase distortion */
    /* sixteen harmonics by recurrence from one sine and cosine */
    float s1 = vd_sin(th), c2 = 2.0f * vd_sin(th + 0.25f), sm1 = 0, sk = s1, o = 0;
    for (int k = 0; k < NPH; k++) { o += sk * s->amp[k]; float nx = c2 * sk - sm1; sm1 = sk; sk = nx; }
    if (bl == 1) o *= 1.0f - am + am * vd_sin(wrap1(s->th * (2.0f + s->y * 3.0f)));                  /* ring: against a higher partial */
    s->dc += (o - s->dc) * 0.0005f; o -= s->dc;
    o *= 0.35f;
    float pn = (s->x - 0.5f) * 0.6f;
    *l = o * (1.0f - pn); *r = o * (1.0f + pn);
    break; }
  case E_CANVAS: { x_canvas *s = &x->u.cv;
    int len = GLEN[t]; if (len < 4000) { *l = *r = 0; break; }
    const float *src = GSRC[t];
    float sh = xp[XV_SHAPE], a = 0.5f - sh * 0.47f, L = 0, R = 0;
    for (int g = 0; g < NVG; g++) {
      if (s->age[g] >= s->len[g]) continue;
      float x = s->age[g] / s->len[g];
      float w = x < a ? x / a : (1.0f - x) / (1.0f - a); w = w * w * (3.0f - 2.0f * w);
      float pp = s->pos[g] + (s->rev[g] ? -s->age[g] : s->age[g]) * s->rate[g];
      if (pp < 0) pp = 0; if (pp >= (float)(len - 2)) pp = (float)(len - 2);
      int ip = (int)pp; float fr = pp - (float)ip;
      float v = (src[ip] + (src[ip + 1] - src[ip]) * fr) * w * s->amp[g];
      L += v * (1.0f - s->pan[g]); R += v * (1.0f + s->pan[g]);
      s->age[g] += 1;
    }
    *l = L * 0.3f; *r = R * 0.3f;
    break; }
  case E_CHOP: { x_chop *s = &x->u.qc;
    int len = GLEN[t]; if (len < 1000 || s->gain <= 0) { *l = *r = 0; break; }
    const float *src = GSRC[t];
    float span = s->end - s->start;
    float local = s->seg > 0 ? s->segpos : s->pos;
    float lim = s->seg > 0 ? s->seg : span;
    if (s->seg <= 0 && s->pos >= span) { s->gain = 0; *l = *r = 0; break; }
    float fp = s->rev ? s->start + (s->seg > 0 ? s->seg : span) - 1.0f - local : s->start + local;
    while (fp < 0) fp += (float)len;
    int ip = (int)fp; float fr = fp - (float)ip; ip %= len; int jp = ip + 1; if (jp >= len) jp = 0;
    float v = src[ip] + (src[jp] - src[ip]) * fr;
    float edge = 96.0f;
    float fade = clampf(local / edge, 0, 1) * clampf((lim - local) / edge, 0, 1);
    v *= fade;
    s->pos += s->rate; if (s->seg > 0) { s->segpos += s->rate; if (s->segpos >= s->seg) s->segpos -= s->seg; }
    float w = xp[XQ_WIDTH], pn = (s->slice & 1 ? 1.0f : -1.0f) * w * 0.5f;
    *l = v * (1.0f - pn) * 0.9f; *r = v * (1.0f + pn) * 0.9f;
    break; }
  }
}

/* ---- CHOP sources: made in the control flow, one slice per eighth at 140 BPM --------------------------------------- */
static float lcg_n(uint32_t *sd) { *sd ^= *sd << 13; *sd ^= *sd >> 17; *sd ^= *sd << 5; return (float)(int32_t)*sd * (1.0f / 2147483648.0f); }
void chop_texture(int t, int kind, int var)
{
  float *b = GSRC[t];
  const float e8 = 60.0f / 140.0f * 0.5f;          /* an eighth */
  int sl = (int)(e8 * SR), len = sl * 16; if (len > GMAX) len = GMAX;
  uint32_t sd = 0x2545F491u ^ (uint32_t)(t * 7919);
  var &= 3; for (int i = 0; i < len; i++) b[i] = 0;
  if (kind == 0) {
    /* a voice: sixteen sung syllables, a breath, a consonant, a vowel that slides to the next */
    static const float VF[6][3] = { { 800, 1200, 2500 }, { 400, 2000, 2550 }, { 300, 2300, 3000 }, { 450, 800, 2600 }, { 350, 600, 2400 }, { 600, 1700, 2600 } };
    /* 1 a singer, 2 a higher one, 3 a low choir man, 4 shouts on one note */
    static const int NOTE4[4][16] = { { 57, 60, 64, 62, 57, 55, 57, 64, 65, 64, 62, 60, 57, 60, 52, 57 }, { 69, 67, 69, 72, 76, 74, 72, 69, 67, 64, 67, 69, 72, 71, 67, 69 },
      { 45, 45, 48, 45, 43, 45, 50, 48, 45, 45, 52, 50, 48, 43, 40, 45 }, { 57, 57, 57, 57, 57, 60, 57, 57, 57, 57, 64, 57, 57, 62, 60, 57 } };
    static const float FS[4] = { 1.0f, 1.17f, 0.84f, 1.05f }; const int *NOTE = NOTE4[var];
    static const int VOW[16] = { 0, 1, 3, 0, 5, 2, 0, 4, 0, 1, 3, 5, 0, 2, 4, 0 };
    static const int CONS[16] = { 1, 0, 2, 1, 3, 0, 1, 2, 0, 1, 3, 0, 2, 1, 0, 1 };   /* 0 none, 1 'h', 2 'y', 3 't' */
    float ph = 0, z[3][2] = { { 0 } };
    for (int s = 0; s < 16; s++) {
      int i0 = s * sl;
      float f0 = vd_mtof((float)NOTE[s]), f1 = vd_mtof((float)NOTE[(s + 1) & 15]);
      const float *va = VF[VOW[(s + var * 5) & 15]], *vb = VF[VOW[(s + var * 5 + 3) & 15]];
      for (int i = 0; i < sl && i0 + i < len; i++) {
        float x = (float)i / (float)sl;
        float f = f0 * (1.0f + 0.012f * vd_sin(x * 5.5f * e8)) * (x > 0.8f ? vd_exp2(vd_log2(f1 / f0) * (x - 0.8f) * 1.5f) : 1.0f);
        if (x < 0.06f) f *= 0.94f + x;                                     /* a little scoop into the note */
        ph += f * ISR; ph -= (float)(int)ph;
        float glot = (ph < 0.6f ? vd_sin(ph / 1.2f) : 0) - 0.38f;          /* a soft glottal pulse */
        float nz = lcg_n(&sd);
        float env = clampf(x * 25.0f, 0, 1) * clampf((0.92f - x) * 10.0f, 0, 1);
        float src = glot * env;
        int c = var == 3 ? (s & 1 ? 1 : 3) : CONS[(s + var * 3) & 15];
        if (c == 1 && x < 0.08f) src += nz * 0.5f * (1.0f - x / 0.08f);
        if (c == 3 && x < 0.02f) src += nz * 1.2f;
        src += nz * 0.03f * env;
        float o = 0;
        for (int k = 0; k < 3; k++) {
          float fk = va[k] + (vb[k] - va[k]) * (c == 2 ? clampf(1.0f - x * 6.0f, 0, 1) : clampf((x - 0.3f) * 1.6f, 0, 1)); fk *= FS[var];
          float w = 2.0f * vd_sin(clampf(fk * ISR * 0.5f, 0, 0.2f));
          z[k][0] += w * z[k][1]; float hp = src - z[k][0] - 0.12f * z[k][1]; z[k][1] += w * hp;
          o += z[k][1] * (k == 0 ? 1.0f : k == 1 ? 0.6f : 0.3f);
        }
        b[i0 + i] = clampf(o * 0.35f, -1, 1);
      }
    }
  } else if (kind == 1) {
    /* a break: two bars of sixteenths, kick, snare, ghost notes, hats, an open hat */
    static const char *const PATS[4] = { "K.hkS.hgk.hKS.oh" "K.hkS.h.k.KhS.oS",       /* 1 the roller, 2 funky, 3 half as fast, 4 a jungle */
      "K.KhS.hg.gKhS.gh" "K.KhS.hgKg.hSgoS", "K.h.h.k.S.h.h.hg" "K.hkh.K.S.hghoSg", "KhKhSghkgKhgShgS" "KhKhSghkKghSgSoS" };
    static const float SN[4] = { 190, 225, 165, 260 }, KD[4] = { 9, 12, 6, 14 }; const char *PAT = PATS[var];
    int s16 = sl / 2;
    float hz = 0, kph = 0, snz = 0, sph = 0, hp1 = 0, hp2 = 0;
    for (int s = 0; s < 32; s++) {
      char c = PAT[s];
      int i0 = s * s16;
      for (int i = 0; i < s16 * 3 && i0 + i < len; i++) {
        float tt = (float)i * ISR, o = 0;
        float nz = lcg_n(&sd);
        if (c == 'K' || c == 'k') { float a = c == 'K' ? 1.0f : 0.6f; hz = 45.0f + 110.0f * vd_exp2(-tt * 40.0f); kph += hz * ISR; kph -= (float)(int)kph;
          o += vd_sin(kph) * vd_exp2(-tt * KD[var]) * a + nz * 0.3f * vd_exp2(-tt * 400.0f) * a; }
        if (c == 'S' || c == 'g') { float a = c == 'S' ? 0.9f : 0.25f; sph += SN[var] * ISR; sph -= (float)(int)sph;
          snz += (nz - snz) * 0.5f;
          o += (vd_sin(sph) * 0.5f * vd_exp2(-tt * 30.0f) + snz * vd_exp2(-tt * 16.0f)) * a; }
        if (c == 'h' || c == 'o') { float a = c == 'h' ? 0.25f : 0.3f; hp1 += (nz - hp1) * 0.35f; hp2 = nz - hp1;
          o += hp2 * a * vd_exp2(-tt * (c == 'h' ? 70.0f : 9.0f)); }
        if (i < s16 * 3) b[i0 + i] = clampf(b[i0 + i] + o * 0.7f, -1, 1);
      }
    }
  } else {
    /* chord stabs: sixteen chords around A minor, each a bright stack that closes fast */
    static const int ROOT4[4][16] = { { 57, 53, 60, 55, 50, 52, 58, 57, 57, 60, 53, 55, 62, 52, 58, 57 }, { 45, 45, 57, 45, 48, 50, 45, 57, 45, 53, 45, 52, 50, 48, 52, 45 },
      { 64, 62, 60, 59, 57, 55, 53, 52, 64, 67, 65, 64, 62, 60, 59, 57 }, { 57, 57, 60, 60, 53, 53, 55, 55, 50, 50, 57, 57, 52, 52, 56, 57 } };
    static const float CD[4] = { 18, 9, 26, 12 }; const int *ROOT = ROOT4[var];
    static const int TYPE[16] = { 0, 1, 1, 1, 0, 2, 1, 3, 0, 1, 1, 4, 0, 2, 1, 0 };   /* minor, major, dominant, sus, minor 7 */
    static const int IV[5][4] = { { 0, 3, 7, 12 }, { 0, 4, 7, 12 }, { 0, 4, 7, 10 }, { 0, 5, 7, 12 }, { 0, 3, 7, 10 } };
    for (int s = 0; s < 16; s++) {
      int i0 = s * sl; float ph[8] = { 0 }, lp = 0, lp2 = 0;
      for (int k = 0; k < 8; k++) ph[k] = lcg_n(&sd) * 0.5f + 0.5f;
      for (int i = 0; i < sl && i0 + i < len; i++) {
        float tt = (float)i * ISR, o = 0;
        for (int k = 0; k < 8; k++) { float f = vd_mtof((float)(ROOT[s] + IV[TYPE[s]][k & 3] + (k >= 4 ? 12 : 0))) * (1.0f + (k & 1 ? 0.004f : -0.004f));
          ph[k] += f * ISR; ph[k] -= (float)(int)ph[k]; o += (2.0f * ph[k] - 1.0f) * 0.12f; }
        float c = clampf(0.02f + 0.5f * vd_exp2(-tt * CD[var]), 0, 0.9f);
        lp += (o - lp) * c; lp2 += (lp - lp2) * c;
        float env = clampf(tt * 400.0f, 0, 1) * vd_exp2(-tt * 5.0f) * clampf(((float)sl - (float)i) / 200.0f, 0, 1);
        b[i0 + i] = clampf(vd_tanh(lp2 * 2.5f) * env * 0.8f, -1, 1);
      }
    }
  }
  GLEN[t] = len; GKIND[t] = 100 + kind + 10 * var;
}

/* CANVAS: four lanes of a quarter of the buffer each, made from the other sources */
static float CTMP[GMAX];
void canvas_texture(int t, int set)
{
  int lane = GMAX / 4;
  static const int AIR[4][2] = { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 0, 2 } };      /* (0 grain / 1 chop, kind) per lane */
  static const int RHY[4][2] = { { 1, 1 }, { 1, 2 }, { 1, 0 }, { 0, 1 } };
  const int (*L)[2] = set == 1 ? RHY : AIR;
  for (int k = 0; k < 4; k++) {
    if (L[k][0]) chop_texture(t, L[k][1], 0); else grain_texture(t, L[k][1]);
    int n = GLEN[t] < lane ? GLEN[t] : lane, off = L[k][0] ? 0 : (int)(0.4f * SR);   /* the textures open a little late */
    if (off + n > GLEN[t]) off = 0;
    for (int i = 0; i < lane; i++) {
      float f = clampf((float)i / 480.0f, 0, 1) * clampf((float)(lane - i) / 480.0f, 0, 1);
      CTMP[k * lane + i] = i < n ? GSRC[t][off + i] * f : 0;
    }
  }
  for (int i = 0; i < 4 * lane; i++) GSRC[t][i] = CTMP[i];
  GLEN[t] = 4 * lane; GKIND[t] = 200 + set;
}
