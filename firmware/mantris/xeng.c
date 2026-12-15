/* MANTRIS - the eight unusual engines. Each runs inside a synth voice: start (a note), control (every 16 samples),
   run (every sample). Audio flow, per track only: the track's own random numbers (trand), never shared state.
   SWARM   a cloud of partials spawned by an emitter, drawn toward the note's harmonics or chord and pushed by chaos
   ORBIT   planets circle the note; each pass of the top rings its own note of the scale: a polyrhythm in time
   RAIN    drops emitted onto a surface (water, leaf, tin, glass, wood), free or on the grid, their pitch in the scale
   INSECT  a crowd of crickets, cicadas, katydids, bees, mosquitoes or frogs, chirping in time
   BOW     a bowed string (friction against a waveguide) with a body
   BLOW    a blown pipe (a jet into a bore): flute, pan pipe, ocarina, whistle
   CHAOS   the loops of a strange attractor (Lorenz, Rossler, Thomas) as the wave, passing one into the next in time
   BYTE    eight one-line formulas of integer bits, played as notes
   MIT License. */
#include "xeng.h"
#include "synth.h"
#include "seq.h"

const char *const SWT_NAMES[NSWT] = { "HARMONICS", "ODD", "OCTAVES", "FIFTHS", "CHORD", "CLUSTER", "BELL" };
const char *const ORAT_NAMES[NORAT] = { "1 2 3 4", "2 3 4 6", "3 4 5 7", "PRIMES", "4 5 6 9", "GOLDEN" };
const char *const ODEG_NAMES[NODEG] = { "UNISON", "STEPS", "THIRDS", "FIFTHS", "CHORD", "FALLING" };
const char *const SURF_NAMES[NSURF] = { "WATER", "LEAF", "TIN ROOF", "GLASS", "WOOD" };
const char *const RSYNC_NAMES[NRSYNC] = { "FREE", "1/8", "1/16", "1/32" };
const char *const SPEC_NAMES[NSPEC] = { "CRICKET", "CICADA", "KATYDID", "BEE", "MOSQUITO", "FROG" };
const char *const BODY_NAMES[NBODY] = { "STRING", "WOOD", "GLASS", "METAL" };
const char *const BORE_NAMES[NBORE] = { "FLUTE", "PAN PIPE", "OCARINA", "WHISTLE 8VA" };
const char *const CSYS_NAMES[NCSYS] = { "LORENZ", "ROSSLER", "THOMAS" };
const char *const CMOVE_NAMES[NCMOVE] = { "STILL", "2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16" };
const char *const BYTE_NAMES[NBYTE] = { "STAIRS", "CHIRPS", "MACHINE", "ARCADE", "SIERPINSKI", "BELLS", "TRAIN", "STATIC" };

volatile float XVIS[NT][XN][3];
static float SR = 48000.0f, ISR = 1.0f / 48000.0f;
#define CR 16

static inline float urand(int t) { return (float)(trand(t) >> 8) * (1.0f / 16777216.0f); }
static inline float frand(int t) { return urand(t) * 2.0f - 1.0f; }
static inline float frac1(float x) { return x - (float)(int)x; }
static inline double fracd(double x) { return x - (double)(long)x; }

static float CH_INC[NT]; volatile float CHPOS[NT];
static const float CMOVE_B[NCMOVE] = { 0, 0.125f, 0.25f, 0.5f, 1, 2, 4 };        /* loops a beat */
static void chaos_make(void); static void chaos_read(int sy, int mip, float c, float pos, float ph, float *o);
void xeng_init(float sr) { xeng2_init(sr); chaos_make(); SR = sr; ISR = 1.0f / sr; for (int t = 0; t < NT; t++) for (int i = 0; i < XN; i++) XVIS[t][i][2] = -1; }

void xeng_defaults(int e, float *p)
{
  for (int i = 0; i < 20; i++) p[i] = 0;
  switch (e) {
  case E_SWARM: p[XW_COUNT] = 0.5f; p[XW_CHAOS] = 0.3f; p[XW_PULL] = 0.5f; p[XW_SPREAD] = 0.5f; p[XW_SHAPE] = 0.2f; p[XW_EMIT] = 0.5f;
    p[XW_LIFE] = 0.5f; p[XW_TARGET] = 0; p[XW_WIDTH] = 0.7f; break;
  case E_ORBIT: p[XR_PLANETS] = 0.5f; p[XR_CYCLE] = 0.25f; p[XR_RATIOS] = 0; p[XR_DEGREES] = choice_v(4, NODEG); p[XR_TIMBRE] = 0.4f;
    p[XR_DECAY] = 0.35f; p[XR_ECC] = 0.3f; p[XR_DRIFT] = 0; p[XR_WIDTH] = 0.7f; break;
  case E_RAIN: p[XN_SURF] = 0; p[XN_DENS] = 0.45f; p[XN_SIZE] = 0.4f; p[XN_SCAT] = 0.4f; p[XN_WIND] = 0.3f; p[XN_SYNC] = 0;
    p[XN_DECAY] = 0.4f; p[XN_BED] = 0.2f; p[XN_WIDTH] = 0.8f; break;
  case E_INSECT: p[XI_SPEC] = 0; p[XI_RATE] = 0.5f; p[XI_PULSE] = 0.4f; p[XI_BUZZ] = 0.4f; p[XI_CROWD] = 0.4f; p[XI_DIST] = 0.2f;
    p[XI_SYNC] = 1; p[XI_WANDER] = 0.3f; p[XI_WIDTH] = 0.8f; break;
  case E_BOW: p[XB_PRESS] = 0.5f; p[XB_SPEED] = 0.5f; p[XB_POS] = 0.3f; p[XB_BODY] = choice_v(1, NBODY); p[XB_BRIGHT] = 0.5f;
    p[XB_VIB] = 0.3f; p[XB_ATTACK] = 0.3f; p[XB_NOISE] = 0.1f; p[XB_WIDTH] = 0.3f; break;
  case E_BLOW: p[XF_BREATH] = 0.5f; p[XF_NOISE] = 0.3f; p[XF_JET] = 0.35f; p[XF_BORE] = 0; p[XF_VIB] = 0.3f; p[XF_BRIGHT] = 0.5f;
    p[XF_ATTACK] = 0.3f; p[XF_CHIFF] = 0.3f; p[XF_WIDTH] = 0.3f; break;
  case E_CHAOS: p[XC_SYS] = 0; p[XC_CHAOS] = 0.5f; p[XC_TONE] = 0.5f; p[XC_FOLD] = 0.1f; p[XC_SPEED] = 0.5f; p[XC_STEREO] = 0.5f;
    p[XC_INDEX] = 0.2f; p[XC_DRIFT] = choice_v(4, NCMOVE); break;
  case E_BYTE: p[XY_FORM] = 0; p[XY_A] = 0.4f; p[XY_B] = 0.25f; p[XY_C] = 1.0f; p[XY_BITS] = 1.0f; p[XY_OCT] = 0.5f; p[XY_SMOOTH] = 0.3f; break;
  }
}

