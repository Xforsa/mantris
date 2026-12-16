/* MANTRIS - the synth engines: WAVE (two wavetable oscillators with warp and unison), SAW7, BASS, FM4, VOICE, PLUCK,
   PAD and GRAIN, with one shared voice: filter, two envelopes, two LFOs, an 8-slot modulation matrix, four macros.
   Runs in the track's job (audio flow): it touches only its own track. MIT License. */
#include "mantris.h"
#include "synth.h"
#include "tables.h"
#include "xeng.h"
#include "fx.h"
#include "seq.h"

const char *const ENGINE_NAMES[E_COUNT] = { "DRUM", "BASS", "WAVE", "SAW7", "FM4", "VOICE", "PLUCK", "PAD", "GRAIN", "OBJECTS",
  "SWARM", "ORBIT", "RAIN", "INSECT", "BOW", "BLOW", "CHAOS", "BYTE",
  "KEYS", "ORGAN", "STRINGS", "CHIP", "METAL", "CHOP", "CANVAS", "COMPASS" };
const char *const FTYPE_NAMES[NFTYPE] = { "LP 12", "LP 24", "BP 12", "HP 12", "HP 24", "NOTCH", "LADDER", "COMB +", "COMB -", "FORMANT", "OFF" };
const char *const WARP_NAMES[NWARP] = { "OFF", "SYNC", "BEND +", "BEND -", "PWM", "MIRROR", "FM", "RING", "QUANTIZE", "FLIP" };
const char *const LFO_NAMES[NLFO] = { "SINE", "TRIANGLE", "SAW UP", "SAW DOWN", "SQUARE", "S&H", "SMOOTH", "DRAWN" };
const char *const LSYNC_NAMES[NLSYNC] = { "FREE", "8 BARS", "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T", "1/16T" };
const char *const MSRC_NAMES[NMSRC] = { "-", "ENV 2", "LFO 1", "LFO 2", "VELOCITY", "NOTE", "RANDOM", "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4", "MOD WHEEL", "FOLLOW", "ENV 1" };
const char *const VMODE_NAMES[3] = { "POLY", "MONO", "LEGATO" };
const char *const PLUCK_NAMES[7] = { "STRING", "NYLON", "BAR", "BELL", "WOOD", "GLASS", "STEEL" };
const char *const GSRC_NAMES[4] = { "CHOIR", "BELLS", "WIND", "MY SAMPLE" };
const char *const VOWEL_NAMES[5] = { "A", "E", "I", "O", "U" };
const char *const ALGO_NAMES[11] = { "STACK", "Y", "BRANCH", "THREE ON ONE", "TWO STACKS", "ONE ON THREE", "ONE PAIR", "ADDITIVE", "PAIR + 2", "TWO ON TWO", "DIAMOND" };
const char *const MDST_NAMES[NMDST] = { "-", "PITCH", "CUTOFF", "RESO", "DRIVE", "AMP", "PAN", "LFO1 RATE", "LFO2 RATE",
  "SLOT 1", "SLOT 2", "SLOT 3", "SLOT 4", "SLOT 5", "SLOT 6", "SLOT 7", "SLOT 8", "SLOT 9", "SLOT 10",
  "SLOT 11", "SLOT 12", "SLOT 13", "SLOT 14", "SLOT 15", "SLOT 16", "SLOT 17", "SLOT 18", "SLOT 19", "SLOT 20" };

volatile float GVIS[NT][GVN], GVAMP[NT][GVN];
float GSRC[NT][GMAX];
volatile int GLEN[NT];
volatile float LFOV[NT][2];
volatile float PADPW[NT];
volatile float PLIVE[NT][NP], MSRCV[NT][NMSRC], PREF[NT], ENSPH[NT]; volatile int PLIVE_ON[NT]; volatile float UPH[NT][8], PNOW[NT], PKEY[NT];
static float pre_pk[NT]; static int live_vi[NT];
volatile float VFCUT[NT], VFRES[NT], VENV[NT][2], FMAMP[NT][4], VMORPH[NT], VVOX[NT][8][3]; volatile int VFTYPE[NT], VSTG[NT][2];   /* the filter as it is now, on the newest voice (the picture) */                  /* PAD: where its PWM is, 0..1 (one sweep a bar while the song plays) */
static float pwm_inc;

static float SR = 48000.0f, ISR = 1.0f / 48000.0f;
#define NV 8
#define CR 16                /* control rate: every 16 samples */
#define KSN 4096
#define CBN 2048
#define NGR 32

typedef struct { float pos, age, len, rate, pan, amp; int rev, on; } grain;
typedef struct {
  int on, gate, note, row; uint32_t age; float vel, rnd, rel_amp;
  float pitch, target, glide;
  float ph[2][7], sub, fbm;
  vd_env e1, e2; float ev1, ev2;
  float lad[2][4]; vd_svf s1[2], s2[2]; vd_svf_c c1, c2; float fo_last;
  int cw; float cdel; float cfb;
  int nl, ls[NLK]; float lv[NLK];
  /* control-rate values */
  float w2A, w2B;
  float amp, pan, dtA, dtB, dtS, posA, posB, warpA, warpB, lvA, lvB, lvS, lvN, det, blend, spread, drive, cut, res;
  int mipA, mipB, uni, ftype;
  /* fm */
  float fph[4], fo[4], fenv[4], fdec[4], fml[4];
  float gpos;                                   /* grain: the position, modulated */
  /* voice */
  vd_svf fv[2][3]; vd_svf_c fvc[3]; float glot, vib;
  /* pluck */
  int ksw; float ksd, ksg, kslp, exc; float rz[6][2], rcoef[6][2], rgain[6]; int modal;
  /* pad */
  float pwm;
  /* grain */
  grain g[NGR]; float scan, gnext, gover, genv, gagc;
  /* the unusual engines */
  xstate x; float xp[XNP];
  float sm[20];                                 /* the first twenty slots as they are now: locks, matrix and macros in them */
} voice;

typedef struct {
  voice v[NV];
  uint32_t clock;
  float lfo_ph[2], lfo_val[2], lfo_sh[2], lfo_sm[2], lfo_tgt[2], lfo_g[2];
  int stack[8], nstack;
  float ens_buf[2][4096]; int ens_w; float ens_ph;
  float follow;
  float modw;
  float wob, wobp; int mlk;                           /* MOTION unsent: its wobble, -1..1; which macros the matrix sends (bits) */
} tstate;
static tstate TS[NT];
static float KSB[NT][NV][KSN];
static float CMB[NT][NV][2][CBN];
static vd_noise NZ[NT];

static inline float p_of(const voice *v, const float *p, int i) { for (int k = 0; k < v->nl; k++) if (v->ls[k] == i) return v->lv[k]; return p[i]; }
static inline float env_time(float x) { return 0.0005f * vd_exp2(x * 14.0f); }

void synth_init(float sr)
{
  SR = sr; ISR = 1.0f / sr;
  xeng_init(sr);
  for (int t = 0; t < NT; t++) { NZ[t].s = 0x1234567u + (uint32_t)t * 7919u; for (int i = 0; i < GVN; i++) GVIS[t][i] = -1; }
}

/* ---- LFOs (one pair per track) --------------------------------------------------------------------------------- */
static const float SYNC_Q[NLSYNC] = { 0, 32, 16, 8, 4, 2, 1, 0.5f, 0.25f, 2.0f / 3.0f, 1.0f / 3.0f, 1.0f / 6.0f };   /* quarters */
static float lfo_shape(tstate *s, int k, int shape, float ph, int wrapped, const float *draw)
{
  switch (shape) {
  case 0: return vd_sin(ph);
  case 1: return ph < 0.25f ? 4 * ph : ph < 0.75f ? 2 - 4 * ph : 4 * ph - 4;
  case 2: return 2 * ph - 1;
  case 3: return 1 - 2 * ph;
  case 4: return ph < 0.5f ? 1.0f : -1.0f;
  case 5: if (wrapped) s->lfo_sh[k] = vd_noise_next(&NZ[0]); return s->lfo_sh[k];
  case 6: if (wrapped) { s->lfo_sm[k] = s->lfo_tgt[k]; s->lfo_tgt[k] = vd_noise_next(&NZ[0]); }
          { float m = hannf(ph * 0.5f); return s->lfo_sm[k] + (s->lfo_tgt[k] - s->lfo_sm[k]) * m; }
  case 7: { float x = ph * 16.0f; int i = (int)x; float m = x - (float)i; return (draw[i & 15] * (1 - m) + draw[(i + 1) & 15] * m) * 2 - 1; }
  }
  return 0;
}