/* ================================================================================================================ */
/* SWARM                                                                                                            */
/* ================================================================================================================ */
static const float BELL_R[8] = { -1.0f, 0, 0.25f, 0.585f, 1.0f, 1.412f, 1.59f, 2.036f };   /* octaves */
static float swarm_target(int t, int note, int kind)
{
  int r = (int)(trand(t) % 1000u);
  switch (kind) {
  case 0: return vd_log2((float)(1 + r % 12));
  case 1: return vd_log2((float)(1 + 2 * (r % 6)));
  case 2: return (float)(r % 5) - 1.0f;
  case 3: { static const float F[6] = { 0, 0.585f, 1, 1.585f, 2, 2.585f }; return F[r % 6]; }
  case 4: { static const int CH[8] = { 0, 4, 7, 11, 12, 16, 19, 24 }; int n = note + CH[r % 8];
            return (float)(scale_fold((int)SONG.scale, (int)SONG.key, n) - note) / 12.0f; }
  case 5: return frand(t) * 0.09f;
  default: return BELL_R[r % 8];
  }
}
static void swarm_spawn(int t, x_swarm *s, const float *xp, int note)
{
  int n = 4 + (int)(xp[XW_COUNT] * 20.0f);
  for (int k = 0; k < n; k++) {
    if (s->a[k] > 0 || s->age[k] < s->life[k]) continue;
    s->tg[k] = swarm_target(t, note, choice(xp[XW_TARGET], NSWT));
    s->lr[k] = s->tg[k] + frand(t) * xp[XW_SPREAD] * 2.0f;
    s->vel[k] = 0; s->age[k] = 0; s->a[k] = 0.0001f;
    s->life[k] = (0.15f + xp[XW_LIFE] * xp[XW_LIFE] * 8.0f) * (0.6f + 0.8f * urand(t));
    s->pan[k] = frand(t) * xp[XW_WIDTH];
    s->ph[k] = urand(t);
    return;
  }
}

/* ================================================================================================================ */
/* ORBIT                                                                                                            */
/* ================================================================================================================ */
const float O_RAT[NORAT][6] = {
  { 1, 2, 3, 4, 5, 6 }, { 2, 3, 4, 6, 8, 12 }, { 3, 4, 5, 7, 8, 9 }, { 2, 3, 5, 7, 11, 13 }, { 4, 5, 6, 9, 10, 12 },
  { 1, 1.618034f, 2.618034f, 4.236068f, 6.854102f, 11.09017f } };
static const int O_DEG[NODEG][6] = {
  { 0, 12, 0, 24, 12, 0 }, { 0, 2, 4, 5, 7, 9 }, { 0, 3, 7, 10, 14, 17 }, { 0, 7, 14, 19, 24, 31 }, { 0, 4, 7, 12, 16, 19 },
  { 0, -5, -12, -7, -17, -24 } };
const float O_CYC[5] = { 2, 4, 8, 16, 32 };          /* beats per cycle: half a bar .. eight bars */

/* ================================================================================================================ */
/* RAIN                                                                                                             */
/* ================================================================================================================ */
static const float RMODE[5][3] = { { 1, 0, 0 }, { 1, 1.7f, 0 }, { 1, 2.32f, 4.25f }, { 1, 2.76f, 5.40f }, { 1, 2.57f, 4.18f } };
static const float RDEC[5] = { 0.05f, 0.03f, 0.35f, 1.2f, 0.12f };
static void rain_drop(int t, x_rain *s, const float *xp, int note, float vel)
{
  int k = 0; while (k < 12 && s->d[k].on) k++;
  if (k == 12) { float lo = 9; for (int i = 0; i < 12; i++) if (s->d[i].env < lo) { lo = s->d[i].env; k = i; } }
  x_drop *d = &s->d[k];
  int ty = choice(xp[XN_SURF], NSURF);
  int semi = (int)(frand(t) * xp[XN_SCAT] * 24.0f);
  int n2 = scale_fold((int)SONG.scale, (int)SONG.key, note + semi);
  float f = vd_mtof(tuned((float)n2)) * vd_exp2(-xp[XN_SIZE] * 1.5f + (ty == 0 ? 1.0f : 0.0f));
  d->type = ty; d->f = f; d->ph = 0; d->on = 1;
  float dec = RDEC[ty] * (0.4f + xp[XN_DECAY] * 2.2f) * (0.7f + 0.6f * urand(t)) * (0.6f + xp[XN_SIZE]);
  d->dec = vd_coef(dec, SR);
  d->env = vel * (0.5f + 0.5f * urand(t));
  d->pan = frand(t) * xp[XN_WIDTH];
  d->slope = ty == 0 ? (3.0f + 12.0f * urand(t)) * ISR : 0.0f;
  d->ex = ty == 1 ? 0.002f * SR : 1.0f;
  for (int m = 0; m < 3; m++) {
    float fm = f * RMODE[ty][m]; d->g[m] = 0; d->z[m][0] = d->z[m][1] = 0;
    if (RMODE[ty][m] <= 0 || fm > SR * 0.45f || ty == 0) continue;
    float rr = 1.0f - 6.91f / (dec / (1.0f + (float)m * 0.8f) * SR);
    float w = fm * ISR;
    d->c[m][0] = 2.0f * rr * vd_sin(w + 0.25f); d->c[m][1] = -rr * rr;
    d->g[m] = vd_absf(vd_sin(w)) * (m ? 0.5f : 1.0f) * 0.9f;
  }
}

/* ================================================================================================================ */
/* INSECT                                                                                                           */
/* ================================================================================================================ */
static float BSTR[NT];                                       /* BOW: where the bow is: 0..1 one way, 1..2 back */
static const float I_GRID[4] = { 2, 1, 0.5f, 0.25f };       /* beats per chirp, synced */

/* ================================================================================================================ */
/* the calls                                                                                                        */
/* ================================================================================================================ */
void xeng_start(int t, xstate *x, int eng, const float *xp, int note, float vel, float *buf, int fresh)
{
  x->note = note;
  if (!fresh && x->eng == eng) return;          /* a voice that played another engine starts clean */
  x->eng = eng;
  x->gate_s = 0;
  switch (eng) {
  case E_SWARM: { x_swarm *s = &x->u.sw;
    for (int k = 0; k < XN; k++) { s->a[k] = 0; s->age[k] = 1; s->life[k] = 0; s->inc[k] = 0; }
    s->next = 0;
    int burst = 1 + (int)(xp[XW_EMIT] * (4.0f + xp[XW_COUNT] * 20.0f) * 0.5f);
    for (int k = 0; k < burst; k++) swarm_spawn(t, s, xp, note);
    break; }
  case E_ORBIT: { x_orbit *s = &x->u.orb;
    s->beat = VZ.playing ? (double)VZ.tickf / PPQ : 0; s->hits = 0;   /* the planets run on the song's clock: a new note does not send them back */
    int dg = choice(xp[XR_DEGREES], NODEG);
    for (int k = 0; k < 6; k++) {
      s->ang[k] = (float)fracd(s->beat / O_CYC[choice(xp[XR_CYCLE], 5)] * O_RAT[choice(xp[XR_RATIOS], NORAT)][k]); s->ph[k] = 0; s->mph[k] = 0; s->env[k] = 0;
      int n2 = scale_fold((int)SONG.scale, (int)SONG.key, note + O_DEG[dg][k]);
      s->f[k] = vd_mtof(tuned((float)n2));
      s->hv[k] = vel;
    }
    s->env[0] = vel;                                     /* the first planet sounds with the note */
    break; }
  case E_RAIN: { x_rain *s = &x->u.rn;
    s->beat = 0; s->next = 0; s->last = -1; s->wph = urand(t);
    for (int k = 0; k < 12; k++) s->d[k].on = 0;
    rain_drop(t, s, xp, note, vel);
    break; }
  case E_INSECT: { x_insect *s = &x->u.in;
    s->beat = 0; s->lp = 0;
    for (int k = 0; k < 6; k++) { s->ph[k] = urand(t); s->aph[k] = urand(t); s->det[k] = frand(t); s->pan[k] = frand(t);
      s->off[k] = k ? urand(t) * 0.5f : 0.0f; s->z[k][0] = s->z[k][1] = 0; s->wph[k] = urand(t); s->g[k] = 0; }
    break; }
  case E_BOW: case E_BLOW: { x_wave *s = &x->u.wv;
    for (int i = 0; i < 4096; i++) buf[i] = 0;
    if (eng == E_BOW) BSTR[t] = BSTR[t] < 1 ? 1.0f : 0.0f;       /* a new note: the bow turns round */
    s->w = 0; s->lp = 0; s->bowv = 0; s->vph = urand(t); s->bz[0][0] = s->bz[0][1] = s->bz[1][0] = s->bz[1][1] = 0; s->dc[0] = s->dc[1] = 0;
    break; }
  case E_CHAOS: { x_chaos *s = &x->u.ch;
    s->ph = 0; s->dc[0] = s->dc[1] = 0; s->pos = CHPOS[t]; s->oct = vd_exp2((float)(choice(xp[XC_SPEED], 5) - 2));
    s->sm[0] = xp[XC_CHAOS]; s->sm[1] = xp[XC_FOLD]; s->sm[2] = xp[XC_INDEX]; s->sm[3] = xp[XC_STEREO];
    s->sy = s->sy0 = choice(xp[XC_SYS], NCSYS); s->xf = 1;
    break; }
  case E_BYTE: x->u.by.tt = 0; x->u.by.lp = 0; x->u.by.dc = 0; break;
  }
}