/* ---- the filter ---------------------------------------------------------------------------------------------------- */
static const float VFMT[5][3] = { { 800, 1150, 2900 }, { 400, 1700, 2600 }, { 300, 2200, 3000 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
static void filter_coefs(voice *v, int type, float cut_hz, float res)
{
  float q = 0.5f + res * res * 14.0f;
  if (type <= 5) { vd_svf_set(&v->c1, cut_hz, q, SR); if (type == 1 || type == 4) vd_svf_set(&v->c2, cut_hz, 0.5f + res * res * 6.0f, SR); }
  else if (type == 6) { v->c1.k = clampf(cut_hz * ISR * 2.2f, 0.0005f, 0.7f); v->c1.a1 = res * 4.2f; }   /* (over 0.7 the loop rings at Nyquist) */
  else if (type == 7 || type == 8) { v->cdel = clampf(SR / clampf(cut_hz, 30.0f, 12000.0f), 2.0f, (float)CBN - 2); v->cfb = (type == 7 ? 1.0f : -1.0f) * (0.2f + res * 0.78f); }
  else if (type == 9) {
    float x = clampf(cut_hz, 20.0f, 20000.0f); float pos = clampf(vd_log2(x / 60.0f) / 8.0f, 0, 1) * 4.0f;
    int a = (int)pos; float m = pos - (float)a; int b = a < 4 ? a + 1 : 4;
    for (int i = 0; i < 3; i++) vd_svf_set(&v->fvc[i], VFMT[a][i] * (1 - m) + VFMT[b][i] * m, 4.0f + res * 12.0f, SR);
  }
}
static inline float filter_tick(voice *v, int ch, int t, int type, float x, float drive)
{
  if (drive > 0.01f) x = vd_tanh(x * (1.0f + drive * 6.0f)) * (1.0f / (1.0f + (drive < 1.0f ? drive : 1.0f) * 2.0f));
  switch (type) {
  case 0: return vd_svf_tick(&v->s1[ch], &v->c1, x).lp;
  case 1: return vd_svf_tick(&v->s2[ch], &v->c2, vd_svf_tick(&v->s1[ch], &v->c1, x).lp).lp;
  case 2: return vd_svf_tick(&v->s1[ch], &v->c1, x).bp;
  case 3: return vd_svf_tick(&v->s1[ch], &v->c1, x).hp;
  case 4: return vd_svf_tick(&v->s2[ch], &v->c2, vd_svf_tick(&v->s1[ch], &v->c1, x).hp).hp;
  case 5: { vd_svf_out o = vd_svf_tick(&v->s1[ch], &v->c1, x); return o.lp + o.hp; }
  case 6: {
    float g = v->c1.k, *y = v->lad[ch];
    float in = x - v->c1.a1 * y[3];
    in = vd_tanh(in);
    y[0] += g * (in - y[0]); y[1] += g * (y[0] - y[1]); y[2] += g * (y[1] - y[2]); y[3] += g * (y[2] - y[3]);
    y[3] = flushf(y[3]);
    return y[3] * (1.0f + v->c1.a1 * 0.25f); }
  case 7: case 8: {
    float *b = CMB[t][v - TS[t].v][ch];
    float rp = (float)v->cw - v->cdel; while (rp < 0) rp += CBN;
    int i = (int)rp; float m = rp - (float)i; int j = (i + 1) % CBN; i %= CBN;
    float d = b[i] + (b[j] - b[i]) * m;
    float y = x + d * v->cfb;
    b[v->cw] = flushf(y);
    return y * 0.6f; }
  case 9: { float y = 0; for (int i = 0; i < 3; i++) y += vd_svf_tick(&v->fv[ch][i], &v->fvc[i], x).bp * (i == 0 ? 1.0f : i == 1 ? 0.7f : 0.35f); return y * 1.5f; }
  }
  return x;
}

/* ---- WAVE warp -------------------------------------------------------------------------------------------------- */
static inline float wt_warped(int tab, float pos, int mip, int mode, float w, float ph, float other)
{
  switch (mode) {
  case 1: { float x = ph * (1.0f + w * 7.0f); x -= (float)(int)x; return wt_read(tab, pos, mip, x); }
  case 2: { float k = 0.5f - 0.49f * w; float x = ph < k ? 0.5f * ph / k : 0.5f + 0.5f * (ph - k) / (1 - k); return wt_read(tab, pos, mip, x); }
  case 3: { float k = 0.5f + 0.49f * w; float x = ph < k ? 0.5f * ph / k : 0.5f + 0.5f * (ph - k) / (1 - k); return wt_read(tab, pos, mip, x); }
  case 4: { float k = 1.0f - w * 0.95f; return ph < k ? wt_read(tab, pos, mip, ph / k) : 0.0f; }
  case 5: { float a = wt_read(tab, pos, mip, ph); if (w < 0.01f) return a; float b = wt_read(tab, pos, mip, ph < 0.5f ? ph : 1.0f - ph); return a + (b - a) * w; }
  case 6: { float x = ph + w * other * 0.6f; x -= (float)(int)x; if (x < 0) x += 1.0f; return wt_read(tab, pos, mip, x); }
  case 7: { float a = wt_read(tab, pos, mip, ph); return a * (1.0f - w + w * other); }
  case 8: { float st = 2.0f + (1.0f - w) * 126.0f; float x = (float)(int)(ph * st) / st; return wt_read(tab, pos, mip, x); }
  case 9: { float a = wt_read(tab, pos, mip, ph); return ph >= 0.5f ? a * (1.0f - 2.0f * w) : a; }
  }
  return wt_read(tab, pos, mip, ph);
}

/* the second warp: the phase kinds bend the phase before the first warp reads, the level kinds act on what it read */
static inline float wt_warp2(int tab, float pos, int mip, int m1, float w1, int m2, float w2, float ph, float other)
{
  if (m2 == 0 || w2 < 0.001f) return wt_warped(tab, pos, mip, m1, w1, ph, other);
  float g = 1.0f;
  switch (m2) {
  case 1: ph *= 1.0f + w2 * 7.0f; ph -= (float)(int)ph; break;
  case 2: { float k = 0.5f - 0.49f * w2; ph = ph < k ? 0.5f * ph / k : 0.5f + 0.5f * (ph - k) / (1 - k); break; }
  case 3: { float k = 0.5f + 0.49f * w2; ph = ph < k ? 0.5f * ph / k : 0.5f + 0.5f * (ph - k) / (1 - k); break; }
  case 4: { float k = 1.0f - w2 * 0.95f; if (ph < k) ph /= k; else g = 0; break; }
  case 5: { float m = ph < 0.5f ? ph : 1.0f - ph; ph += (m - ph) * w2; break; }
  case 6: ph += w2 * other * 0.6f; ph -= (float)(int)ph; if (ph < 0) ph += 1.0f; break;
  case 8: { float st = 2.0f + (1.0f - w2) * 126.0f; ph = (float)(int)(ph * st) / st; break; }
  }
  if (g == 0) return 0;
  float y = wt_warped(tab, pos, mip, m1, w1, ph, other);
  if (m2 == 7) y *= 1.0f - w2 + w2 * other;
  else if (m2 == 9 && ph >= 0.5f) y *= 1.0f - 2.0f * w2;
  return y;
}

/* ---- FM4 ---------------------------------------------------------------------------------------------------------- */
static const uint8_t ALG_MOD[11][4] = {          /* bit j = op j modulates this op (ops 0..3 = 1..4) */
  { 2, 4, 8, 0 }, { 2, 12, 0, 0 }, { 6, 0, 8, 0 }, { 14, 0, 0, 0 }, { 2, 0, 8, 0 }, { 8, 8, 8, 0 },
  { 2, 0, 0, 0 }, { 0, 0, 0, 0 }, { 2, 4, 0, 0 }, { 4, 4, 8, 0 }, { 6, 8, 8, 0 } };
static const uint8_t ALG_CAR[11] = { 1, 1, 1, 1, 5, 7, 13, 15, 9, 3, 1 };
int fm_mods(int alg, int op) { return alg >= 0 && alg < 11 && op >= 0 && op < 4 ? ALG_MOD[alg][op] : 0; }
int fm_carrier(int alg, int op) { return alg >= 0 && alg < 11 && op >= 0 && op < 4 && (ALG_CAR[alg] >> op & 1); }
static const float FM_RATIOS[16] = { 0.5f, 1, 1.5f, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16 };

/* ---- PLUCK modal sets ----------------------------------------------------------------------------------------------- */
static const float MODES[5][6] = {
  { 1, 3.93f, 9.2f, 16.4f, 25.6f, 36.1f },        /* bar */
  { 0.5f, 1, 1.183f, 1.506f, 2.0f, 2.662f },      /* bell */
  { 1, 2.57f, 4.18f, 5.66f, 7.3f, 9.1f },         /* wood */
  { 1, 2.32f, 4.25f, 6.63f, 9.38f, 12.5f },       /* glass */
  { 1, 2.0f, 2.98f, 4.2f, 5.43f, 6.8f } };        /* steel */

/* the slots at a note's start: the string is tuned and the bell struck once, so the macros must be in them already */
static void start_slots(voice *v, const float *p)
{
  for (int i = 0; i < 20; i++) v->sm[i] = p_of(v, p, i);
  for (int k = 0; k < 8; k++) { int so = choice(p[SL_MSRC0 + k], NMSRC) - 7, i = choice(p[SL_MDST0 + k], NMDST) - D_SLOT0;
    if (so >= 0 && so < 4 && i >= 0 && i < 20 && p[SL_MAC0 + so] > 0) v->sm[i] = clampf(v->sm[i] + p[SL_MAC0 + so] * (p[SL_MAMT0 + k] * 2.0f - 1.0f), 0, 1); }
}

/* ---- notes -------------------------------------------------------------------------------------------------------- */
static void voice_start(int t, voice *v, int note, float vel, int row, uint32_t lock, int retrig)
{
  const track_t *tr = &SONG.trk[t];
  const float *p = PCUR[t];
  tstate *s = &TS[t];
  int eng = (int)tr->engine;
  int was_on = v->on;
  v->note = note; v->row = row; v->vel = vel; v->gate = 1; v->age = s->clock++;
  v->nl = step_locks(t, lock, v->ls, v->lv);
  v->target = tuned((float)note); start_slots(v, p);
  if (!v->on || retrig) {
    v->pitch = (float)note;
    v->rnd = vd_noise_next(&NZ[t]);
    if (!v->on) {
      for (int c = 0; c < 2; c++) {
        for (int u = 0; u < 7; u++) v->ph[c][u] = (float)((trand(t) >> 8) & 0xFFFF) / 65536.0f;
        v->s1[c].ic1 = v->s1[c].ic2 = v->s2[c].ic1 = v->s2[c].ic2 = 0;
        for (int k = 0; k < 4; k++) v->lad[c][k] = 0;
        for (int k = 0; k < 3; k++) v->fv[c][k].ic1 = v->fv[c][k].ic2 = 0;
      }
      v->sub = 0;
    }
    v->on = 1; v->rel_amp = 1;
    vd_env_set(&v->e1, env_time(p_of(v, p, SL_A1)) - 0.0004f, env_time(p_of(v, p, SL_D1)), p_of(v, p, SL_S1), env_time(p_of(v, p, SL_R1)), SR);
    vd_env_set(&v->e2, env_time(p_of(v, p, SL_A2)) - 0.0004f, env_time(p_of(v, p, SL_D2)), p_of(v, p, SL_S2), env_time(p_of(v, p, SL_R2)), SR);
    vd_env_gate(&v->e1, 1); vd_env_gate(&v->e2, 1);
    if (eng == E_FM4) for (int k = 0; k < 4; k++) { v->fph[k] = 0; v->fo[k] = 0; v->fenv[k] = 1.0f; v->fdec[k] = vd_coef(0.02f + p_of(v, p, FM_D1 + k) * p_of(v, p, FM_D1 + k) * 4.0f, SR); }
    if (eng == E_PLUCK) {
      int mode = choice(v->sm[PL_MODE], 7);
      v->modal = mode >= 2;
      float f = vd_mtof(tuned((float)note));
      if (!v->modal) {
        v->ksd = clampf(SR / f, 4.0f, (float)KSN - 4);
        float dec = 0.3f + v->sm[PL_DECAY] * v->sm[PL_DECAY] * 9.0f;
        v->ksg = clampf(vd_exp2(-9.97f / (dec * f)), 0, 0.99995f);   /* -60 dB over the decay, never over 1 */
        v->kslp = 0.15f + v->sm[PL_BRIGHT] * (mode == 1 ? 0.5f : 0.84f);
        float dmp = v->sm[PL_DAMP];                         /* a hand on the string: shorter and darker */
        v->ksg *= 1.0f - dmp * dmp * 0.25f; v->kslp *= 1.0f - dmp * 0.6f;
        float *b = KSB[t][v - s->v];
        for (int i = 0; i < KSN; i++) b[i] = 0;
        v->exc = v->ksd * (1.0f + v->sm[PL_EXC] * 1.5f);
      } else {
        const float *r = MODES[mode - 2];
        float dec = 0.2f + v->sm[PL_DECAY] * v->sm[PL_DECAY] * 6.0f;
        dec /= 1.0f + v->sm[PL_DAMP] * v->sm[PL_DAMP] * 12.0f;
        for (int k = 0; k < 6; k++) {
          float fk = f * r[k]; if (fk > SR * 0.45f) { v->rgain[k] = 0; continue; }
          float tk = dec / (1.0f + (float)k * (1.2f - v->sm[PL_BRIGHT]) * 1.5f);
          float rr = 1.0f - 6.91f / (tk * SR);                  /* -60 dB over tk, always under 1 */
          float w = fk * ISR;
          v->rcoef[k][0] = 2.0f * rr * vd_sin(w + 0.25f); v->rcoef[k][1] = -rr * rr;
          v->rz[k][0] = v->rz[k][1] = 0;
          float pos = v->sm[PL_POS];
          v->rgain[k] = vd_absf(vd_sin(((float)k + 1.0f) * (0.05f + pos * 0.45f))) / (1.0f + (float)k * 0.4f);
        }
        v->exc = 0.003f * SR * (1.0f + v->sm[PL_EXC] * 6.0f);
        /* a two-pole rings 1 / sin(w) times its input: low modes would be thousands of times louder. Even them out,
           and a longer strike adds energy, not loudness */
        float en = 1.0f / vd_sqrt(v->exc / (0.003f * SR));
        for (int k = 0; k < 6; k++) { float w = f * r[k] * ISR; v->rgain[k] *= vd_absf(vd_sin(w)) * 0.7f * en; }
      }
      v->ksw = 0;
    }
    if (eng == E_GRAIN) { v->scan = 0; v->gnext = 0; v->gover = 0.3f; v->genv = 0.01f; v->gagc = 1.5f; for (int k = 0; k < NGR; k++) v->g[k].on = 0; }
  }
  if (eng >= E_SWARM) {
    for (int i = 0; i < XNP; i++) v->xp[i] = clampf(i < 20 ? v->sm[i] : p_of(v, p, i), 0, 1);
    if (eng >= E_KEYS) xeng2_start(t, &v->x, eng, v->xp, note, vel, !was_on || retrig);
    else xeng_start(t, &v->x, eng, v->xp, note, vel, KSB[t][v - s->v], !was_on || retrig);
    v->x.note = note;
  }
}

static voice *voice_pick(tstate *s, int note, int row)
{
  for (int i = 0; i < NV; i++) if (s->v[i].on && s->v[i].note == note && s->v[i].row == row) return &s->v[i];
  for (int i = 0; i < NV; i++) if (!s->v[i].on) return &s->v[i];
  voice *best = &s->v[0];
  for (int i = 1; i < NV; i++) {               /* steal: released before held, then the oldest */
    voice *v = &s->v[i];
    if ((v->gate == 0 && best->gate) || (v->gate == best->gate && v->age < best->age)) best = v;
  }
  return best;
}

double NOTE_TICK[NT];
void synth_note_on(int t, int note, float vel, int row, uint32_t lock, int legato)
{
  NOTE_TICK[t] = seq_tick_now();
  tstate *s = &TS[t];
  const float *p = PCUR[t];
  int mode = choice(p[SL_VMODE], 3);
  if (SONG.trk[t].engine == E_BASS && mode == 0) mode = 2;
  if (mode == 0) { voice_start(t, voice_pick(s, note, row), note, vel, row, lock, 1); return; }
  /* mono and legato: one voice, a note stack */
  voice *v = &s->v[0];
  int held = v->on && v->gate;
  if (s->nstack < 8) s->stack[s->nstack++] = note;
  int glide = (mode == 2 && held) || legato;
  v->glide = glide ? vd_coef(0.005f + p[SL_GLIDE] * p[SL_GLIDE] * 0.6f, SR / CR) : 0.0f;
  voice_start(t, v, note, vel, row, lock, !(mode == 2 && held));
  if (!glide) v->pitch = (float)note;
}

void synth_note_off(int t, int note, int row)
{
  tstate *s = &TS[t];
  const float *p = PCUR[t];
  int mode = choice(p[SL_VMODE], 3);
  if (SONG.trk[t].engine == E_BASS && mode == 0) mode = 2;
  if (mode == 0) {
    for (int i = 0; i < NV; i++) { voice *v = &s->v[i]; if (v->on && v->gate && v->note == note && v->row == row) { v->gate = 0; vd_env_gate(&v->e1, 0); vd_env_gate(&v->e2, 0); } }
    return;
  }
  int k = 0;
  for (int i = 0; i < s->nstack; i++) if (s->stack[i] != note) s->stack[k++] = s->stack[i];
  s->nstack = k;
  voice *v = &s->v[0];
  if (!v->on) return;
  if (k > 0 && v->note == note) { v->note = s->stack[k - 1]; v->target = tuned((float)v->note);
                                  v->glide = vd_coef(0.005f + p[SL_GLIDE] * p[SL_GLIDE] * 0.6f, SR / CR); return; }
  if (k == 0) { v->gate = 0; vd_env_gate(&v->e1, 0); vd_env_gate(&v->e2, 0); }
}

void synth_all_off(int t)
{
  tstate *s = &TS[t];
  for (int i = 0; i < NV; i++) { s->v[i].gate = 0; vd_env_gate(&s->v[i].e1, 0); vd_env_gate(&s->v[i].e2, 0); }
  s->nstack = 0;
}
/* the engine changed: its voices hold another engine's state, so they go at once */
void synth_kill(int t)
{
  tstate *s = &TS[t];
  for (int i = 0; i < NV; i++) { s->v[i].on = 0; s->v[i].gate = 0; }
  s->nstack = 0;
}
int synth_active(int t) { int n = 0; for (int i = 0; i < NV; i++) n += TS[t].v[i].on; return n; }

/* ---- the control-rate step of a voice ------------------------------------------------------------------------------ */
static void voice_control(int t, voice *v, const float *p, int eng, const float *macro)
{
  tstate *s = &TS[t];
  if (v->glide > 0) v->pitch = v->target + (v->pitch - v->target) * v->glide; else v->pitch = v->target;
  float src[NMSRC];
  src[0] = 0; src[1] = v->ev2; src[2] = s->lfo_val[0]; src[3] = s->lfo_val[1]; src[4] = v->vel; src[5] = ((float)v->note - 60.0f) / 36.0f;
  src[6] = v->rnd; src[7] = macro[0]; src[8] = macro[1]; src[9] = macro[2]; src[10] = macro[3]; src[11] = s->modw; src[12] = s->follow; src[13] = v->ev1;
  float dm[NMDST];
  for (int i = 0; i < NMDST; i++) dm[i] = 0;
  for (int k = 0; k < 8; k++) {
    int so = choice(p[SL_MSRC0 + k], NMSRC), de = choice(p[SL_MDST0 + k], NMDST);
    if (!so || !de) continue;
    dm[de] += src[so] * (p[SL_MAMT0 + k] * 2.0f - 1.0f);
  }
  if (!(s->mlk >> 2 & 1) && macro[2] > 0.001f) {       /* MOTION, unsent: a wobble on the beat, the filter, the level and the engine's own shape */
    float w = s->wob * macro[2];
    dm[D_CUT] += w * 0.3f; dm[D_AMP] += (w - macro[2]) * 0.3f;
    int i = eng == E_WAVE || eng == E_PAD || eng == E_SAW7 ? SL_A_POS : eng == E_GRAIN ? G_POS : eng == E_VOICE ? V_MORPH : eng == E_FM4 ? FM_L2 : -1;
    if (i >= 0) dm[D_SLOT0 + i] += w * 0.35f; }
  #define PS(i) clampf(p_of(v, p, (i)) + ((i) < 20 ? dm[D_SLOT0 + (i)] : 0.0f), 0.0f, 1.0f)
  for (int i = 0; i < 20; i++) v->sm[i] = PS(i);
  float acc = (v->vel > 0.86f) ? p[SL_ACCENT] : 0.0f;
  float pitch = v->pitch + dm[D_PITCH] * 24.0f;
  /* vibrato for the voice engine */
  if (eng == E_VOICE) { v->vib += (0.5f + PS(V_VIBR) * 7.0f) * (float)CR * ISR; if (v->vib > 1) v->vib -= 1; pitch += vd_sin(v->vib) * PS(V_VIBD) * 0.6f * clampf(v->ev1 * 1.5f, 0, 1); }
  int osc_eng = eng == E_WAVE || eng == E_SAW7 || eng == E_BASS || eng == E_PAD;
  float octA = osc_eng ? (float)(choice(PS(SL_A_OCT), 7) - 3) * 12.0f : 0.0f;
  float fA = vd_mtof(pitch + octA);
  v->dtA = fA * ISR;
  float semiB = osc_eng ? (float)(choice(PS(SL_B_SEMI), 49) - 24) + (PS(SL_B_FINE) - 0.5f) : 0.0f;
  v->dtB = vd_mtof(pitch + octA + semiB) * ISR;
  v->dtS = v->dtA * 0.5f;
  v->posA = PS(SL_A_POS); v->posB = PS(SL_B_POS);
  v->warpA = PS(SL_A_WARP); v->warpB = PS(SL_B_WARP);
  v->lvA = PS(SL_A_LVL); v->lvB = osc_eng ? PS(SL_B_LVL) : 0.0f; v->lvS = PS(SL_SUB); v->lvN = PS(SL_NOISE);
  v->uni = (eng == E_WAVE || eng == E_SAW7 || eng == E_PAD) ? 1 + choice(PS(SL_UNI), 7) : 1; v->det = PS(SL_DETUNE); v->blend = PS(SL_BLEND); v->spread = PS(SL_SPREAD);
  v->w2A = PS(SL_A_W2A); v->w2B = PS(SL_B_W2A);
  if (eng == E_FM4) for (int k = 0; k < 4; k++) v->fml[k] = PS(FM_L1 + k);        /* the matrix and the macros reach the levels */
  if (eng == E_GRAIN) v->gpos = PS(G_POS);
  v->mipA = wt_mip(v->dtA * (1.0f + v->warpA * 6.0f) * (1.0f + v->w2A * 7.0f)); v->mipB = wt_mip(v->dtB * (1.0f + v->warpB * 6.0f) * (1.0f + v->w2B * 7.0f));
  v->drive = clampf(p[SL_DRIVE] + dm[D_DRIVE] + acc * 0.3f, 0, 1);
  if (s->mlk >> 8 & 1) v->drive += macro[1] * 2.0f;               /* DIRT goes past the knob: a quiet voice bites as well */
  v->ftype = choice(p_of(v, p, SL_FTYPE), NFTYPE);
  float cut = clampf(p_of(v, p, SL_CUT) + dm[D_CUT] + (p[SL_FENV] * 2.0f - 1.0f) * v->ev2 * (1.0f + acc) + p[SL_KEYTRK] * ((float)v->note - 60.0f) / 96.0f, 0, 1);
  float res = clampf(p_of(v, p, SL_RES) + dm[D_RES] + acc * 0.15f, 0, 0.99f);
  float hz = 20.0f * vd_exp2(cut * 10.0f);
  if (v->ftype != 10) filter_coefs(v, v->ftype, clampf(hz, 20.0f, SR * 0.45f), res);
  if (v->gate || v->e1.stage == 3) { VFCUT[t] = hz; VFRES[t] = res; VFTYPE[t] = v->ftype;
    VENV[t][0] = v->e1.level; VSTG[t][0] = v->e1.stage; VENV[t][1] = v->e2.level; VSTG[t][1] = v->e2.stage;
    if (eng == E_FM4) { int alg = choice(p[SL_EA], 11); for (int k = 0; k < 4; k++) FMAMP[t][k] = v->fml[k] * v->e1.level * ((ALG_CAR[alg] >> k & 1) ? 1.0f : clampf(v->fenv[k] * 4.0f, 0, 1.5f)); } }
  v->amp = clampf(1.0f + dm[D_AMP], 0, 2) * (1.0f - p[SL_VELS] + p[SL_VELS] * v->vel) * (1.0f + acc * 0.4f);
  v->pan = clampf(dm[D_PAN], -1, 1);
  if (eng >= E_SWARM) for (int i = 0; i < XNP; i++) v->xp[i] = clampf(PS(i), 0, 1);   /* (counts index arrays) */
  if (v == &s->v[live_vi[t]]) {                  /* the newest voice: everything as it is this moment, for the pictures */
    for (int i = 0; i < 20; i++) PLIVE[t][i] = PS(i);
    for (int i = 20; i < NP; i++) PLIVE[t][i] = p[i];
    for (int k = 0; k < v->nl; k++) if (v->ls[k] >= 20 && v->ls[k] < NP) PLIVE[t][v->ls[k]] = v->lv[k];
    PLIVE[t][SL_CUT] = cut; PLIVE[t][SL_RES] = res; PLIVE[t][SL_DRIVE] = v->drive > 1 ? 1 : v->drive;
    for (int i = 0; i < NMSRC; i++) MSRCV[t][i] = src[i];
    PNOW[t] = pitch; PKEY[t] = v->target;
    { int mid = v->uni / 2; for (int u = 0; u < 7; u++) { float d = v->ph[0][u] - v->ph[0][mid]; UPH[t][u] = d < 0 ? d + 1 : d; } float d = v->ph[1][mid] - v->ph[0][mid]; UPH[t][7] = d < 0 ? d + 1 : d; }
    PLIVE_ON[t] = 1; }
  #undef PS
}

/* ---- the sample loop of one voice, n <= CR samples, adds to L R -------------------------------------------------- */
static void voice_run(int t, voice *v, const float *p, int eng, float *L, float *R, int n)
{
  tstate *s = &TS[t];
  vd_noise *nz = &NZ[t];
  int tabA = choice(p[SL_A_TAB], NTAB), tabB = choice(p[SL_B_TAB], NTAB);
  int wmA = choice(p[SL_A_WMODE], NWARP), wmB = choice(p[SL_B_WMODE], NWARP);
  int w2mA = choice(p[SL_A_W2], NWARP), w2mB = choice(p[SL_B_W2], NWARP);
  int U = v->uni;
  float det[7], gl[7], gr[7];
  float dsp = v->det * v->det * 0.9f;            /* semitones at the edges */
  float norm = 0;
  for (int u = 0; u < U; u++) {
    float x = U > 1 ? (float)u / (float)(U - 1) * 2.0f - 1.0f : 0.0f;
    det[u] = vd_exp2(x * dsp / 12.0f);
    float g = (U > 1 && (u != U / 2)) ? v->blend : 1.0f;
    if (U == 1) g = 1;
    float pan = x * v->spread;
    gl[u] = g * (pan > 0 ? 1.0f - pan : 1.0f); gr[u] = g * (pan < 0 ? 1.0f + pan : 1.0f);
    norm += g;
  }
  norm = 1.0f / (norm > 1 ? vd_sqrt(norm) * 1.2f : 1.0f);
  float panL = v->pan > 0 ? 1.0f - v->pan : 1.0f, panR = v->pan < 0 ? 1.0f + v->pan : 1.0f;
  int ft = v->ftype;
  for (int i = 0; i < n; i++) {
    float e1 = vd_env_next(&v->e1); v->ev2 = vd_env_next(&v->e2); v->ev1 = e1;
    float l = 0, r = 0;
    switch (eng) {
    case E_WAVE: {
      for (int u = 0; u < U; u++) {
        float pa = v->ph[0][u], pb = v->ph[1][u];
        float b = v->lvB > 0.001f ? wt_warp2(tabB, v->posB, v->mipB, wmB, v->warpB, w2mB, v->w2B, pb, v->fbm) : 0.0f;
        float a = wt_warp2(tabA, v->posA, v->mipA, wmA, v->warpA, w2mA, v->w2A, pa, b);
        float o = a * v->lvA + b * v->lvB;
        l += o * gl[u]; r += o * gr[u];
        pa += v->dtA * det[u]; if (pa >= 1) pa -= 1; v->ph[0][u] = pa;
        pb += v->dtB * det[u]; if (pb >= 1) pb -= 1; v->ph[1][u] = pb;
        if (u == 0) v->fbm = a;
      }
      l *= norm; r *= norm;
      break; }
    case E_SAW7: case E_PAD: {
      float shape = v->posA;
      for (int u = 0; u < U; u++) {
        float pa = v->ph[0][u], dt = v->dtA * det[u];
        float o = vd_saw(pa, dt) * (1 - shape);
        if (shape > 0.01f) { float pw = 0.5f + (eng == E_PAD ? 0.4f * p[PD_PWM] * vd_sin(v->pwm + (float)u * 0.13f) : 0.0f);
          float q = pa + pw; if (q >= 1) q -= 1; o += (vd_saw(pa, dt) - vd_saw(q, dt)) * 0.5f * shape; }
        if (v->lvB > 0.001f) { float pb = v->ph[1][u], db = v->dtB * det[u], sb = v->posB, ob = vd_saw(pb, db) * (1 - sb);
          if (sb > 0.01f) { float q = pb + 0.5f; if (q >= 1) q -= 1; ob += (vd_saw(pb, db) - vd_saw(q, db)) * 0.5f * sb; }
          o += ob * v->lvB; pb += db; if (pb >= 1) pb -= 1; v->ph[1][u] = pb; }
        l += o * gl[u]; r += o * gr[u];
        pa += dt; if (pa >= 1) pa -= 1; v->ph[0][u] = pa;
      }
      if (eng == E_PAD) v->pwm += pwm_inc, v->pwm -= (float)(int)v->pwm;
      l *= norm * v->lvA; r *= norm * v->lvA;
      break; }
    case E_BASS: {
      float pa = v->ph[0][0], dt = v->dtA, shape = v->posA;
      float o = vd_saw(pa, dt) * (1 - shape) + vd_square(pa, dt) * shape;
      pa += dt; if (pa >= 1) pa -= 1; v->ph[0][0] = pa;
      if (v->lvB > 0.001f) { float pb = v->ph[1][0]; o += vd_saw(pb, v->dtB) * v->lvB; pb += v->dtB; if (pb >= 1) pb -= 1; v->ph[1][0] = pb; }
      l = r = o * v->lvA;
      break; }
    case E_FM4: {
      int alg = choice(p[SL_EA], 11); float fbk = p[SL_EB] * 0.25f;
      float out = 0;
      for (int k = 3; k >= 0; k--) {
        float m = 0; uint8_t mm = ALG_MOD[alg][k];
        for (int j = 0; j < 4; j++) if (mm & (1 << j)) m += v->fo[j];
        if (k == 3) m += v->fo[3] * fbk;
        float ratio = FM_RATIOS[choice(p_of(v, p, FM_R1 + k), 16)];
        float lv = v->fml[k];
        v->fenv[k] = 0.25f + (v->fenv[k] - 0.25f) * v->fdec[k];
        float ph = v->fph[k] + m * 0.18f; ph -= (float)(int)ph; if (ph < 0) ph += 1;
        float o = vd_sin(ph);
        int car = ALG_CAR[alg] & (1 << k);
        v->fo[k] = o * lv * (car ? 1.0f : v->fenv[k] * 6.0f);
        if (car) out += o * lv;
        v->fph[k] += v->dtA * ratio; if (v->fph[k] >= 1) v->fph[k] -= (float)(int)v->fph[k];
      }
      l = r = out * 0.6f;
      break; }
    case E_VOICE: {
      float pa = v->ph[0][0];
      float g = vd_saw(pa, v->dtA);
      v->glot += (g - v->glot) * 0.35f;                     /* a soft glottal pulse */
      float src = v->glot + vd_noise_next(nz) * v->sm[V_BREATH] * 0.5f;
      pa += v->dtA; if (pa >= 1) pa -= 1; v->ph[0][0] = pa;
      l = r = src * 0.25f;                                   /* the formant peaks ring loud: level with the others */
      break; }
    case E_PLUCK: {
      float o = 0;
      float ex = 0;
      if (v->exc > 0) { ex = vd_noise_next(nz) * (v->modal ? 1.0f : 0.8f); if (v->modal && v->sm[PL_EXC] < 0.3f) ex = (v->ksw == 0) ? 1.0f : ex * 0.1f; v->exc -= 1; }
      if (!v->modal) {
        float *b = KSB[t][v - s->v];
        float rp = (float)v->ksw - v->ksd; while (rp < 0) rp += KSN;
        int i0 = (int)rp; float m = rp - (float)i0; int i1 = (i0 + 1) & (KSN - 1); i0 &= KSN - 1;
        float d = b[i0] + (b[i1] - b[i0]) * m;
        v->fo_last += (d - v->fo_last) * v->kslp;
        float y = ex + v->fo_last * v->ksg;
        b[v->ksw & (KSN - 1)] = flushf(y);
        o = y;
      } else {
        for (int k = 0; k < 6; k++) {
          if (v->rgain[k] <= 0) continue;
          float y = ex * v->rgain[k] + v->rcoef[k][0] * v->rz[k][0] + v->rcoef[k][1] * v->rz[k][1];
          v->rz[k][1] = v->rz[k][0]; v->rz[k][0] = flushf(y);
          o += y;
        }
        o *= 0.08f;
      }
      v->ksw++;
      l = r = o;
      break; }
    case E_SWARM: case E_ORBIT: case E_RAIN: case E_INSECT: case E_BOW: case E_BLOW: case E_CHAOS: case E_BYTE:
      xeng_run(t, &v->x, eng, v->xp, v->dtA * SR, v->gate, KSB[t][v - s->v], &l, &r);
      break;
    case E_KEYS: case E_ORGAN: case E_STRINGS: case E_CHIP: case E_METAL: case E_CHOP: case E_CANVAS: case E_COMPASS:
      xeng2_run(t, &v->x, eng, v->xp, v->dtA * SR, v->gate, &l, &r);
      break;
    case E_GRAIN: {
      int len = GLEN[t]; if (len < 1000) break;
      const float *src = GSRC[t];
      for (int k = 0; k < NGR; k++) {
        grain *g = &v->g[k];
        if (!g->on) continue;
        float x = g->age / g->len;
        if (x >= 1) { g->on = 0; continue; }
        float w = (x < 0.25f ? hannf(x * 2.0f) : x > 0.75f ? hannf((x - 0.5f) * 2.0f) : 1.0f) * g->amp;   /* a rounded flat top: body, no clicks */
        float pos = g->pos + (g->rev ? -g->age : g->age) * g->rate;
        while (pos < 0) pos += (float)len;
        int ip = (int)pos; float m = pos - (float)ip; ip %= len; int jp = ip + 1; if (jp >= len) jp = 0;
        float sm = (src[ip] + (src[jp] - src[ip]) * m) * w;
        l += sm * (1.0f - g->pan); r += sm * (1.0f + g->pan);
        g->age += 1;
      }
      { float e2 = l * l + r * r; v->genv += (e2 - v->genv) * (e2 > v->genv ? 0.0002f : 0.00005f);   /* a slow level: the cloud as loud whatever the knobs */
        float gg = 0.3f / vd_sqrt(v->genv + 1e-6f); if (gg > 6.0f) gg = 6.0f; if (gg < 0.15f) gg = 0.15f;
        v->gagc += (gg - v->gagc) * 0.0005f; l *= v->gagc; r *= v->gagc; }
      break; }
    }
    if (eng != E_GRAIN && eng != E_FM4 && v->lvS > 0.001f) {
      float so = vd_sin(v->sub) * v->lvS; v->sub += v->dtS; if (v->sub >= 1) v->sub -= 1; l += so; r += so; }
    if (v->lvN > 0.001f && eng != E_GRAIN) { float nn = vd_noise_next(nz) * v->lvN * 0.5f; l += nn; r += nn; }
    if (eng == E_VOICE) { l = filter_tick(v, 0, t, 9, l, 0) ; r = l; }
    { float q = (vd_absf(l) + vd_absf(r)) * 0.5f * v->amp; if (q > pre_pk[t]) pre_pk[t] = q; }
    if (ft != 10) {
      if (U > 1 || eng == E_GRAIN || (eng >= E_SWARM && eng != E_BOW && eng != E_BLOW && eng != E_BYTE)) { l = filter_tick(v, 0, t, ft, l, v->drive); r = filter_tick(v, 1, t, ft, r, v->drive); }
      else { l = filter_tick(v, 0, t, ft, l, v->drive); r = l; }
    }
    if (v->drive > 1.0f && ft != 10) {              /* DIRT over the top bites after the filter too: the only place it is heard on a sound that is driven and closed already */
      float e = (v->drive - 1.0f) * 0.4f; if (e > 0.8f) e = 0.8f; l += (vd_tanh(l * 8.0f) * 0.3f - l) * e; r += (vd_tanh(r * 8.0f) * 0.3f - r) * e; }
    if (ft == 7 || ft == 8) { v->cw++; if (v->cw >= CBN) v->cw = 0; }
    float a = (eng == E_PLUCK ? (v->gate ? 1.0f : e1) : e1) * v->amp;
    L[i] += l * a * panL; R[i] += r * a * panR;
  }
  if (v->e1.stage == 0 && !(eng == E_PLUCK && v->gate)) v->on = 0;
  if (eng == E_PLUCK && !v->gate && v->e1.stage == 0) v->on = 0;
}

/* VOICE: set the formants per control step (vowel A -> B by morph, the talk sweeps it per note) */
static void voice_formants(int t, voice *v, const float *p)
{
  (void)p;
  float morph = v->sm[V_MORPH];
  float talk = v->sm[V_TALK];
  if (talk > 0.01f) morph = clampf(morph + (1.0f - v->ev2) * talk, 0, 1);   /* the syllable: vowel A slides to B as ENV 2 falls */
  if (v->gate) VMORPH[t] = morph;
  int a = choice(v->sm[V_VOWA], 5), b = choice(v->sm[V_VOWB], 5);
  float sh = 0.7f + v->sm[V_SHIFT] * 0.9f;
  for (int i = 0; i < 3; i++) {
    float f = (VFMT[a][i] * (1 - morph) + VFMT[b][i] * morph) * sh;
    vd_svf_set(&v->fvc[i], clampf(f, 100.0f, SR * 0.45f), 8.0f + v->sm[V_SIZE] * 8.0f, SR);
  }
}

/* GRAIN: emitters spawn grains at the control rate */
static void grain_spawn(int t, voice *v, const float *p)
{
  (void)p;
  int len = GLEN[t]; if (len < 1000) return;
  float dens = 2.0f + v->sm[G_DENS] * v->sm[G_DENS] * 160.0f;          /* grains per second */
  int emit = 1 + choice(v->sm[G_EMIT], 4);
  v->scan += (v->sm[G_SCAN] - 0.5f) * 2.0f * (float)CR * ISR * 0.25f;
  v->gnext -= (float)CR * ISR * dens * (float)emit;
  { float gl = 0.01f + v->sm[G_SIZE] * v->sm[G_SIZE] * 0.5f, over = dens * (float)emit * gl * 0.75f; if (over > (float)NGR) over = (float)NGR;   /* how many sound at once */
    v->gover = 0.55f / vd_sqrt(over < 1.0f ? 1.0f : over); }
  float ratio = vd_exp2((v->pitch - (GKIND[t] < 3 ? 48.0f : 60.0f)) / 12.0f);   /* the gliding pitch: the built-in sources are on C3, the song on C4 */
  while (v->gnext <= 0) {
    v->gnext += 1.0f;
    int k = 0; while (k < NGR && v->g[k].on) k++;
    if (k == NGR) break;
    grain *g = &v->g[k];
    int e = (int)(trand(t) % (uint32_t)emit);
    float base = v->gpos + (float)e * 0.17f + v->scan;
    base -= (float)(int)base; if (base < 0) base += 1;
    float pos = base + (vd_noise_next(&NZ[t]) * 0.5f) * v->sm[G_SPRAY] * 0.3f;
    pos -= (float)(int)pos; if (pos < 0) pos += 1;
    g->pos = pos * (float)len;
    g->len = (0.01f + v->sm[G_SIZE] * v->sm[G_SIZE] * 0.5f) * SR;
    { float u = (float)(trand(t) & 1023) / 1023.0f, pr = v->sm[G_PRAND], j = 0;        /* PITCH RND: grains an octave up, a fifth, an octave down */
      if (u < pr * 0.45f) j = 12; else if (u < pr * 0.7f) j = 7; else if (u < pr * 0.85f) j = -12; else if (u < pr) j = 19;
      g->rate = ratio * vd_exp2(j / 12.0f + vd_noise_next(&NZ[t]) * 0.002f); }
    g->rev = (float)(trand(t) & 1023) / 1023.0f < v->sm[G_REV];
    g->pan = vd_noise_next(&NZ[t]) * v->sm[G_SPREAD];
    g->amp = 0.75f + 0.25f * (float)(trand(t) & 255) / 255.0f;
    g->age = 0; g->on = 1;
  }
}

/* ---- the track: control steps and the voices ----------------------------------------------------------------- */
void synth_render(int t, float *L, float *R, int n, double tick0, double tps)
{
  tstate *s = &TS[t];
  const track_t *tr = &SONG.trk[t];
  const float *p = PCUR[t];
  int eng = (int)tr->engine;
  s->mlk = 0; for (int k = 0; k < 8; k++) { int so = choice(p[SL_MSRC0 + k], NMSRC) - 7; if (so >= 0 && so < 4 && choice(p[SL_MDST0 + k], NMDST) && vd_absf(p[SL_MAMT0 + k] * 2 - 1) > 0.02f) s->mlk |= 1 << so | (so == 1 && choice(p[SL_MDST0 + k], NMDST) == D_DRIVE && p[SL_MAMT0 + k] > 0.97f ? 256 : 0); }
  float macro[4] = { p[SL_MAC0], p[SL_MAC0 + 1], p[SL_MAC0 + 2], p[SL_MAC0 + 3] };
  for (int i0 = 0; i0 < n; i0 += CR) {
    int m = n - i0 < CR ? n - i0 : CR;
    /* LFOs (FADE: after a rest the LFO comes in slowly with the first note; track spare[1], a byte each) */
    int anyon = 0; for (int vi = 0; vi < NV; vi++) if (s->v[vi].on) { anyon = 1; break; }
    for (int k = 0; k < 2; k++) {
      int shape = choice(p[SL_L1SHAPE + k * 3], NLFO), sy = choice(p[SL_L1SYNC + k * 3], NLSYNC);
      float rate = p[SL_L1RATE + k * 3];
      float ph = s->lfo_ph[k], old = ph;
      if (sy == 0) { ph += 0.02f * vd_exp2(rate * 10.0f) * (float)m * ISR; ph -= (float)(int)ph; }
      else { double q = (double)SYNC_Q[sy] * PPQ; double tk = tick0 + (double)i0 * tps; ph = (float)(tk / q - (double)(long)(tk / q)); }
      s->lfo_ph[k] = ph;
      s->lfo_val[k] = lfo_shape(s, k, shape, ph, ph < old, tr->lfo_draw[k]);
      { float fd = (float)(tr->spare[1] >> (8 * k) & 255) / 255.0f;
        if (fd <= 0) s->lfo_g[k] = 1;
        else if (!anyon) s->lfo_g[k] = 0;
        else { s->lfo_g[k] += (float)m * ISR / (0.05f + fd * fd * 8.0f); if (s->lfo_g[k] > 1) s->lfo_g[k] = 1; }
        s->lfo_val[k] *= s->lfo_g[k]; }
      LFOV[t][k] = s->lfo_val[k];
    }
    if (VZ.playing && tps > 0) { double q = (tick0 + (double)i0 * tps) / PPQ; s->wobp = (float)(q - (double)(long)q); }     /* one swing a beat, stopped: two a second */
    else { s->wobp += 2.0f * (float)m * ISR; s->wobp -= (float)(int)s->wobp; }
    s->wob = vd_sin(s->wobp + 0.25f);
    if (eng == E_PAD) {                 /* the PWM sweeps once a bar with the song, on the bar line; stopped: 0.6 Hz free */
      if (VZ.playing && tps > 0) { double tk = tick0 + (double)i0 * tps, q = 4.0 * PPQ; float ph = (float)(tk / q - (double)(long)(tk / q));
        for (int vi = 0; vi < NV; vi++) s->v[vi].pwm = ph; pwm_inc = (float)(tps / q); PADPW[t] = ph; }
      else { pwm_inc = 0.6f * ISR; for (int vi = 0; vi < NV; vi++) if (s->v[vi].on) { PADPW[t] = s->v[vi].pwm; break; } } }
    int vis = 1;
    { int b = -1; for (int vi = 0; vi < NV; vi++) if (s->v[vi].on && (b < 0 || (s->v[vi].gate && !s->v[b].gate) || (s->v[vi].gate == s->v[b].gate && s->v[vi].age > s->v[b].age))) b = vi;
      live_vi[t] = b < 0 ? 0 : b; if (b < 0) { PLIVE_ON[t] = 0; for (int i = 0; i < NP; i++) PLIVE[t][i] = p[i]; } }
    for (int vi = 0; vi < NV; vi++) { voice *v = &s->v[vi];                      /* the voices, for the picture */
      VVOX[t][vi][0] = v->on ? v->pitch : -1;   /* the note it plays, gliding, as the keys and SEQ name it */
      VVOX[t][vi][1] = v->on ? v->e1.level * v->vel : 0; VVOX[t][vi][2] = v->gate; }
    for (int vi = 0; vi < NV; vi++) {
      voice *v = &s->v[vi];
      if (!v->on) continue;
      voice_control(t, v, p, eng, macro);
      if (eng >= E_KEYS) { xeng2_control(t, &v->x, eng, v->xp, v->dtA * SR, v->gate, vis); vis = 0; }
      else if (eng >= E_SWARM) { xeng_control(t, &v->x, eng, v->xp, v->dtA * SR, v->gate, vis); vis = 0; }
      if (eng == E_VOICE) voice_formants(t, v, p);
      if (eng == E_GRAIN) grain_spawn(t, v, p);
      voice_run(t, v, p, eng, L + i0, R + i0, m);
    }
  }
  /* PAD: the ensemble, three swaying delays */
  if (eng == E_PAD || eng == E_STRINGS) {
    float depth = eng == E_PAD ? p[PD_ENS] : p[XS_ENS], rate = eng == E_PAD ? 0.2f + p[PD_ENSR] * 5.0f : 0.6f + p[XS_ENS] * 0.5f;
    for (int i = 0; i < n; i++) {
      float x = (L[i] + R[i]) * 0.5f;
      s->ens_buf[0][s->ens_w] = x;
      s->ens_ph += rate * ISR; if (s->ens_ph >= 1) s->ens_ph -= 1;
      float o[3];
      for (int k = 0; k < 3; k++) {
        float mod = vd_sin(s->ens_ph + (float)k / 3.0f) * 0.7f + vd_sin(s->ens_ph * 7.3f + (float)k * 0.21f) * 0.3f;
        float d = (0.007f + depth * 0.006f * (1.0f + mod)) * SR;
        float rp = (float)s->ens_w - d; while (rp < 0) rp += 4096;
        int a = (int)rp; float fm = rp - (float)a; int b = (a + 1) & 4095; a &= 4095;
        o[k] = s->ens_buf[0][a] + (s->ens_buf[0][b] - s->ens_buf[0][a]) * fm;
      }
      s->ens_w = (s->ens_w + 1) & 4095;
      float wet = 0.4f + depth * 0.6f;
      L[i] = x * (1 - wet) + (o[0] + o[1] * 0.6f) * wet;
      R[i] = x * (1 - wet) + (o[2] + o[1] * 0.6f) * wet;
    }
  }
  ENSPH[t] = s->ens_ph;
  PREF[t] = pre_pk[t]; pre_pk[t] *= 1.0f - (float)n * ISR * 0.7f;      /* it falls slowly: a decay shows as a decay */
  /* the picture: where the grains are */
  if (eng == E_GRAIN) {
    int k = 0, len = GLEN[t] > 0 ? GLEN[t] : 1;
    for (int vi = 0; vi < NV && k < GVN; vi++) { voice *v = &s->v[vi]; if (!v->on) continue;
      for (int g = 0; g < NGR && k < GVN; g++) if (v->g[g].on) { GVIS[t][k] = (v->g[g].pos + v->g[g].age * v->g[g].rate * (v->g[g].rev ? -1.0f : 1.0f)) / (float)len; GVAMP[t][k] = hannf(v->g[g].age / v->g[g].len); k++; } }
    for (; k < GVN; k++) GVIS[t][k] = -1;
  }
  float pk = 0; int bad = 0;
  for (int i = 0; i < n; i++) { float a = vd_absf(L[i]) + vd_absf(R[i]); if (!(a < 1.0e4f)) bad = 1; else if (a > pk) pk = a; }
  if (bad) {                     /* a voice ran away (a filter pushed past what it can hold): silence the block, start clean */
    for (int i = 0; i < n; i++) L[i] = R[i] = 0;
    for (int i = 0; i < NV; i++) { s->v[i] = (voice){ 0 }; }
    for (int k = 0; k < 2; k++) for (int i = 0; i < 4096; i++) s->ens_buf[k][i] = 0;
    s->nstack = 0; pk = 0; s->follow = 0;
  }
  s->follow = pk * 0.5f > s->follow ? pk * 0.5f : s->follow * 0.97f;
}

void synth_modwheel(int t, float v) { TS[t].modw = v; }

/* ---- grain sources: made in the control flow ------------------------------------------------------------------- */
void grain_texture(int t, int kind)
{
  /* every built-in source is tuned to C3 (MIDI 48): a key plays its own note. CHOIR sings "ah" on the note, its fifth
     and octave, the vowel slowly going to "oh" and back; BELLS strike the note in three octaves; WIND whistles on the
     note's first harmonics */
  int len = (int)(SR * 5.5f); if (len > GMAX) len = GMAX;
  float *b = GSRC[t];
  uint32_t sd = 0x9E3779B9u ^ (uint32_t)t;
  const float F0 = 130.8128f;
  float ph[9] = { 0 }, bph[5][5] = { { 0 } }, benv[5] = { 0 }; int bo[5] = { 0 };
  vd_svf fs[3] = { { 0, 0 } }; vd_svf_c fc[3]; float lp = 0;
  static const float CN[9] = { 0, 0.06f, -0.06f, 7.0f, 7.05f, 6.95f, 12.0f, 12.07f, 11.93f };   /* the note, fifth, octave, three each */
  static const float BP[5] = { 1.0f, 2.0f, 3.0f, 4.07f, 5.43f }, BA[5] = { 1.0f, 0.55f, 0.35f, 0.25f, 0.15f };
  for (int i = 0; i < len; i++) {
    float x = (float)i / (float)len, o = 0;
    sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5;
    float nz = (float)(int32_t)sd * (1.0f / 2147483648.0f);
    if (kind == 0) {
      if ((i & 63) == 0) { float v = 0.5f + 0.5f * vd_sin(x * 1.5f);            /* ah (700, 1150) .. oh (450, 800) */
        vd_svf_set(&fc[0], 700.0f - 250.0f * v, 6.0f, SR); vd_svf_set(&fc[1], 1150.0f - 350.0f * v, 8.0f, SR); vd_svf_set(&fc[2], 2600.0f, 10.0f, SR); }
      float sw = 0; for (int k = 0; k < 9; k++) { float f = F0 * vd_exp2(CN[k] / 12.0f) * (1.0f + 0.004f * vd_sin(x * (2.0f + (float)k * 0.7f) + (float)k)); ph[k] += f / SR; ph[k] -= (float)(int)ph[k];
        sw += (2 * ph[k] - 1) * (k < 3 ? 0.16f : k < 6 ? 0.1f : 0.08f); }
      sw += nz * 0.02f;                                                         /* breath */
      float f1 = vd_svf_tick(&fs[0], &fc[0], sw).bp, f2 = vd_svf_tick(&fs[1], &fc[1], sw).bp, f3 = vd_svf_tick(&fs[2], &fc[2], sw).bp;
      o = (f1 * 1.0f + f2 * 0.7f + f3 * 0.25f) * 1.6f;
    } else if (kind == 1) {
      int per = (int)(SR * 0.55f);
      if (i % per == 0) { int k = (i / per) % 5; static const int OC[5] = { 0, 12, 0, 24, 12 }; bo[k] = OC[k]; benv[k] = 1; for (int q = 0; q < 5; q++) bph[k][q] = 0; }
      for (int k = 0; k < 5; k++) if (benv[k] > 0.0005f) { float f = F0 * vd_exp2((float)bo[k] / 12.0f);
          for (int q = 0; q < 5; q++) { bph[k][q] += f * BP[q] / SR; bph[k][q] -= (float)(int)bph[k][q]; o += vd_sin(bph[k][q]) * BA[q] * benv[k] * (q ? benv[k] : 1.0f) * 0.3f; }
          benv[k] *= 0.99996f; }
    } else {
      if ((i & 63) == 0) for (int q = 0; q < 3; q++) vd_svf_set(&fc[q], F0 * (float)(q + 1) * 2.0f, 40.0f, SR);
      float sw = (0.5f + 0.5f * vd_sin(x * 2.3f)) * (0.6f + 0.4f * vd_sin(x * 7.1f + 1.0f));
      for (int q = 0; q < 3; q++) o += vd_svf_tick(&fs[q], &fc[q], nz).bp * (q == 0 ? 1.0f : q == 1 ? 0.6f : 0.35f) * (0.4f + 0.6f * sw);
      lp += (nz - lp) * 0.04f; o = o * 2.2f + lp * 0.25f * sw;
    }
    float fade = clampf(x * 40.0f, 0, 1) * clampf((1 - x) * 40.0f, 0, 1);
    b[i] = clampf(o, -1, 1) * fade;
  }
  /* to a steady level: the same loudness for every source (rms 0.22), the odd peak rounded off */
  double e = 0; for (int i = 0; i < len; i++) e += (double)b[i] * (double)b[i];
  float g = 0.22f / vd_sqrt((float)(e / (double)len) + 1e-9f);
  for (int i = 0; i < len; i++) { float y = b[i] * g; b[i] = y / (1.0f + 0.25f * (y < 0 ? -y : y)); }
  GLEN[t] = len; GKIND[t] = kind;
}