void xeng_control(int t, xstate *x, int eng, const float *xp, float hz, int gate, int vis)
{
  if (x->eng != eng) return;
  float dt = (float)CR * ISR;
  float bps = (SEQ.bpm > 20 ? SEQ.bpm : 120.0f) / 60.0f;
  x->gate_s += ((gate ? 1.0f : 0.0f) - x->gate_s) * 0.02f;
  switch (eng) {
  case E_SWARM: { x_swarm *s = &x->u.sw;
    int n = 4 + (int)(xp[XW_COUNT] * 20.0f);
    if (gate) {
      s->next -= dt * (1.0f + xp[XW_EMIT] * xp[XW_EMIT] * 60.0f);
      while (s->next <= 0) { s->next += 1.0f; swarm_spawn(t, s, xp, x->note); }
    }
    float kp = 2.0f + xp[XW_PULL] * xp[XW_PULL] * 300.0f, damp = 2.0f * vd_sqrt(kp) * 0.6f;
    float ch = xp[XW_CHAOS] * xp[XW_CHAOS] * 60.0f;
    for (int k = 0; k < n; k++) {
      if (s->a[k] <= 0) { if (vis) XVIS[t][k][2] = -1; continue; }
      s->vel[k] += (kp * (s->tg[k] - s->lr[k]) - damp * s->vel[k]) * dt + ch * frand(t) * 0.02f;
      s->lr[k] += s->vel[k] * dt;
      s->lr[k] = clampf(s->lr[k], -2.0f, 4.5f);
      s->age[k] += dt;
      float in = clampf(s->age[k] / 0.06f, 0, 1), out = clampf((s->life[k] - s->age[k]) / (s->life[k] * 0.4f + 0.01f), 0, 1);
      if (!gate) out *= 0.0f + 1.0f;   /* the release is the voice's envelope */
      s->a[k] = in * out;
      if (s->age[k] >= s->life[k]) s->a[k] = 0;
      float f = hz * vd_exp2(s->lr[k]);
      s->inc[k] = f < SR * 0.45f ? f * ISR : 0.0f;
      if (vis) { XVIS[t][k][0] = (s->lr[k] + 2.0f) / 6.5f; XVIS[t][k][1] = s->pan[k]; XVIS[t][k][2] = s->a[k]; }
    }
    if (vis) for (int k = n; k < XN; k++) XVIS[t][k][2] = -1;
    break; }
  case E_ORBIT: { x_orbit *s = &x->u.orb;
    int np = 2 + (int)(xp[XR_PLANETS] * 4.0f + 0.5f);
    float cyc = O_CYC[choice(xp[XR_CYCLE], 5)];
    const float *rt = O_RAT[choice(xp[XR_RATIOS], NORAT)];
    double b0 = s->beat; s->beat += (double)(dt * bps);
    for (int k = 0; k < np; k++) {
      float h = rt[k] * (1.0f + xp[XR_DRIFT] * 0.013f * (float)k);
      double a0 = b0 / cyc * h, a1 = s->beat / cyc * h;
      s->ang[k] = (float)fracd(a1);
      if (gate && (long)a1 != (long)a0) {
        float e = 1.0f - xp[XR_ECC] * 0.85f * urand(t);
        s->env[k] = s->hv[0] * e; s->mph[k] = 0; s->hits++;
      }
      if (vis) { XVIS[t][k][0] = s->ang[k]; XVIS[t][k][1] = (float)(k + 1) / (float)np; XVIS[t][k][2] = s->env[k]; }
    }
    if (vis) for (int k = np; k < XN; k++) XVIS[t][k][2] = -1;
    break; }
  case E_RAIN: { x_rain *s = &x->u.rn;
    int sy = choice(xp[XN_SYNC], NRSYNC);
    double b0 = s->beat; s->beat += (double)(dt * bps);
    if (gate) {
      if (sy == 0) {
        float rate = 0.5f + xp[XN_DENS] * xp[XN_DENS] * 40.0f;
        s->next -= dt * rate;
        if (s->next <= 0) { s->next = 0.2f + urand(t) * 1.6f; rain_drop(t, s, xp, x->note, 0.5f + 0.5f * urand(t)); }
      } else {
        static const float G[4] = { 1, 0.5f, 0.25f, 0.125f };
        long c0 = (long)(b0 / G[sy]), c1 = (long)(s->beat / G[sy]);
        if (c1 != c0 && urand(t) < 0.1f + xp[XN_DENS] * 0.9f) rain_drop(t, s, xp, x->note, (c1 & 3) == 0 ? 1.0f : 0.55f + 0.3f * urand(t));
      }
    }
    s->wph += dt * (0.05f + xp[XN_WIND] * 0.4f);
    if (vis) for (int k = 0; k < XN; k++) {
      if (k < 12 && s->d[k].on) { XVIS[t][k][0] = s->d[k].pan; XVIS[t][k][1] = clampf(vd_log2(s->d[k].f / 100.0f) / 6.0f, 0, 1); XVIS[t][k][2] = s->d[k].env; }
      else XVIS[t][k][2] = -1;
    }
    break; }
  case E_INSECT: { x_insect *s = &x->u.in;
    int nc = 1 + (int)(xp[XI_CROWD] * 5.0f + 0.5f);
    if (vis) for (int k = 0; k < XN; k++) {
      if (k < nc) { XVIS[t][k][0] = s->pan[k] * xp[XI_WIDTH]; XVIS[t][k][1] = s->cp[k]; XVIS[t][k][2] = gate ? s->g[k] : 0.0f; }
      else XVIS[t][k][2] = -1;
    }
    break; }
  case E_CHAOS: { x_chaos *s = &x->u.ch;
    int sy = choice(xp[XC_SYS], NCSYS); if (sy != s->sy && s->xf >= 1) { s->sy0 = s->sy; s->sy = sy; s->xf = 0; }
    if (vis) {                                  /* the walk from loop to loop, one for the whole track, on the song's beat */
      float lb = CMOVE_B[choice(xp[XC_DRIFT], NCMOVE)], inc = lb * bps * ISR, pos = CHPOS[t];
      if (VZ.playing && lb > 0) { double q = (double)VZ.tickf / PPQ * (double)lb; float want = (float)(q - (double)CNL * (double)(long)(q / (double)CNL)), d = want - pos;
        d -= (float)(int)d; if (d > 0.5f) d -= 1; if (d < -0.5f) d += 1; inc += d * 0.004f / (float)CR;   /* a new loop lands on the beat */
        if (inc < 0) inc = 0; }
      pos += inc * (float)CR; if (pos >= (float)CNL) pos -= (float)CNL; CHPOS[t] = pos; CH_INC[t] = inc; s->pos = pos; }
    break; }
  case E_BYTE: if (vis) { BYTE_T[t] = (uint32_t)x->u.by.tt; BYTE_R[t] = 8000.0f * hz / 261.6256f * vd_exp2((float)(choice(xp[XY_OCT], 5) - 2)); } /* fall through */
  case E_BOW: case E_BLOW:
    if (vis && eng == E_BOW) { float v = x->u.wv.bowv / (0.03f + xp[XB_SPEED] * 0.25f); BSTR[t] += dt * bps * (0.25f + xp[XB_SPEED]) * v; if (BSTR[t] >= 2) BSTR[t] -= 2; XVIS[t][0][1] = BSTR[t]; }
    if (vis) { XVIS[t][0][0] = eng == E_BYTE ? x->gate_s : eng == E_BOW ? x->u.wv.bowv / (0.03f + xp[XB_SPEED] * 0.25f) : x->u.wv.bowv; XVIS[t][0][2] = 1; for (int k = 1; k < XN; k++) XVIS[t][k][2] = -1; }
    break;
  }
}

/* a read from a delay line of 'mask + 1' samples, 'd' behind 'w' */
static inline float dl_read(const float *b, int mask, int w, float d)
{
  float rp = (float)w - d; while (rp < 0) rp += (float)(mask + 1);
  int i0 = (int)rp; float m = rp - (float)i0; int i1 = (i0 + 1) & mask; i0 &= mask;
  return b[i0] + (b[i1] - b[i0]) * m;
}

/* ================================================================================================================ */
/* CHAOS: an attractor walks its figure loop after loop and no two loops are the same. Sixteen loops of each system are
   drawn once, at the start. One loop is one period of the note, so the pitch always holds; MOVE says how fast the sound
   passes from one loop to the next (on the song's grid), CHAOS how far a loop may be from the calm one. The picture draws
   this very loop: its left-right is the left channel                                                                 */
/* ================================================================================================================ */
#define CTL 256
static float CHT[NCSYS][3][CNL][CTL + 1][2], CHS[NCSYS][CNL][CTL + 1][2];      /* the sound (3 brightnesses), the shape on the screen */
static void chaos_step(int sy, float *v, float h)
{
  float x = v[0], y = v[1], z = v[2], dx, dy, dz;
  if (sy == 0) { dx = 10.0f * (y - x); dy = x * (28.0f - z) - y; dz = x * y - 2.6667f * z; }
  else if (sy == 1) { dx = -y - z; dy = x + 0.2f * y; dz = 0.2f + z * (x - 5.7f); }
  else { dx = vd_sin(y * 0.159155f) - 0.19f * x; dy = vd_sin(z * 0.159155f) - 0.19f * y; dz = vd_sin(x * 0.159155f) - 0.19f * z; }
  v[0] = x + dx * h; v[1] = y + dy * h; v[2] = z + dz * h;
}
static void chaos_make(void)
{
  enum { MAXN = 4096 }; static float P[MAXN][3]; static float W[CTL][2], C[41][2];
  static const float H[3] = { 0.002f, 0.004f, 0.02f };
  for (int sy = 0; sy < NCSYS; sy++) {
    float v[3] = { 1, 1.1f, sy == 0 ? 20.0f : 0.3f }, span = 0, calm = 1e9f; int n = 0, got = 0, best = 0, rec = 0;
    for (int i = 0; i < 30000; i++) chaos_step(sy, v, H[sy]);
    for (int it = 0; it < 3000000 && got < CNL; it++) {
      float px = v[0], py = v[1]; chaos_step(sy, v, H[sy]);
      int cross = sy == 1 ? (py < 0 && v[1] >= 0) : (px < 0 && v[0] >= 0);
      if (cross) {
        if (rec && n > 60) {                          /* a whole loop: how many tops it has says how wild it is */
          int tops = 0; for (int i = 1; i < n - 1; i++) if (P[i][0] > P[i - 1][0] && P[i][0] >= P[i + 1][0]) tops++;
          if (tops <= 6) {
            /* evenly in time onto the table, its ends joined */
            for (int i = 0; i <= CTL; i++) { float u = (float)i / (float)CTL, q = u * (float)(n - 1); int a = (int)q; if (a > n - 2) a = n - 2; float m = q - (float)a, e[3];
              for (int k = 0; k < 3; k++) e[k] = P[a][k] + (P[a + 1][k] - P[a][k]) * m - (P[n - 1][k] - P[0][k]) * (u - 0.5f);
              float sx = sy == 0 ? e[0] / 20.0f : sy == 1 ? e[0] / 12.0f : e[0] / 4.5f, yy = sy == 0 ? (e[2] - 25.0f) / 25.0f : e[1] / (sy == 1 ? 12.0f : 4.5f);
              CHS[sy][got][i][0] = sx; CHS[sy][got][i][1] = yy;
              if (i < CTL) { W[i][0] = sx + (sy == 1 ? e[2] / 24.0f : 0); W[i][1] = sy == 0 ? e[1] / 22.0f + (e[2] - 25.0f) / 60.0f : e[1] / (sy == 1 ? 12.0f : 4.5f); } }
            float pw = 0;
            for (int ch = 0; ch < 2; ch++) {
              for (int h = 1; h <= 40; h++) { float re = 0, im = 0; for (int i = 0; i < CTL; i++) { float a = (float)((h * i) & (CTL - 1)) / (float)CTL; re += W[i][ch] * vd_sin(a + 0.25f); im += W[i][ch] * vd_sin(a); } C[h][0] = re * 2 / CTL; C[h][1] = im * 2 / CTL; }
              pw = 0; for (int h = 1; h <= 40; h++) pw += (C[h][0] * C[h][0] + C[h][1] * C[h][1]) * 0.5f;
              float g = 0.5f / vd_sqrt(pw + 1e-9f);
              for (int mp = 0; mp < 3; mp++) { int top = mp == 0 ? 40 : mp == 1 ? 16 : 6;
                for (int i = 0; i <= CTL; i++) { float o = 0; for (int h = 1; h <= top; h++) { float a = (float)((h * i) & (CTL - 1)) / (float)CTL, w = h > top * 3 / 4 ? (float)(top + 1 - h) / (float)(top / 4 + 1) : 1.0f; o += (C[h][0] * vd_sin(a + 0.25f) + C[h][1] * vd_sin(a)) * w; } CHT[sy][mp][got][i][ch] = o * g; } } }
            float c = (float)tops * 100.0f + (float)n * 0.01f; if (c < calm) { calm = c; best = got; }
            got++; } }
        n = 0; rec = 1; }
      if (n < MAXN) { P[n][0] = v[0]; P[n][1] = v[1]; P[n][2] = v[2]; n++; } else { rec = 0; n = 0; }
    }
    { float m[2] = { 0.01f, 0.01f }, lo[2] = { 9, 9 }, hi[2] = { -9, -9 }; for (int g = 0; g < got; g++) for (int i = 0; i <= CTL; i++) for (int k = 0; k < 2; k++) { float q = CHS[sy][g][i][k]; if (q < lo[k]) lo[k] = q; if (q > hi[k]) hi[k] = q; }
      for (int k = 0; k < 2; k++) { m[k] = (hi[k] - lo[k]) * 0.5f; if (m[k] < 0.01f) m[k] = 0.01f; }
      for (int g = 0; g < got; g++) for (int i = 0; i <= CTL; i++) for (int k = 0; k < 2; k++) CHS[sy][g][i][k] = (CHS[sy][g][i][k] - (lo[k] + hi[k]) * 0.5f) / m[k]; }       /* for the screen: the whole figure fills -1..1 */
    /* the calmest one first */
    if (best) { for (int i = 0; i <= CTL; i++) for (int k = 0; k < 2; k++) { float q = CHS[sy][0][i][k]; CHS[sy][0][i][k] = CHS[sy][best][i][k]; CHS[sy][best][i][k] = q;
      for (int mp = 0; mp < 3; mp++) { q = CHT[sy][mp][0][i][k]; CHT[sy][mp][0][i][k] = CHT[sy][mp][best][i][k]; CHT[sy][mp][best][i][k] = q; } } }
    (void)span;
  }
}
static inline void loop_mix(float c, float pos, int *a, int *b, float *w0, float *wa, float *wb)
{
  int i = (int)pos; if (i < 0 || i >= CNL) i = 0; float m = pos - (float)i; m = m * m * (3 - 2 * m);
  *a = i; *b = i + 1 < CNL ? i + 1 : 0; *w0 = 1 - c; *wa = c * (1 - m); *wb = c * m;
}
static inline void chaos_read(int sy, int mip, float c, float pos, float ph, float *o)
{
  int a, b; float w0, wa, wb; loop_mix(c, pos, &a, &b, &w0, &wa, &wb);
  float q = ph * (float)CTL; int i = (int)q; if (i >= CTL) i = CTL - 1; float m = q - (float)i; const float (*T)[CTL + 1][2] = CHT[sy][mip];
  for (int k = 0; k < 2; k++) { float u = T[0][i][k] * w0 + T[a][i][k] * wa + T[b][i][k] * wb, v = T[0][i + 1][k] * w0 + T[a][i + 1][k] * wa + T[b][i + 1][k] * wb; o[k] = u + (v - u) * m; }
}
void chaos_shape(int sy, float c, float pos, float ph, float *x, float *y)
{
  int a, b; float w0, wa, wb; loop_mix(c, pos, &a, &b, &w0, &wa, &wb); int i = (int)(ph * (float)CTL); if (i < 0) i = 0; if (i > CTL) i = CTL;
  *x = CHS[sy][0][i][0] * w0 + CHS[sy][a][i][0] * wa + CHS[sy][b][i][0] * wb; *y = CHS[sy][0][i][1] * w0 + CHS[sy][a][i][1] * wa + CHS[sy][b][i][1] * wb;
}
volatile uint32_t BYTE_T[NT]; volatile float BYTE_R[NT];

uint32_t byte_formula(int f, uint32_t t, uint32_t a, uint32_t b, uint32_t c)
{
  switch (f) {
  case 0: return t * (((t >> (a + 6)) | (t >> (b + 4))) & (c * 4 + 3) & (t >> 4));
  case 1: return ((t * (a + 1)) & (t >> (b + 3))) | ((t * (c + 1)) & (t >> 7));
  case 2: return t * ((t >> (a + 5)) & (t >> (b + 4)) & (c * 8 + 3) & (t >> 3));
  case 3: return (t * ((t >> (a / 2 + 3)) | (t >> (b / 2 + 6)))) >> ((t >> 14) & 3);
  case 4: return ((t & (t >> (a / 2 + 5))) * (c / 4 + 1)) ^ (t >> (b / 2 + 2));
  case 5: return (t * ((t >> (a / 2 + 9)) % (c / 3 + 3) + 1)) ^ (t >> (b / 2 + 3));
  case 6: return (t * (((t >> (a + 7)) | (t >> (b + 7))) & (c + 8) & (t >> 8))) + (t >> 5);
  default: return (((t * t) >> (a + 8)) ^ (t >> (b + 3))) * (c + 1);
  }
}

void xeng_run(int t, xstate *x, int eng, const float *xp, float hz, int gate, float *buf, float *l, float *r)
{
  float L = 0, R = 0;
  if (x->eng != eng) { *l = *r = 0; return; }   /* the track changed engine under a sounding voice: its state is not ours */
  switch (eng) {
  case E_SWARM: { x_swarm *s = &x->u.sw;
    int n = 4 + (int)(xp[XW_COUNT] * 20.0f); float sh = xp[XW_SHAPE] * 0.5f;
    for (int k = 0; k < n; k++) {
      float a = s->a[k]; if (a <= 0 || s->inc[k] <= 0) continue;
      float ph = s->ph[k];
      float o = vd_sin(ph); if (sh > 0.01f) o += sh * vd_sin(ph * 2.0f + 0.1f) + sh * 0.6f * vd_sin(ph * 3.0f);
      ph += s->inc[k]; if (ph >= 1) ph -= 1; s->ph[k] = ph;
      o *= a; L += o * (1.0f - s->pan[k]); R += o * (1.0f + s->pan[k]);
    }
    float g = 0.32f / vd_sqrt((float)n); L *= g; R *= g;
    break; }
  case E_ORBIT: { x_orbit *s = &x->u.orb;
    int np = 2 + (int)(xp[XR_PLANETS] * 4.0f + 0.5f);
    float dec = 1.0f - 1.0f / (SR * (0.04f + xp[XR_DECAY] * xp[XR_DECAY] * 3.0f));
    float idx = xp[XR_TIMBRE] * 0.6f, mr = 1.0f + (float)(int)(xp[XR_TIMBRE] * 3.0f) * 1.27f;
    for (int k = 0; k < np; k++) {
      float e = s->env[k]; if (e < 0.0003f) continue;
      float m = vd_sin(s->mph[k]) * idx * e;
      float ph = s->ph[k] + m; ph -= (float)(int)ph; if (ph < 0) ph += 1;
      float o = vd_sin(ph) * e;
      s->ph[k] += s->f[k] * ISR; if (s->ph[k] >= 1) s->ph[k] -= 1;
      s->mph[k] += s->f[k] * mr * ISR; if (s->mph[k] >= 1) s->mph[k] -= 1;
      s->env[k] = e * dec;
      float pn = np > 1 ? ((float)k / (float)(np - 1) * 2.0f - 1.0f) * xp[XR_WIDTH] : 0.0f;
      L += o * (1.0f - pn); R += o * (1.0f + pn);
    }
    L *= 0.45f; R *= 0.45f;
    break; }
  case E_RAIN: { x_rain *s = &x->u.rn;
    for (int k = 0; k < 12; k++) {
      x_drop *d = &s->d[k]; if (!d->on) continue;
      float o = 0;
      if (d->type == 0) {
        o = vd_sin(d->ph) * d->env;
        d->ph += d->f * ISR; if (d->ph >= 1) d->ph -= 1;
        d->f *= 1.0f + d->slope;
      } else {
        float ex = 0;
        if (d->ex > 0) { ex = d->type == 1 ? frand(t) * 0.6f : (d->ex >= 1.0f ? 1.0f : 0.0f); d->ex -= 1; if (d->type != 1) d->ex = 0; }
        for (int m = 0; m < 3; m++) {
          if (d->g[m] <= 0) continue;
          float y = ex * d->g[m] + d->c[m][0] * d->z[m][0] + d->c[m][1] * d->z[m][1];
          d->z[m][1] = d->z[m][0]; d->z[m][0] = flushf(y); o += y;
        }
        o *= d->env * (d->type == 1 ? 0.5f : 1.0f);
      }
      d->env *= d->dec;
      if (d->env < 0.0005f) d->on = 0;
      L += o * (1.0f - d->pan); R += o * (1.0f + d->pan);
    }
    if (xp[XN_BED] > 0.01f) {
      float nz = frand(t);
      s->bed += (nz - s->bed) * 0.25f; s->bed2 += (s->bed - s->bed2) * 0.02f;
      float w = 0.6f + 0.4f * vd_sin(s->wph) * xp[XN_WIND];
      float b = (s->bed - s->bed2) * xp[XN_BED] * 0.35f * w * x->gate_s;
      float pw = vd_sin(s->wph * 0.7f + 0.3f) * xp[XN_WIND] * xp[XN_WIDTH];
      L += b * (1.0f - pw); R += b * (1.0f + pw);
    }
    L *= 1.1f; R *= 1.1f;
    break; }
  case E_INSECT: { x_insect *s = &x->u.in;
    int sp = choice(xp[XI_SPEC], NSPEC), nc = 1 + (int)(xp[XI_CROWD] * 5.0f + 0.5f);
    int sync = xp[XI_SYNC] > 0.5f;
    float bps = (SEQ.bpm > 20 ? SEQ.bpm : 120.0f) / 60.0f;
    s->beat += (double)(bps * ISR);
    int np = 1 + (int)(xp[XI_PULSE] * 7.0f);
    float cpb = sync ? 1.0f / I_GRID[choice(xp[XI_RATE], 4)] : (0.3f + xp[XI_RATE] * xp[XI_RATE] * 6.0f) / bps;   /* chirps per beat */
    float buzz = 40.0f + xp[XI_BUZZ] * xp[XI_BUZZ] * 400.0f;
    vd_svf_c bp; float fq = clampf(hz * (sp == 1 ? 2.0f : sp == 2 ? 3.0f : 1.0f), 60.0f, SR * 0.42f);
    vd_svf_set(&bp, fq, sp == 1 ? 9.0f : 3.0f, SR);
    for (int k = 0; k < nc; k++) {
      float cp = (float)fracd(s->beat * (double)cpb * (1.0 + (double)s->det[k] * 0.02 * (double)xp[XI_WANDER]) + (double)s->off[k]);
      float g = 0; s->cp[k] = cp;
      float det = 1.0f + s->det[k] * 0.015f * (0.3f + xp[XI_WANDER]);
      switch (sp) {
      case 0: case 2: case 5: {                          /* pulses inside the first part of each chirp */
        float win = sp == 5 ? 0.35f : 0.6f;
        if (cp < win) { float q = cp / win * (float)(sp == 2 ? 3 : np); float fq2 = frac1(q); g = fq2 < 0.55f ? vd_sin(fq2 / 0.55f * 0.5f) : 0.0f; g *= g; }
        break; }
      case 1: g = hannf(cp) * (0.6f + 0.4f * vd_sin(s->aph[k])); break;
      case 3: g = 0.7f + 0.3f * vd_sin(s->wph[k]); break;
      default: g = 0.6f + 0.4f * vd_sin(s->wph[k] * 0.5f); break;
      }
      if (!gate) g = 0;
      s->g[k] += (g - s->g[k]) * 0.05f;
      float gg = s->g[k];
      if (gg < 0.0005f) { s->aph[k] += buzz * ISR; s->aph[k] -= (float)(int)s->aph[k]; continue; }
      float o;
      float f = hz * det;
      switch (sp) {
      case 0: o = vd_sin(s->ph[k]); s->ph[k] += f * ISR; break;
      case 1: case 2: { vd_svf ss = { s->z[k][0], s->z[k][1] }; o = vd_svf_tick(&ss, &bp, frand(t)).bp * 2.0f; s->z[k][0] = flushf(ss.ic1); s->z[k][1] = flushf(ss.ic2);
                o *= sp == 1 ? 0.55f + 0.45f * vd_sin(s->aph[k]) : 1.0f; break; }
      case 3: { float sw = 1.0f + 0.04f * vd_sin(s->wph[k] * 3.0f); o = (2.0f * s->ph[k] - 1.0f) * (0.6f + 0.4f * vd_sin(s->aph[k])); s->ph[k] += f * 0.5f * sw * ISR; o *= 0.5f; break; }
      case 4: { float vb = 1.0f + 0.03f * vd_sin(s->aph[k] * 0.04f + s->wph[k]); o = (2.0f * s->ph[k] - 1.0f) * 0.35f; s->ph[k] += f * 2.0f * vb * ISR; break; }
      default: { float pr = frac1(s->aph[k] * 0.2f); o = vd_sin(s->ph[k]) * (1.0f - pr) * (1.0f - pr); s->ph[k] += f * 0.5f * ISR; break; }
      }
      if (s->ph[k] >= 1) s->ph[k] -= (float)(int)s->ph[k];
      s->aph[k] += buzz * ISR; s->aph[k] -= (float)(int)s->aph[k];
      s->wph[k] += (0.2f + xp[XI_WANDER] * 2.0f) * ISR; if (s->wph[k] >= 1) s->wph[k] -= 1;
      float pn = s->pan[k] * xp[XI_WIDTH];
      if (sp == 4) pn = vd_sin(s->wph[k]) * xp[XI_WIDTH];
      o *= gg;
      L += o * (1.0f - pn); R += o * (1.0f + pn);
    }
    float dist = xp[XI_DIST];
    float c = 1.0f - dist * 0.93f;
    s->lp += ((L + R) * 0.5f - s->lp) * c;
    float wet = dist;
    L = (L * (1 - wet) + s->lp * wet) * (0.8f - dist * 0.4f) / vd_sqrt((float)nc);
    R = (R * (1 - wet) + s->lp * wet) * (0.8f - dist * 0.4f) / vd_sqrt((float)nc);
    break; }
  case E_BOW: { x_wave *s = &x->u.wv;
    /* two delay lines in the voice's string buffer: the neck (0..2047) and the bridge (2048..4095) */
    s->vph += 5.3f * ISR; if (s->vph >= 1) s->vph -= 1;
    float N = clampf(SR / hz * (1.0f + xp[XB_VIB] * 0.006f * vd_sin(s->vph)) - 1.5f, 8.0f, 3900.0f);
    float beta = 0.04f + xp[XB_POS] * 0.3f;
    float nb = clampf(N * beta, 2.0f, 2040.0f), nn = clampf(N * (1.0f - beta), 2.0f, 2040.0f);
    float *neck = buf, *bridge = buf + 2048;
    float bo = dl_read(bridge, 2047, s->w, nb), no = dl_read(neck, 2047, s->w, nn);
    float k = 0.2f + xp[XB_BRIGHT] * 0.75f;
    s->lp += (bo - s->lp) * k;
    float brf = -s->lp * 0.985f, nrf = -no * 0.997f;
    float sv = brf + nrf;
    float att = 0.0004f + (1.0f - xp[XB_ATTACK]) * 0.004f;
    s->bowv += ((gate ? (0.03f + xp[XB_SPEED] * 0.25f) : 0.0f) - s->bowv) * att;
    float vd = s->bowv - sv + frand(t) * xp[XB_NOISE] * 0.01f;
    float sl = 5.0f - 4.0f * xp[XB_PRESS];
    float bt = vd_absf(vd * sl + 0.001f) + 0.75f; bt = 1.0f / (bt * bt * bt * bt); bt = clampf(bt, 0.01f, 0.98f);
    float nv = vd * bt * clampf(s->bowv * 12.0f, 0, 1);   /* no bow, no grip: the string rings out */
    neck[s->w] = flushf(brf + nv); bridge[s->w] = flushf(nrf + nv);
    s->w = (s->w + 1) & 2047;
    float o = bo * 0.9f;
    int body = choice(xp[XB_BODY], NBODY);
    if (body) {                                          /* two body modes, each normalised to unity at its peak */
      static const float BF[4][2] = { { 0, 0 }, { 280, 1150 }, { 1900, 4300 }, { 700, 2600 } };
      float in = o, add = 0;
      for (int b = 0; b < 2; b++) { float w = BF[body][b] * ISR; float rr = body == 2 ? 0.9993f : 0.996f;
        float y = in * (1.0f - rr) * 2.0f * vd_sin(w) + 2.0f * rr * vd_sin(w + 0.25f) * s->bz[b][0] - rr * rr * s->bz[b][1];
        s->bz[b][1] = s->bz[b][0]; s->bz[b][0] = flushf(y); add += y; }
      o = in * 0.6f + add * (body == 2 ? 0.8f : 1.2f);
    }
    s->dc[0] += (o - s->dc[0]) * 0.002f; o -= s->dc[0];
    L = R = o;
    break; }
  case E_BLOW: { x_wave *s = &x->u.wv;
    int bore = choice(xp[XF_BORE], NBORE);
    s->vph += 4.8f * ISR; if (s->vph >= 1) s->vph -= 1;
    float k = (0.25f + xp[XF_BRIGHT] * 0.65f) * (bore == 1 ? 0.8f : 1.0f);
    float fix = 0.3f - 0.4f * xp[XF_JET] + (hz < 250.0f ? vd_log2(250.0f / hz) * 0.6f : 0.0f);   /* measured: the jet pulls sharp */
    float N = clampf(SR / hz * 1.5f * (bore == 3 ? 0.5f : 1.0f) * vd_exp2(fix / 12.0f) - 1.0f - (1.0f - k) / k, 6.0f, 2040.0f);   /* the jet overblows a fifth up (as in the STK flute) */
    float jr = 0.31f + xp[XF_JET] * 0.05f;                 /* only the window where the jet speaks on the note */
    float J = clampf(N * jr, 2.0f, 1000.0f);
    float *bore_b = buf, *jet = buf + 3072;
    float att = 0.0005f + (1.0f - xp[XF_ATTACK]) * 0.006f;
    s->bowv += ((gate ? 1.0f : 0.0f) - s->bowv) * att;
    float chiff = xp[XF_CHIFF] * clampf(1.0f - x->gate_s * 3.0f, 0, 1) * (gate ? 1.0f : 0.0f);
    float breath = s->bowv * (0.85f + xp[XF_BREATH] * 0.35f) * (1.0f + frand(t) * (xp[XF_NOISE] * (bore == 1 ? 0.6f : 0.25f) + chiff * 0.8f)) + vd_sin(s->vph) * xp[XF_VIB] * 0.04f * s->bowv;
    float bo = dl_read(bore_b, 2047, s->w, N > 2040 ? 2040 : N);
    s->lp += (bo - s->lp) * k;
    float temp = -s->lp * 0.97f;
    s->dc[1] += (temp - s->dc[1]) * 0.0015f; temp -= s->dc[1];   /* the bore keeps no DC: the jet would stick */
    float pd = breath - 0.5f * temp;
    jet[s->w & 1023] = flushf(pd);
    float jo = dl_read(jet, 1023, s->w & 1023, J);
    float jt = jo * (jo * jo - 1.0f); jt = clampf(jt, -1, 1);
    bore_b[s->w & 2047] = flushf(jt + 0.5f * temp);
    s->w = (s->w + 1) & 2047;
    float o = bo * 0.45f;
    if (bore == 2) { s->bz[0][0] += (o - s->bz[0][0]) * 0.18f; s->bz[0][1] += (s->bz[0][0] - s->bz[0][1]) * 0.18f; o = s->bz[0][1] * 1.3f; }   /* the ocarina: round, no edge */
    s->dc[0] += (o - s->dc[0]) * 0.002f; o -= s->dc[0];
    L = R = o;
    break; }
  case E_CHAOS: { x_chaos *s = &x->u.ch;
    float g = x->gate_s < -1 ? 0 : 0.0015f;                    /* every knob glides: nothing here moves by a jump */
    s->sm[0] += (xp[XC_CHAOS] - s->sm[0]) * g; s->sm[1] += (xp[XC_FOLD] - s->sm[1]) * g; s->sm[2] += (xp[XC_INDEX] - s->sm[2]) * g; s->sm[3] += (xp[XC_STEREO] - s->sm[3]) * g;
    s->oct += (vd_exp2((float)(choice(xp[XC_SPEED], 5) - 2)) - s->oct) * 0.002f;
    float f = hz * s->oct, inc = f * ISR; if (inc > 0.4f) inc = 0.4f;
    s->ph += inc; if (s->ph >= 1) s->ph -= 1;
    s->pos += CH_INC[t]; if (s->pos >= (float)CNL) s->pos -= (float)CNL;
    int mip = f < 420.0f ? 0 : f < 1100.0f ? 1 : 2;
    float ph = s->ph + s->sm[2] * 0.14f * vd_sin(s->ph); ph -= (float)(int)ph; if (ph < 0) ph += 1;      /* BEND: the turn runs faster on one side */
    float o[2]; chaos_read(s->sy, mip, s->sm[0], s->pos, ph, o);
    if (s->xf < 1) { float q[2]; chaos_read(s->sy0, mip, s->sm[0], s->pos, ph, q); s->xf += ISR * 8.0f; float m = clampf(s->xf, 0, 1); o[0] = q[0] + (o[0] - q[0]) * m; o[1] = q[1] + (o[1] - q[1]) * m; }
    float ol = o[0], orr = o[0] + (o[1] - o[0]) * s->sm[3], fo = s->sm[1];
    if (fo > 0.001f) { float w = clampf(fo * 3.0f, 0, 1), d = 0.25f + fo * 0.9f; ol += (vd_sin(ol * d) * 0.75f - ol) * w; orr += (vd_sin(orr * d) * 0.75f - orr) * w; }
    s->dc[0] += (ol - s->dc[0]) * 0.001f; s->dc[1] += (orr - s->dc[1]) * 0.001f;
    L = (ol - s->dc[0]) * 0.6f; R = (orr - s->dc[1]) * 0.6f;
    break; }
  case E_BYTE: { x_byte *s = &x->u.by;
    int f = choice(xp[XY_FORM], NBYTE);
    uint32_t a = (uint32_t)(xp[XY_A] * 15.0f + 0.5f), b = (uint32_t)(xp[XY_B] * 15.0f + 0.5f), c = (uint32_t)(xp[XY_C] * 15.0f + 0.5f);
    double rate = 8000.0 * (double)hz / 261.6256 * (double)vd_exp2((float)(choice(xp[XY_OCT], 5) - 2));
    s->tt += rate * (double)ISR;
    uint32_t v = byte_formula(f, (uint32_t)s->tt, a, b, c) & 255u;
    int bits = 1 + choice(xp[XY_BITS], 8);
    if (bits < 8) v = (v >> (8 - bits)) << (8 - bits);
    float o = (float)v * (1.0f / 127.5f) - 1.0f;
    float k = 1.0f - xp[XY_SMOOTH] * 0.93f;
    s->lp += (o - s->lp) * k;
    s->dc += (s->lp - s->dc) * 0.001f;
    L = R = (s->lp - s->dc) * 0.5f;
    break; }
  }
  /* every engine about as loud as the others (measured, one note) */
  static const float LV[8] = { 0.75f, 1.6f, 0.42f, 0.85f, 0.55f, 0.45f, 0.5f, 0.75f };
  float g = LV[(eng - E_SWARM) & 7];
  *l = L * g; *r = R * g;
}
