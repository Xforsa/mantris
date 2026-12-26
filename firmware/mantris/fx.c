/* MANTRIS - effects. Three inserts per track (DIST, CRUSH, EQ, CHORUS, PHASER, FLANGER, SHIFT, COMP, DELAY, FREEZE,
   TWIST, GATE, WIDE, PUSH) and the master: delay and space sends, FREEZE (played from the keys), TWIST, GATE, the build
   and the drop, WIDE, PUSH and the limiter. MIT License. */
#include "mantris.h"
#include "fx.h"
#include "seq.h"

const char *const FX_NAMES[FX_COUNT] = { "-", "DIST", "CRUSH", "EQ", "CHORUS", "PHASER", "FLANGER", "FREQ SHIFT", "COMP",
  "DELAY", "FREEZE", "PITCH", "GATE", "WIDTH", "PUNCH", "REVERB", "PUMP", "RESONATE", "FILTER", "BIG HALL",
  "TRANSIENT", "TAPE", "LOSSY", "SPIRAL", "GRIND", "GRAINS", "VOWEL", "TREMOLO", "AMP", "BLUR", "LOOPER", "RUMBLE", "SPRING" };
const float FX_DEF[FX_COUNT][4] = { { 0 }, { 0.3f, 0, 0.7f, 0.6f }, { 0.4f, 0.2f, 1, 0 }, { 0.5f, 0.5f, 0.5f, 0.5f }, { 0.3f, 0.5f, 0.5f, 0.5f },
  { 0.3f, 0.6f, 0.5f, 0.5f }, { 0.2f, 0.6f, 0.5f, 0.6f }, { 0.55f, 0.5f, 0.2f, 0 }, { 0.5f, 0.3f, 0.4f, 1 }, { 0.4f, 0.4f, 0.3f, 0.5f },
  { 0, 0.4f, 0.5f, 1 }, { 0.5f, 1.0f / 6.0f, 0.3f, 0 }, { 0, 0.8f, 0.33f, 0 }, { 0.5f, 0.3f, 0, 0 }, { 0.4f, 0.3f, 0.4f, 0.3f }, { 0.5f, 0.5f, 0.3f, 0.2f }, { 0.8f, 0.4f, 0.5f, 0 },
  { 0.0f, 0.6f, 0.5f, 0.4f }, { 0.5f, 0.5f, 0.4f, 0.0f }, { 0.6f, 0.7f, 0.4f, 0.35f },
  { 0.75f, 0.5f, 0.0f, 1.0f }, { 0.35f, 0.4f, 0.4f, 0.3f }, { 0.5f, 0.3f, 0.3f, 1.0f }, { 0.4f, 0.65f, 0.6f, 0.4f }, { 0.5f, 0.5f, 0.4f, 0.8f },
  { 0.4f, 0.75f, 0.4f, 0.4f }, { 0.3f, 0.4f, 0.5f, 0.8f }, { 0.45f, 0.6f, 0.0f, 0.3f }, { 0.5f, 0.5f, 0.5f, 0.3f }, { 0.5f, 0.5f, 0.4f, 0.5f },
  { 0.0f, 0.67f, 0.5f, 1.0f }, { 0.6f, 0.5f, 0.35f, 0.8f }, { 0.5f, 0.65f, 0.6f, 0.4f } };
const char *const DIST_NAMES[6] = { "WARM", "HARD", "FOLD", "TUBE", "RECTIFY", "SINE" };

static float SR = 48000.0f, ISR = 1.0f / 48000.0f;
double KICK_TICK = -1e9;
float TRK_ENV[NT];                /* each track's level after its inserts, the last block (audio main writes it after the jobs) */          /* the last kick's tick (audio main writes it after the jobs) */
static inline float ring_read(const float *b, int size, float pos)
{
  while (pos < 0) pos += (float)size;
  int i = (int)pos; float f = pos - (float)i;
  i %= size; int j = i + 1; if (j >= size) j = 0;
  return b[i] + (b[j] - b[i]) * f;
}

/* ================================================================================================================ */
/* inserts                                                                                                           */
/* ================================================================================================================ */
#define IBN 48000
#define CBN (1 << 17)                       /* CATCH: up to a bar, one per track */
static float CATL[NT][CBN], CATR[NT][CBN];
static int CATW[NT];
typedef struct {
  uint32_t type;
  float bufL[IBN], bufR[IBN]; int w;
  float s[16];                      /* filter states and phases */
  vd_svf f[6]; vd_svf_c c[6];
  float ph, ph2, env, env2, hold, smp[2];
  int cnt, active, anchor; float gage[2], gpos[2], dive;
} ins_t;
static ins_t INS[NT][NFX];

static inline float dist_curve(int c, float x)
{
  switch (c) {
  case 0: return vd_tanh(x);
  case 1: return clampf(x, -1, 1);
  case 2: { float y = x; for (int i = 0; i < 4; i++) { if (y > 1) y = 2 - y; if (y < -1) y = -2 - y; } return y; }
  case 3: return x >= 0 ? vd_tanh(x) : vd_tanh(x * 0.6f) * 1.2f;
  case 4: return vd_absf(vd_tanh(x)) * 1.4f - 0.5f;
  case 5: return vd_sin(clampf(x, -4, 4) * 0.25f);
  }
  return x;
}

float fx_curve(int c, float x) { return dist_curve(c, x); }      /* the picture draws the same curve */
static void hilbert(float *s, float x, float *re, float *im)   /* two allpass chains, 90 degrees apart */
{
  static const float A[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
  static const float B[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
  float a = x, b = x;
  for (int i = 0; i < 4; i++) {
    float k = A[i] * A[i]; float y = k * (a - s[i * 2 + 1]) + s[i * 2]; s[i * 2] = a; s[i * 2 + 1] = y; a = y;
    float k2 = B[i] * B[i]; float y2 = k2 * (b - s[8 + i * 2 + 1]) + s[8 + i * 2]; s[8 + i * 2] = b; s[8 + i * 2 + 1] = y2; b = y2;
  }
  *re = a; *im = b;
}

static void insert_run(int t, int k, float *L, float *R, int n)
{
  ins_t *z = &INS[t][k];
  const fxslot_t *fs = &SONG.trk[t].fx[k];
  uint32_t type = fs->type;
  if (type != z->type) {                     /* a new effect: start clean */
    for (int i = 0; i < IBN; i++) z->bufL[i] = z->bufR[i] = 0;
    for (int i = 0; i < 16; i++) z->s[i] = 0;
    for (int i = 0; i < 6; i++) z->f[i].ic1 = z->f[i].ic2 = 0;
    z->type = type; z->w = 0; z->ph = z->ph2 = 0; z->env = z->env2 = 0; z->active = 0; z->cnt = -1; z->anchor = 0;
  }
  const float *p = fs->p;
  switch (type) {
  case FX_DIST: {
    int cv = (int)(p[1] * 5.0f + 0.5f); float d = 1.0f + p[0] * p[0] * 30.0f, mix = p[3];
    vd_svf_set(&z->c[0], 400.0f * vd_exp2(p[2] * 5.5f), 0.6f, SR);
    float comp = 1.0f / (cv == 1 || cv == 2 ? 1.0f : vd_tanh(d) + 0.3f);
    for (int i = 0; i < n; i++) {
      float l = dist_curve(cv, L[i] * d) * comp, r = dist_curve(cv, R[i] * d) * comp;
      l = vd_svf_tick(&z->f[0], &z->c[0], l).lp; r = vd_svf_tick(&z->f[1], &z->c[0], r).lp;
      L[i] = lerpf(L[i], l * 0.7f, mix); R[i] = lerpf(R[i], r * 0.7f, mix);
    } break; }
  case FX_CRUSH: {
    float bits = 2.0f + (1.0f - p[0]) * 14.0f, q = vd_exp2(bits - 1.0f), down = 1.0f + p[1] * p[1] * 40.0f, mix = p[2] > 0 ? p[2] : 1.0f;
    for (int i = 0; i < n; i++) {
      z->ph += 1.0f; if (z->ph >= down) { z->ph -= down; z->smp[0] = (float)(int)(L[i] * q) / q; z->smp[1] = (float)(int)(R[i] * q) / q; }
      L[i] = lerpf(L[i], z->smp[0], mix); R[i] = lerpf(R[i], z->smp[1], mix);
    } break; }
  case FX_EQ: {
    float gl = (p[0] - 0.5f) * 4.0f, gm = (p[1] - 0.5f) * 4.0f, gh = (p[2] - 0.5f) * 4.0f;
    vd_svf_set(&z->c[0], 180.0f, 0.7f, SR); vd_svf_set(&z->c[1], 200.0f * vd_exp2(p[3] * 5.5f), 1.2f, SR); vd_svf_set(&z->c[2], 5000.0f, 0.7f, SR);
    for (int i = 0; i < n; i++) {
      float l = L[i], r = R[i];
      l += vd_svf_tick(&z->f[0], &z->c[0], l).lp * gl; r += vd_svf_tick(&z->f[3], &z->c[0], r).lp * gl;
      l += vd_svf_tick(&z->f[1], &z->c[1], l).bp * gm; r += vd_svf_tick(&z->f[4], &z->c[1], r).bp * gm;
      l += vd_svf_tick(&z->f[2], &z->c[2], l).hp * gh; r += vd_svf_tick(&z->f[5], &z->c[2], r).hp * gh;
      L[i] = l; R[i] = r;
    } break; }
  case FX_CHORUS: case FX_FLANGER: {
    int fl = type == FX_FLANGER;
    float rate = 0.05f + p[0] * p[0] * (fl ? 3.0f : 6.0f), depth = p[1], mix = p[2], fb = fl ? (p[3] * 2.0f - 1.0f) * 0.85f : 0.0f;
    float base = fl ? 0.0008f : 0.008f, span = fl ? 0.006f : 0.010f;
    for (int i = 0; i < n; i++) {
      z->ph += rate * ISR; if (z->ph >= 1) z->ph -= 1;
      float dl = (base + span * depth * (0.5f + 0.5f * vd_sin(z->ph))) * SR;
      float dr = (base + span * depth * (0.5f + 0.5f * vd_sin(z->ph + (fl ? 0.25f : 0.5f * (0.5f + p[3]))))) * SR;
      float yl = ring_read(z->bufL, IBN, (float)z->w - dl), yr = ring_read(z->bufR, IBN, (float)z->w - dr);
      z->bufL[z->w] = flushf(L[i] + yl * fb); z->bufR[z->w] = flushf(R[i] + yr * fb);
      if (++z->w >= IBN) z->w = 0;
      L[i] = lerpf(L[i], yl, mix * (fl ? 0.5f : 0.6f)) * (fl ? 1.2f : 1.0f); R[i] = lerpf(R[i], yr, mix * (fl ? 0.5f : 0.6f)) * (fl ? 1.2f : 1.0f);
    } break; }
  case FX_PHASER: {
    float rate = 0.03f + p[0] * p[0] * 4.0f, depth = p[1], fb = p[2] * 0.85f, mix = p[3];
    for (int i = 0; i < n; i++) {
      z->ph += rate * ISR; if (z->ph >= 1) z->ph -= 1;
      float f = 200.0f * vd_exp2((0.5f + 0.5f * vd_sin(z->ph)) * depth * 5.0f);
      float a = (1.0f - f * ISR * 6.28f) / (1.0f + f * ISR * 6.28f);
      float xl = L[i] + z->env * fb, xr = R[i] + z->env2 * fb;
      for (int k2 = 0; k2 < 4; k2++) {
        float yl = a * xl + z->s[k2] - a * 0.0f; float nl = xl - a * yl; z->s[k2] = flushf(nl); xl = yl;
        float yr = a * xr + z->s[4 + k2]; float nr = xr - a * yr; z->s[4 + k2] = flushf(nr); xr = yr;
      }
      z->env = xl; z->env2 = xr;
      L[i] = lerpf(L[i], (L[i] + xl) * 0.6f, mix); R[i] = lerpf(R[i], (R[i] + xr) * 0.6f, mix);
    } break; }
  case FX_SHIFT: {
    float hz = (p[0] * 2.0f - 1.0f); hz = hz * hz * hz * 800.0f; float mix = p[1], fb = p[2] * 0.7f;
    for (int i = 0; i < n; i++) {
      z->ph += hz * ISR; z->ph -= (float)(int)z->ph; if (z->ph < 0) z->ph += 1;
      float c = vd_sin(z->ph + 0.25f), s = vd_sin(z->ph);
      float re, im; hilbert(z->s, (L[i] + R[i]) * 0.5f + z->env * fb, &re, &im);
      float y = re * c - im * s; z->env = flushf(y);
      L[i] = lerpf(L[i], y, mix); R[i] = lerpf(R[i], y, mix);
    } break; }
  case FX_COMP: {                          /* three bands, each pushed up when quiet and down when loud */
    float depth = p[0], tm = 0.002f + p[1] * 0.05f, up = p[2], mix = p[3] > 0 ? p[3] : 1.0f;
    vd_svf_set(&z->c[0], 120.0f, 0.6f, SR); vd_svf_set(&z->c[1], 2500.0f, 0.6f, SR);
    float att = vd_coef(tm * 0.3f, SR), rel = vd_coef(tm * 4.0f, SR);
    for (int i = 0; i < n; i++) {
      float x[2] = { L[i], R[i] }, out[2];
      for (int c = 0; c < 2; c++) {
        float lo = vd_svf_tick(&z->f[c * 2], &z->c[0], x[c]).lp, hi = vd_svf_tick(&z->f[c * 2 + 1], &z->c[1], x[c]).hp, mid = x[c] - lo - hi;
        float bands[3] = { lo, mid, hi }, y = 0;
        for (int b = 0; b < 3; b++) {
          float a = vd_absf(bands[b]); float *e = &z->s[c * 3 + b];
          *e = a > *e ? a + (*e - a) * att : a + (*e - a) * rel;
          float lv = *e + 1e-5f, g = 1.0f;
          if (lv > 0.25f) g = vd_pow(0.25f / lv, depth * 0.8f);
          else g = vd_pow(0.25f / lv, up * depth * 0.5f);
          g = clampf(g, 0.05f, 8.0f);
          y += bands[b] * g;
        }
        out[c] = vd_tanh(y * 0.8f);
      }
      L[i] = lerpf(L[i], out[0], mix); R[i] = lerpf(R[i], out[1], mix);
    } break; }
  case FX_DELAY: {
    static const float Q[6] = { 0.25f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f };   /* quarters */
    float d = Q[(int)(p[0] * 5.0f + 0.5f)] * 60.0f / SEQ.bpm * SR; if (d > IBN - 2) d = IBN - 2;
    float fb = p[1] * 0.9f, mix = p[2], pp = p[3];
    for (int i = 0; i < n; i++) {
      float yl = ring_read(z->bufL, IBN, (float)z->w - d), yr = ring_read(z->bufR, IBN, (float)z->w - d);
      z->s[0] += (yl - z->s[0]) * 0.4f; z->s[1] += (yr - z->s[1]) * 0.4f;
      float il = L[i], ir = R[i];
      z->bufL[z->w] = flushf(lerpf(il + z->s[0] * fb, (il + ir) * 0.5f + z->s[1] * fb, pp));
      z->bufR[z->w] = flushf(lerpf(ir + z->s[1] * fb, z->s[0] * fb, pp));
      if (++z->w >= IBN) z->w = 0;
      L[i] += yl * mix; R[i] += yr * mix;
    } break; }
  case FX_FREEZE: {                        /* HOLD freezes the track: grains from the last moment */
    int mode = (int)(p[0] * 3.0f + 0.5f), on = mode > 0;            /* OFF, STUTTER (grabs again every 1/16), DIVE (falls), HOLD */
    float glen = (0.03f + p[1] * 0.2f) * SR, rate = vd_exp2((p[2] - 0.5f) * 24.0f / 12.0f);
    if (on && !z->active) { z->active = 1; z->anchor = z->w; z->gage[0] = 0; z->gage[1] = glen * 0.5f; z->dive = 1; }
    if (!on) z->active = 0;
    if (z->active && mode == 2) { z->dive *= 1.0f - (float)n * ISR * 0.45f; if (z->dive < 0.12f) z->dive = 0.12f; rate *= z->dive; }
    if (z->active && mode == 1) { long s16 = (long)(SEQ.tick0 / (double)(PPQ / 4)); if (s16 != z->cnt) { z->cnt = s16; z->anchor = z->w; z->gage[0] = 0; z->gage[1] = glen * 0.5f; } }
    for (int i = 0; i < n; i++) {
      if (!z->active || mode == 1) { z->bufL[z->w] = L[i]; z->bufR[z->w] = R[i]; if (++z->w >= IBN) z->w = 0; }
      if (!z->active) { z->env = clampf(z->env - 1.0f / (0.01f * SR), 0, 1); if (z->env <= 0) continue; }
      else z->env = clampf(z->env + 1.0f / (0.008f * SR), 0, 1);
      float fl = 0, fr = 0;
      for (int g = 0; g < 2; g++) {
        float x = z->gage[g] / glen, w = hannf(x);
        float pos = (float)z->anchor - glen * 2.0f + z->gage[g] * rate;
        fl += ring_read(z->bufL, IBN, pos) * w; fr += ring_read(z->bufR, IBN, pos) * w;
        z->gage[g] += 1; if (z->gage[g] >= glen) z->gage[g] = 0;
      }
      L[i] = lerpf(L[i], fl, z->env * (p[3] > 0 ? p[3] : 1)); R[i] = lerpf(R[i], fr, z->env * (p[3] > 0 ? p[3] : 1));
    } break; }
  case FX_TWIST: {                         /* pitch, harmonies, the formant, the robot */
    float semis = (p[0] - 0.5f) * 24.0f, ratio = vd_exp2(semis / 12.0f), robot = p[3];
    int harm = (int)(p[1] * 6.0f + 0.5f);       /* none, octave up, octave down, fifth, octave + fifth, then two alternators */
    int altn = harm >= 5 ? (harm == 5 ? 2 : 4) : 0; if (altn) harm = 0;   /* ALT 1/8, ALT 1/16: twisted and dry by turns */
    static const float HR[5][2] = { { 0, 0 }, { 2.0f, 0 }, { 0.5f, 0 }, { 1.4983f, 0 }, { 2.0f, 1.4983f } };
    float g = 0.035f * SR, form = p[2];
    float f1 = 250.0f * vd_exp2(form * 2.0f), f2 = 900.0f * vd_exp2(form * 1.6f);
    vd_svf_set(&z->c[0], f1, 4.0f, SR); vd_svf_set(&z->c[1], f2, 5.0f, SR);
    int nv = harm == 0 ? 1 : harm == 4 ? 3 : 2;
    for (int i = 0; i < n; i++) {
      z->bufL[z->w] = L[i]; z->bufR[z->w] = R[i];
      float ol = 0, orr = 0;
      for (int v = 0; v < nv; v++) {
        float rr = v == 0 ? ratio : ratio * HR[harm][v - 1]; float *d = &z->s[v];
        *d += 1.0f - rr; while (*d < 0) *d += g; while (*d >= g) *d -= g;
        float d2 = *d + g * 0.5f; if (d2 >= g) d2 -= g;
        float w1 = hannf(*d / g), w2 = 1 - w1;
        float a = ring_read(z->bufL, IBN, (float)z->w - *d - 2) * w1 + ring_read(z->bufL, IBN, (float)z->w - d2 - 2) * w2;
        float b = ring_read(z->bufR, IBN, (float)z->w - *d - 2) * w1 + ring_read(z->bufR, IBN, (float)z->w - d2 - 2) * w2;
        float gv = (v == 0 ? 1.0f : 0.7f) / (nv == 1 ? 1.0f : nv == 2 ? 1.4f : 1.7f);
        ol += a * gv; orr += b * gv;
      }
      if (++z->w >= IBN) z->w = 0;
      if (form > 0.02f) {                      /* a throat over it: two moving formants */
        float fl = vd_svf_tick(&z->f[0], &z->c[0], ol).bp * 0.6f + vd_svf_tick(&z->f[1], &z->c[1], ol).bp * 0.4f;   /* (a band pass rings Q times) */
        float fr = vd_svf_tick(&z->f[2], &z->c[0], orr).bp * 0.6f + vd_svf_tick(&z->f[3], &z->c[1], orr).bp * 0.4f;
        float m = clampf(form * 3.0f, 0, 1); ol = lerpf(ol, fl, m); orr = lerpf(orr, fr, m);
      }
      if (robot > 0.01f) { z->ph += 110.0f * ratio * ISR; z->ph -= (float)(int)z->ph; float m = 1.0f - robot + robot * 2.0f * vd_sin(z->ph); ol *= m; orr *= m; }
      if (altn) { double tk = SEQ.tick0 + (double)i * SEQ.tps; int on2 = ((long)(tk / (double)(PPQ / altn))) & 1;
        z->env += ((float)on2 - z->env) * (1.0f / (0.002f * SR)); ol = lerpf(z->bufL[(z->w + IBN - 1) % IBN], ol, z->env); orr = lerpf(z->bufR[(z->w + IBN - 1) % IBN], orr, z->env); }
      L[i] = ol; R[i] = orr;
    } break; }
  case FX_GATE: {                          /* a drawn curve on the volume, the filter or both; free, or restarted by the kick */
    int cv = (int)(p[0] * (NGATE - 1) + 0.5f); float depth = p[1];
    int len = (int)(p[2] * 4.0f + 0.5f);          /* 1/2 bar, 1 bar, 2 bars, KICK (a beat from every kick), NOTE (a bar from every note) */
    int tgt = (int)(p[3] * 3.0f + 0.5f);          /* volume, filter, both, pan */
    static const float BARS[3] = { 0.5f, 1, 2 };
    const uint8_t *gc = SONG.gate[cv];
    for (int i = 0; i < n; i++) {
      double tk = SEQ.tick0 + (double)i * SEQ.tps, bp;
      if (len == 3) { bp = (tk - KICK_TICK) / (double)PPQ; if (bp < 0) bp = 0; if (bp > 0.999) bp = 0.999; }
      else if (len == 4) { bp = (tk - NOTE_TICK[t]) / (4.0 * PPQ); if (bp < 0) bp = 0; if (bp > 0.999) bp = 0.999; }
      else { bp = tk / (4.0 * PPQ * BARS[len]); bp -= (double)(long)bp; }
      int idx = (int)(bp * GATE_N) & (GATE_N - 1);
      float gv = (float)gc[idx] / 255.0f;
      if (!SEQ.playing) gv = 1;
      z->env += (gv - z->env) * (1.0f / (0.0015f * SR));
      if (tgt == 3) { float pn = (z->env * 2.0f - 1.0f) * depth; float m = (L[i] + R[i]) * 0.5f, sd = (L[i] - R[i]) * 0.5f;
        L[i] = m * (1.0f - pn) + sd; R[i] = m * (1.0f + pn) - sd; continue; }
      if (tgt != 1) { float a = 1.0f - depth * (1.0f - z->env); L[i] *= a; R[i] *= a; }
      if (tgt != 0) {
        if ((i & 15) == 0) vd_svf_set(&z->c[0], 120.0f * vd_exp2((1.0f - depth + depth * z->env) * 7.2f), 1.4f, SR);
        L[i] = vd_svf_tick(&z->f[0], &z->c[0], L[i]).lp; R[i] = vd_svf_tick(&z->f[1], &z->c[0], R[i]).lp;
      }
    } break; }
  case FX_WIDE: {
    float w = p[0] * 2.0f; vd_svf_set(&z->c[0], 60.0f + p[1] * 300.0f, 0.7f, SR);
    for (int i = 0; i < n; i++) {
      float m = (L[i] + R[i]) * 0.5f, s = (L[i] - R[i]) * 0.5f;
      float slo = vd_svf_tick(&z->f[0], &z->c[0], s).lp;
      s = slo * 0.0f + (s - slo) * (1.0f + w);
      L[i] = m + s; R[i] = m - s;
    } break; }
  case FX_PUSH: {                          /* three bands: the low thickened, the middle punched, the top widened */
    float amt = p[0], low = p[1], punch = p[2], wide = p[3];
    vd_svf_set(&z->c[0], 150.0f, 0.7f, SR); vd_svf_set(&z->c[1], 2800.0f, 0.7f, SR);
    float fa = vd_coef(0.0008f, SR), fr = vd_coef(0.01f, SR), sl = vd_coef(0.05f, SR);
    float dr = 1.0f + amt * 3.0f;
    for (int i = 0; i < n; i++) {
      float lo[2], mid[2], hi[2], x[2] = { L[i], R[i] };
      for (int c = 0; c < 2; c++) { lo[c] = vd_svf_tick(&z->f[c], &z->c[0], x[c]).lp; hi[c] = vd_svf_tick(&z->f[2 + c], &z->c[1], x[c]).hp; mid[c] = x[c] - lo[c] - hi[c]; }
      float a = vd_absf(mid[0]) + vd_absf(mid[1]);
      z->env = a > z->env ? a + (z->env - a) * fa : a + (z->env - a) * fr;
      z->env2 = a + (z->env2 - a) * sl;
      float tr = clampf((z->env - z->env2) * 5.0f, 0, 2) * punch;
      float lm = (lo[0] + lo[1]) * 0.5f;                       /* the low end in the middle, saturated */
      lm = vd_tanh(lm * (1.0f + low * 4.0f)) / (1.0f + low * 1.5f) * (1.0f + low);
      float hm = (hi[0] + hi[1]) * 0.5f, hs = (hi[0] - hi[1]) * 0.5f * (1.0f + wide * 2.0f);
      for (int c = 0; c < 2; c++) {
        float y = lm + mid[c] * (1.0f + tr) + (c ? hm - hs : hm + hs);
        x[c] = vd_tanh(y * dr) / vd_tanh(dr) * 0.9f;
      }
      L[i] = x[0]; R[i] = x[1];
    } break; }
  case FX_SPACE: {                         /* a room on the track: four lines, crossed, damped */
    float size = 0.3f + p[0] * 0.7f, damp = p[1], mix = p[2], pre = p[3] * 0.08f * SR;
    static const int LN[4] = { 1171, 1453, 1777, 2063 };
    float fb = 0.5f + p[0] * 0.45f;
    for (int i = 0; i < n; i++) {
      z->bufL[z->w] = (L[i] + R[i]) * 0.5f;
      float in = ring_read(z->bufL, IBN, (float)z->w - pre - 1);
      float o[4];
      for (int k2 = 0; k2 < 4; k2++) {
        int base = 4000 + k2 * 9000;                   /* each line its own part of the right buffer */
        float d = (float)LN[k2] * size * (SR / 44100.0f);
        o[k2] = ring_read(z->bufR + base, 8800, (float)z->cnt - d);
        z->s[k2] = o[k2] + (z->s[k2] - o[k2]) * (0.1f + damp * 0.8f);
      }
      float h = (z->s[0] + z->s[1] + z->s[2] + z->s[3]) * 0.5f;
      for (int k2 = 0; k2 < 4; k2++) { int base = 4000 + k2 * 9000; z->bufR[base + z->cnt] = flushf((z->s[k2] - h) * fb + in * 0.4f); }
      if (++z->cnt >= 8800) z->cnt = 0;
      if (++z->w >= IBN) z->w = 0;
      L[i] += (o[0] + o[2]) * mix * 0.7f; R[i] += (o[1] + o[3]) * mix * 0.7f;
    } break; }
  case FX_RESONATE: {                      /* six strings tuned to the song's key: a chord the track rings */
    static const int DEG[4][6] = { { 0, 2, 4, 7, 9, 11 }, { 0, 4, 7, 11, 14, 18 }, { 0, 1, 4, 7, 8, 14 }, { 0, 3, 7, 10, 14, 17 } };
    int ch = (int)(p[0] * 3.0f + 0.5f);
    float q = 20.0f + p[1] * p[1] * 900.0f, br = p[2], mix = p[3];
    if (z->cnt != ch * 1000 + (int)(p[1] * 999.0f) + (int)SONG.key * 7 + (int)SONG.scale * 131) {
      z->cnt = ch * 1000 + (int)(p[1] * 999.0f) + (int)SONG.key * 7 + (int)SONG.scale * 131;
      for (int k2 = 0; k2 < 6; k2++) { float hz = vd_mtof((float)scale_note((int)SONG.scale, (int)SONG.key, DEG[ch][k2], 48)); vd_svf_set(&z->c[k2], clampf(hz, 30, 12000), q, SR); }
    }
    for (int i = 0; i < n; i++) {
      float x = (L[i] + R[i]) * 0.5f, ol = 0, orr = 0;
      x = vd_tanh(x * 2.0f) * 0.5f;
      for (int k2 = 0; k2 < 6; k2++) { vd_svf_out o = vd_svf_tick(&z->f[k2], &z->c[k2], x);
        float v = o.bp * z->c[k2].k * (1.0f + (float)k2 * br * 0.5f);
        if (k2 & 1) orr += v; else ol += v; z->f[k2].ic1 = flushf(z->f[k2].ic1); z->f[k2].ic2 = flushf(z->f[k2].ic2); }
      float g = 1.2f * vd_sqrt(q);
      ol = vd_tanh(ol * g); orr = vd_tanh(orr * g);
      L[i] = lerpf(L[i], ol + orr * 0.35f, mix); R[i] = lerpf(R[i], orr + ol * 0.35f, mix);
    } break; }
  case FX_MOTION: {                        /* a filter that moves with the tempo: low, band, high or notch, and between */
    static const float RT[8] = { 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f, 0.0625f, 0.0f };   /* bars per sweep; 0 = still */
    int rk = (int)(p[2] * 8.0f + 0.5f), follow = rk == 8; if (follow) rk = 0; float bars = RT[7 - rk];   /* the last: FOLLOW, the sound opens it */
    if (follow) { float pk = 0; for (int i = 0; i < n; i++) { float a = vd_absf(L[i]) + vd_absf(R[i]); if (a > pk) pk = a; }
      z->env2 = pk > z->env2 ? z->env2 + (pk - z->env2) * 0.5f : z->env2 * 0.93f; }
    float morph = p[3] * 3.0f, q = 0.6f + p[1] * p[1] * 16.0f;
    double ph = bars > 0 ? SEQ.tick0 / ((double)PPQ * 4.0 * bars) : 0;
    for (int i = 0; i < n; i += 16) {
      float x = (float)(ph - (double)(int64_t)ph);
      float lfo = follow ? clampf(z->env2 * 2.5f, 0, 1) : bars > 0 ? 0.5f - 0.5f * vd_sin(x + 0.25f) : 0.5f;
      float cut = 60.0f * vd_exp2((p[0] * 0.6f + lfo * 0.4f) * 8.2f);
      vd_svf_set(&z->c[0], clampf(cut, 30, 16000), q, SR);
      int e = i + 16 < n ? i + 16 : n;
      int a0 = (int)morph; float m = morph - (float)a0;
      for (int j = i; j < e; j++) {
        vd_svf_out o = vd_svf_tick(&z->f[0], &z->c[0], L[j]), u = vd_svf_tick(&z->f[1], &z->c[0], R[j]);
        float t0[4] = { o.lp, o.bp * 1.4f, o.hp, o.lp + o.hp }, t1[4] = { u.lp, u.bp * 1.4f, u.hp, u.lp + u.hp };
        int b0 = a0 < 3 ? a0 + 1 : 3;
        L[j] = t0[a0] + (t0[b0] - t0[a0]) * m; R[j] = t1[a0] + (t1[b0] - t1[a0]) * m;
      }
      ph += (double)(e - i) * SEQ.tps / ((double)PPQ * 4.0 * (bars > 0 ? bars : 1));
    }
    for (int k2 = 0; k2 < 2; k2++) { z->f[k2].ic1 = flushf(z->f[k2].ic1); z->f[k2].ic2 = flushf(z->f[k2].ic2); }
    break; }
  case FX_COSMOS: {                        /* a huge hall: eight lines that drift, long tails, a glint on top */
    static const int LN[8] = { 1559, 1867, 2207, 2593, 2971, 3389, 3803, 4241 };
    float size = 0.45f + p[0] * 0.55f, fb = 0.8f + p[1] * 0.195f, mix = p[2], shine = p[3];
    for (int i = 0; i < n; i++) {
      z->ph += 0.13f * ISR; if (z->ph >= 1) z->ph -= 1;
      float in = (L[i] + R[i]) * 0.3f, o[8];
      for (int k2 = 0; k2 < 8; k2++) {
        float d = (float)LN[k2] * size * (SR / 44100.0f) + 12.0f * vd_sin(z->ph + (float)k2 * 0.125f);
        float *b = k2 < 4 ? z->bufL + k2 * 11000 : z->bufR + (k2 - 4) * 11000;
        o[k2] = ring_read(b, 10900, (float)z->anchor - d);
        z->s[k2] = flushf(o[k2] + (z->s[k2] - o[k2]) * (0.25f - shine * 0.2f));
        z->s[8 + k2] = flushf(z->s[8 + k2] + (z->s[k2] - z->s[8 + k2]) * 0.002f);   /* the lows taken out */
      }
      float hsum = 0; for (int k2 = 0; k2 < 8; k2++) hsum += z->s[k2] - z->s[8 + k2];
      hsum *= 0.25f;
      for (int k2 = 0; k2 < 8; k2++) {                  /* Householder: each line gets the others */
        float v = (z->s[k2] - z->s[8 + k2] - hsum) * fb + in * ((k2 & 1) ? -1.0f : 1.0f);
        if (shine > 0.01f && (k2 & 3) == 0) v += vd_tanh(o[k2] * 3.0f) * shine * 0.08f;
        float *b = k2 < 4 ? z->bufL + k2 * 11000 : z->bufR + (k2 - 4) * 11000;
        b[z->anchor] = vd_tanh(v);
      }
      z->anchor = (z->anchor + 1) % 10900;
      float wl = (o[0] + o[2] + o[4] + o[6]) * 0.7f, wr = (o[1] + o[3] + o[5] + o[7]) * 0.7f;
      L[i] = L[i] * (1.0f - mix * 0.5f) + wl * mix; R[i] = R[i] * (1.0f - mix * 0.5f) + wr * mix;
    } break; }
  case FX_PUMP: {                          /* ducked by the kick: depth, how long, the curve, and how hard it comes back */
    float depth = p[0], len = 0.1f + p[1] * 0.9f, curve = 0.3f + p[2] * 3.0f;
    int src = (int)(p[3] * 8.0f + 0.5f) - 1;  /* -1: the kick's clock; 0..7: what another track plays */
    if (src >= 0 && src != t) {
      float rel = vd_coef(0.02f + len * 0.4f, SR), atk = vd_coef(0.002f, SR);
      for (int i = 0; i < n; i++) {
        float e = TRK_ENV[src] * 4.0f; e = clampf(e, 0, 1); e = 1.0f - vd_pow(1.0f - e, curve);
        z->env2 = e > z->env2 ? e + (z->env2 - e) * atk : e + (z->env2 - e) * rel;
        float g = 1.0f - depth * z->env2;
        L[i] *= g; R[i] *= g;
      }
      break;
    }
    for (int i = 0; i < n; i++) {
      double tk = SEQ.tick0 + (double)i * SEQ.tps;
      float x = (float)((tk - KICK_TICK) / ((double)PPQ * len));
      float g = (!SEQ.playing || x >= 1.0f || x < 0) ? 1.0f : vd_pow(x, curve);
      g = 1.0f - depth * (1.0f - g);
      z->env += (g - z->env) * (1.0f / (0.0007f * SR));
      L[i] *= z->env; R[i] *= z->env;
    } break; }
  case FX_TRANSIENT: {                     /* a fast and a slow follower: their difference is the attack */
    float A = (p[0] - 0.5f) * 2.0f, S = (p[1] - 0.5f) * 2.0f, dr = 1.0f + p[2] * p[2] * 8.0f, mix = p[3];
    float fa = vd_coef(0.0005f, SR), fr = vd_coef(0.03f, SR), sa = vd_coef(0.02f, SR), sr = vd_coef(0.25f, SR), gs = vd_coef(0.002f, SR);
    for (int i = 0; i < n; i++) {
      float a = (vd_absf(L[i]) + vd_absf(R[i])) * 0.5f;
      z->env = a > z->env ? a + (z->env - a) * fa : a + (z->env - a) * fr;
      z->env2 = a > z->env2 ? a + (z->env2 - a) * sa : a + (z->env2 - a) * sr;
      float att = z->env > 1e-5f ? clampf((z->env - z->env2) / z->env, 0, 1) : 0;
      float sus = z->env2 > 1e-5f ? clampf((z->env2 - z->env) / z->env2, 0, 1) : 0;
      float g = clampf(1.0f + 3.0f * (A * att + S * sus), 0.1f, 4.0f);
      z->hold = g + (z->hold - g) * gs;
      float yl = L[i] * z->hold, yr = R[i] * z->hold;
      if (dr > 1.01f) { yl = vd_tanh(yl * dr) / vd_tanh(dr); yr = vd_tanh(yr * dr) / vd_tanh(dr); }
      L[i] = lerpf(L[i], yl, mix); R[i] = lerpf(R[i], yr, mix);
    } break; }
  case FX_TAPE: {                          /* worn tape: wow that comes and goes, flutter, saturation, dropouts, hiss */
    float wear = p[0], wob = p[1], drv = 1.0f + p[2] * 5.0f, age = p[3];
    float lpc = clampf((16000.0f - age * 12500.0f) / SR, 0.01f, 0.45f); lpc = 1.0f - vd_exp2(-lpc * 9.06f);
    uint32_t sd = (uint32_t)z->cnt * 1664525u + 1013904223u;
    for (int i = 0; i < n; i++) {
      z->bufL[z->w] = L[i]; z->bufR[z->w] = R[i];
      if (--z->anchor <= 0) {                  /* the next event: a wow swing or a dropout */
        sd = sd * 1664525u + 1013904223u; float u = (float)(sd >> 8) / 16777216.0f;
        z->anchor = (int)((0.06f + u * 0.5f) * SR);
        sd = sd * 1664525u + 1013904223u; float v = (float)(sd >> 8) / 16777216.0f;
        z->gpos[0] = (v - 0.5f) * wob * 2.0f;                                   /* where the wow heads */
        sd = sd * 1664525u + 1013904223u; z->gpos[1] = ((float)(sd >> 8) / 16777216.0f) < wear * 0.35f ? 0.15f : 1.0f;   /* a dropout */
      }
      z->gage[0] += (z->gpos[0] - z->gage[0]) * 0.0004f;
      z->env += (z->gpos[1] - z->env) * (z->gpos[1] < 1 ? 0.004f : 0.0008f);
      z->ph += 6.5f * ISR; z->ph -= (float)(int)z->ph; z->ph2 += 0.4f * ISR; z->ph2 -= (float)(int)z->ph2;
      float d = 0.006f * SR * (1.0f + z->gage[0] + wob * 0.15f * vd_sin(z->ph2)) + wob * 0.00025f * SR * vd_sin(z->ph);
      float yl = ring_read(z->bufL, IBN, (float)z->w - d), yr = ring_read(z->bufR, IBN, (float)z->w - d);
      if (++z->w >= IBN) z->w = 0;
      yl = vd_tanh(yl * drv) / vd_tanh(drv) * 1.1f; yr = vd_tanh(yr * drv) / vd_tanh(drv) * 1.1f;
      z->s[0] += (yl - z->s[0]) * lpc; z->s[1] += (yr - z->s[1]) * lpc;
      sd = sd * 1664525u + 1013904223u; float hs = ((float)(int32_t)sd / 2147483648.0f) * age * 0.004f;
      L[i] = z->s[0] * z->env + hs; R[i] = z->s[1] * z->env + hs;
    }
    z->cnt = (int)(sd & 0x7FFFFFFF); break; }
  case FX_LOSSY: {                         /* a starved codec: packets lost or repeated, a narrow band, a wash */
    float q = p[0], loss = p[1], wash = p[2], mix = p[3];
    const int PK = 480;
    float lc = 1.0f - vd_exp2(-clampf((2500.0f + q * 13000.0f) / SR, 0.01f, 0.45f) * 9.06f);
    int hold = 1 + (int)((1.0f - q) * 5.0f);
    uint32_t sd = (uint32_t)z->cnt * 22695477u + 1u;
    for (int i = 0; i < n; i++) {
      z->bufL[z->w] = L[i]; z->bufR[z->w] = R[i];
      if (z->gage[1] <= 0) {                  /* a new packet: play it, repeat the last one, or drop it */
        z->gage[1] = (float)PK; sd = sd * 22695477u + 1u; float u = (float)(sd >> 8) / 16777216.0f;
        int mode = u < loss * 0.25f ? 2 : u < loss * 0.6f ? 1 : 0;
        if (mode != 1) z->anchor = z->w - PK; if (z->anchor < 0) z->anchor += IBN;
        z->active = mode; z->gage[0] = 0;
      }
      int rp = (z->anchor + (int)z->gage[0]) % IBN;
      float g = z->active == 2 ? 0.0f : 1.0f, edge = clampf(z->gage[0] / 32.0f, 0, 1) * clampf(((float)PK - z->gage[0]) / 32.0f, 0, 1);
      if (z->active == 1) g = edge;
      float yl = z->bufL[rp] * g, yr = z->bufR[rp] * g;
      z->gage[0] += 1; z->gage[1] -= 1;
      if (++z->w >= IBN) z->w = 0;
      if (++z->hold >= (float)hold) { z->hold = 0; z->smp[0] = yl; z->smp[1] = yr; }
      yl = z->smp[0]; yr = z->smp[1];
      z->s[0] += (yl - z->s[0]) * lc; z->s[1] += (z->s[0] - z->s[1]) * lc; z->s[2] += (yr - z->s[2]) * lc; z->s[3] += (z->s[2] - z->s[3]) * lc;
      yl = z->s[1]; yr = z->s[3];
      if (wash > 0.01f) {                      /* the wash: an allpass that drifts */
        z->ph += 0.3f * ISR; z->ph -= (float)(int)z->ph;
        float k = 0.4f + 0.5f * wash * vd_sin(z->ph);
        float al = k * (yl - z->s[5]) + z->s[4]; z->s[4] = yl; z->s[5] = al;
        float ar = k * (yr - z->s[7]) + z->s[6]; z->s[6] = yr; z->s[7] = ar;
        yl = lerpf(yl, al, wash); yr = lerpf(yr, ar, wash);
      }
      L[i] = lerpf(L[i], yl, mix); R[i] = lerpf(R[i], yr, mix);
    }
    z->cnt = (int)(sd & 0x7FFFFFFF); break; }
  case FX_SPIRAL: {                        /* echoes that climb or fall: a frequency shifter inside the feedback */
    static const float Q[6] = { 0.25f, 0.375f, 0.5f, 0.75f, 1.0f, 1.5f };
    float d = Q[(int)(p[0] * 5.0f + 0.5f)] * 60.0f / (SEQ.bpm > 20 ? SEQ.bpm : 120.0f) * SR; if (d > IBN - 2) d = IBN - 2;
    float hz = (p[1] * 2.0f - 1.0f); hz = hz * hz * hz * 300.0f; float fb = p[2] * 0.92f, mix = p[3];
    for (int i = 0; i < n; i++) {
      float y = ring_read(z->bufL, IBN, (float)z->w - d), y2 = ring_read(z->bufL, IBN, (float)z->w - d * 0.5f);
      z->ph += hz * ISR; z->ph -= (float)(int)z->ph; if (z->ph < 0) z->ph += 1;
      float re, im; hilbert(z->s, y, &re, &im);
      float sh = re * vd_sin(z->ph + 0.25f) - im * vd_sin(z->ph);
      z->env += (sh - z->env) * 0.5f;
      z->bufL[z->w] = flushf((L[i] + R[i]) * 0.5f + vd_tanh(z->env * fb * 1.2f) / 1.2f);
      if (++z->w >= IBN) z->w = 0;
      L[i] += (y * 0.8f + y2 * 0.2f) * mix; R[i] += (sh * 0.8f + y2 * 0.2f) * mix;
    } break; }
  case FX_GRIND: {                         /* two drives with a filter between, and a feedback that only sings while sound comes in */
    float dr = 1.0f + p[0] * p[0] * 25.0f, mix = p[3], fb = p[2] * 0.9f;
    vd_svf_set(&z->c[0], 200.0f * vd_exp2(p[1] * 5.5f), 1.2f + p[1] * 2.0f, SR);
    float fa = vd_coef(0.002f, SR), fr = vd_coef(0.12f, SR);
    for (int i = 0; i < n; i++) {
      float a = (vd_absf(L[i]) + vd_absf(R[i])) * 0.5f;
      z->env = a > z->env ? a + (z->env - a) * fa : a + (z->env - a) * fr;
      float gate = clampf(z->env * 30.0f, 0, 1);
      float x[2] = { L[i], R[i] };
      for (int c = 0; c < 2; c++) {
        float y = vd_tanh((x[c] + z->smp[c] * fb * gate) * dr);
        y = vd_svf_tick(&z->f[c], &z->c[0], y).bp * 1.5f + y * 0.4f;
        y = vd_tanh(y * 2.0f) * 0.6f;
        z->smp[c] = flushf(y);
        x[c] = lerpf(x[c], y, mix);
      }
      L[i] = x[0]; R[i] = x[1];
    } break; }
  case FX_GRAINS: {                        /* a grain delay: grains of the past, pitched, scattered, fed back */
    static const float Q[4] = { 0.125f, 0.25f, 0.5f, 0.75f };
    float d = Q[(int)(p[0] * 3.0f + 0.5f)] * 4.0f * 60.0f / (SEQ.bpm > 20 ? SEQ.bpm : 120.0f) * SR; if (d > IBN * 0.6f) d = IBN * 0.6f;
    float rate = vd_exp2(((float)(int)(p[1] * 4.0f + 0.5f) - 2.0f) * 12.0f / 12.0f * 0.5f);   /* -12, -6? no: -1 oct, -.5, 0, +.5, +1 oct */
    { static const float RT[5] = { 0.5f, 0.749f, 1.0f, 1.498f, 2.0f }; rate = RT[(int)(p[1] * 4.0f + 0.5f)]; }
    float fb = p[2] * 0.8f, mix = p[3], gl = 0.06f * SR;
    uint32_t sd = (uint32_t)z->cnt * 69069u + 7u;
    for (int i = 0; i < n; i++) {
      float ol = 0, orr = 0;
      for (int g = 0; g < 2; g++) {
        if (z->gage[g] <= 0 || z->gage[g] >= gl) { z->gage[g] = 0; sd = sd * 69069u + 7u; z->gpos[g] = d * (0.8f + 0.4f * (float)(sd >> 8) / 16777216.0f); }
        float x = z->gage[g] / gl, w = hannf(x);
        float pos = (float)z->w - z->gpos[g] - z->gage[g] * (rate - 1.0f);
        float v = ring_read(z->bufL, IBN, pos) * w;
        if (g) orr += v; else ol += v;
        z->gage[g] += 1;
      }
      if (z->gage[1] < 1.5f && z->gage[0] > gl * 0.5f) {}
      z->bufL[z->w] = flushf((L[i] + R[i]) * 0.5f + (ol + orr) * 0.5f * fb);
      if (++z->w >= IBN) z->w = 0;
      L[i] += ol * mix * 1.2f; R[i] += orr * mix * 1.2f;
    }
    if (z->gage[1] == z->gage[0]) z->gage[1] = gl * 0.5f;
    z->cnt = (int)(sd & 0x7FFFFFFF); break; }
  case FX_VOWEL: {                         /* a mouth: three formants through A E I O U, walking in time */
    static const float VF[5][3] = { { 800, 1150, 2900 }, { 400, 1700, 2600 }, { 300, 2200, 3000 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
    static const float RT[5] = { 0, 4, 2, 1, 0.5f };
    int rk = (int)(p[1] * 4.0f + 0.5f); float bars = RT[rk];
    float q = 3.0f + p[2] * 14.0f, mix = p[3];
    double ph = bars > 0 ? SEQ.tick0 / ((double)PPQ * 4.0 * bars) : 0;
    float x = bars > 0 ? (float)(ph - (double)(int64_t)ph) : 0;
    float v = clampf(p[0] + (bars > 0 ? 0.5f - 0.5f * vd_sin(x + 0.25f) : 0) * 0.999f, 0, 0.999f) * 4.0f;
    int a = (int)v; float m = v - (float)a; int b = a < 4 ? a + 1 : 4;
    for (int k = 0; k < 3; k++) { float f = VF[a][k] + (VF[b][k] - VF[a][k]) * m; vd_svf_set(&z->c[k], f, q, SR); }
    for (int i = 0; i < n; i++) {
      float ol = 0, orr = 0;
      for (int k = 0; k < 3; k++) { float gk = k == 0 ? 1.0f : k == 1 ? 0.7f : 0.35f;
        ol += vd_svf_tick(&z->f[k], &z->c[k], L[i]).bp * gk; orr += vd_svf_tick(&z->f[3 + k], &z->c[k], R[i]).bp * gk; }
      L[i] = lerpf(L[i], ol * 0.75f, mix); R[i] = lerpf(R[i], orr * 0.75f, mix);
    }
    for (int k = 0; k < 6; k++) { z->f[k].ic1 = flushf(z->f[k].ic1); z->f[k].ic2 = flushf(z->f[k].ic2); }
    break; }
  case FX_TREMOLO: {                       /* the volume beats in time: smooth, chopped or harmonic (low and high apart) */
    static const float RT[6] = { 1.0f, 0.5f, 0.25f, 0.125f, 0.0833f, 0.0625f };   /* bars per cycle */
    float bars = RT[(int)(p[0] * 5.0f + 0.5f)], depth = p[1], shp = p[2], st = p[3];
    vd_svf_set(&z->c[0], 600.0f, 0.7f, SR);
    for (int i = 0; i < n; i++) {
      double ph; if (SEQ.playing) { double tk = SEQ.tick0 + (double)i * SEQ.tps; ph = tk / ((double)PPQ * 4.0 * bars); z->ph = (float)(ph - (double)(int64_t)ph); }
      else { z->ph += (SEQ.bpm > 20 ? SEQ.bpm : 120.0f) / (240.0f * bars) * ISR; z->ph -= (float)(int)z->ph; }
      float x = z->ph, x2 = x + st * 0.5f; if (x2 >= 1) x2 -= 1;      /* STEREO: the right side later in the cycle */
      float sn = 0.5f + 0.5f * vd_sin(x), sq = x < 0.5f ? 1.0f : 0.0f, sn2 = 0.5f + 0.5f * vd_sin(x2), sq2 = x2 < 0.5f ? 1.0f : 0.0f;
      float w = shp < 0.5f ? lerpf(sn, sq, shp * 2.0f) : sn, w2 = shp < 0.5f ? lerpf(sn2, sq2, shp * 2.0f) : sn2;
      if (st <= 0.01f) w2 = w;
      if (shp >= 0.5f) {                     /* harmonic: lows and highs swap */
        vd_svf_out a = vd_svf_tick(&z->f[0], &z->c[0], L[i]), b = vd_svf_tick(&z->f[1], &z->c[0], R[i]);
        float h = (shp - 0.5f) * 2.0f, gl = 1.0f - depth * w, gh = 1.0f - depth * (1.0f - w), gl2 = 1.0f - depth * w2, gh2 = 1.0f - depth * (1.0f - w2);
        L[i] = lerpf(L[i] * gl, a.lp * gl + (L[i] - a.lp) * gh, h); R[i] = lerpf(R[i] * gl2, b.lp * gl2 + (R[i] - b.lp) * gh2, h);
      } else { L[i] *= 1.0f - depth * w; R[i] *= 1.0f - depth * w2; }
    } break; }
  case FX_AMP: {                           /* an amp and its box: preamp, tone stack, power stage, a speaker */
    float g = 1.0f + p[0] * p[0] * 40.0f, cab = p[3];
    vd_svf_set(&z->c[0], 120.0f, 0.8f, SR); vd_svf_set(&z->c[1], 2400.0f, 0.8f, SR); vd_svf_set(&z->c[2], 4200.0f - cab * 1800.0f, 0.9f, SR); vd_svf_set(&z->c[3], 90.0f, 0.7f, SR);
    float bass = (p[1] - 0.5f) * 2.0f, treb = (p[2] - 0.5f) * 2.0f;
    for (int i = 0; i < n; i++) {
      float x[2] = { L[i], R[i] };
      for (int c = 0; c < 2; c++) {
        float y = x[c] * g; y = y > 0 ? vd_tanh(y) : vd_tanh(y * 0.7f) / 0.7f * 0.9f;   /* asymmetric, like a valve */
        vd_svf_out lo = vd_svf_tick(&z->f[c * 3], &z->c[0], y); vd_svf_out hi = vd_svf_tick(&z->f[c * 3 + 1], &z->c[1], y);
        y = y + lo.lp * bass * 0.8f + hi.hp * treb * 0.6f;
        y = vd_tanh(y * 1.5f) * 0.7f;
        float sp = vd_svf_tick(&z->f[c * 3 + 2], &z->c[2], y).lp;                       /* the speaker rolls off the top */
        x[c] = lerpf(y, sp, cab);
      }
      L[i] = x[0]; R[i] = x[1];
    } break; }
  case FX_BLUR: {                          /* a blur: the sound smeared through drifting allpasses, darkened */
    static const int AL[6] = { 142, 107, 379, 277, 908, 671 };
    float amt = p[0], size = 0.3f + p[1] * 1.7f, dark = p[2], mix = p[3];
    float lpc = 1.0f - vd_exp2(-clampf((12000.0f - dark * 10000.0f) / SR, 0.01f, 0.45f) * 9.06f);
    float k = 0.5f + amt * 0.35f;
    for (int i = 0; i < n; i++) {
      z->ph += 0.13f * ISR; z->ph -= (float)(int)z->ph;
      float xs[2] = { L[i], R[i] };
      for (int c = 0; c < 2; c++) {
        float y = xs[c] + z->smp[c] * amt * 0.45f;
        int base = c * 24000, off = 0;
        for (int a = 0; a < 3; a++) {
          float len = (float)AL[a * 2 + c] * size * (1.0f + 0.03f * vd_sin(z->ph + (float)a * 0.3f));
          float *buf = c ? z->bufR : z->bufL;
          float dl = ring_read(buf + base + off, 8000, (float)z->anchor - len);
          float v = y + k * dl; buf[base + off + z->anchor % 8000] = flushf(v); y = dl - k * v;
          off += 8000;
        }
        z->s[c] += (y - z->s[c]) * lpc; z->smp[c] = flushf(z->s[c]);
        xs[c] = lerpf(xs[c], z->s[c], mix);
      }
      z->anchor = (z->anchor + 1) % 8000;
      L[i] = xs[0]; R[i] = xs[1];
    } break; }
  case FX_CATCH: {                         /* always listening: catch the last moment and loop it, at a speed */
    static const float LN[4] = { 0.125f, 0.25f, 0.5f, 1.0f };      /* bars */
    int on = p[0] > 0.5f; float len = LN[(int)(p[1] * 3.0f + 0.5f)] * 4.0f * 60.0f / (SEQ.bpm > 20 ? SEQ.bpm : 120.0f) * SR;
    if (len > (float)(CBN - 64)) len = (float)(CBN - 64);
    static const float SP[4] = { -1.0f, 0.5f, 1.0f, 2.0f };         /* songs saved with five steps land on the same speeds */
    float sp = SP[(int)(p[2] * 3.0f + 0.5f)], mix = p[3];
    float *bl = CATL[t], *br = CATR[t]; int *cw = &CATW[t];
    if (on && !z->active) { z->active = 1; z->anchor = *cw; z->gage[0] = 0; }
    if (!on) z->active = 0;
    for (int i = 0; i < n; i++) {
      if (!z->active) { bl[*cw] = L[i]; br[*cw] = R[i]; *cw = (*cw + 1) & (CBN - 1); z->env = clampf(z->env - 1.0f / (0.01f * SR), 0, 1); if (z->env <= 0) continue; }
      else z->env = clampf(z->env + 1.0f / (0.005f * SR), 0, 1);
      float x = z->gage[0]; float pos = (float)z->anchor - len + (sp < 0 ? len - x : x);
      while (pos < 0) pos += (float)CBN;
      int ip = (int)pos; float fr = pos - (float)ip; ip &= CBN - 1; int jp = (ip + 1) & (CBN - 1);
      float e = clampf(x / 64.0f, 0, 1) * clampf((len - x) / 64.0f, 0, 1);
      float yl = (bl[ip] + (bl[jp] - bl[ip]) * fr) * e, yr = (br[ip] + (br[jp] - br[ip]) * fr) * e;
      z->gage[0] += vd_absf(sp); if (z->gage[0] >= len) z->gage[0] -= len;
      float m = z->env * mix;
      L[i] = lerpf(L[i], yl, m); R[i] = lerpf(R[i], yr, m);
    } break; }
  case FX_RUMBLE: {                        /* the low roar between the kicks, made of the kick itself: a dark hall, driven, only its bottom kept,
                                              and it steps aside for each kick. On a track with no kicks: of what the track plays */
    static const int LN[8] = { 2503, 3301, 4201, 5101, 6203, 7307, 8501, 9601 };
    float amt = p[0] * p[0] * 3.4f, rt = 0.3f * vd_exp2(p[1] * 3.4f), fc = 62.0f * vd_exp2(p[2] * 3.0f), duck = p[3], dr = 5.0f + p[2] * 9.0f, sc = SR / 44100.0f < 1.13f ? SR / 44100.0f : 1.13f;
    float dmp = 1.0f - vd_coef(1.0f / (6.2832f * 900.0f), SR), hpk = 1.0f - vd_coef(1.0f / (6.2832f * 24.0f), SR);
    float g8[8]; for (int q = 0; q < 8; q++) g8[q] = vd_exp2(-9.97f * (float)LN[q] / 44100.0f / rt);     /* each line loses 60 dB in rt */
    if (z->cnt < 0) z->cnt = 0;
    if ((z->cnt++ & 7) == 0) { vd_svf_set(&z->c[0], fc * 1.3f, 0.7f, SR); vd_svf_set(&z->c[1], fc, 0.62f, SR); vd_svf_set(&z->c[2], 30.0f + p[2] * 40.0f, 0.7f, SR); }
    float atk = 1.0f - vd_coef(0.002f, SR), rel = 1.0f - vd_coef(0.045f + 0.05f * clampf(140.0f / (SEQ.bpm > 40 ? SEQ.bpm : 120.0f), 0.5f, 2.0f), SR);
    int own = SONG.trk[t].engine == E_DRUM; const float *kd = kick_dry(t);
    for (int i = 0; i < n; i++) {
      float src = own ? kd[i] : (L[i] + R[i]) * 0.5f, in = src * 0.5f, o[8], hs = 0;
      for (int q = 0; q < 8; q++) {
        float *b = q < 4 ? z->bufL + q * 11000 : z->bufR + (q - 4) * 11000;
        o[q] = ring_read(b, 10900, (float)z->anchor - (float)LN[q] * sc);
        z->s[q] = flushf(z->s[q] + (o[q] - z->s[q]) * dmp); hs += z->s[q] * g8[q];
      }
      hs *= 0.25f;
      for (int q = 0; q < 8; q++) { float *b = q < 4 ? z->bufL + q * 11000 : z->bufR + (q - 4) * 11000; b[z->anchor] = z->s[q] * g8[q] - hs + ((q & 1) ? -in : in); }
      z->anchor = (z->anchor + 1) % 10900;
      float m = (o[0] - o[1] + o[2] - o[3] + o[4] - o[5] + o[6] - o[7]) * 0.35f, sd = (o[0] + o[1] - o[4] - o[5]) * 0.35f;
      m = vd_svf_tick(&z->f[2], &z->c[2], m).hp;
      m = vd_tanh(vd_svf_tick(&z->f[0], &z->c[0], m).lp * dr) * 0.45f;     /* its bottom, driven, and the drive's own fizz off again */
      m = vd_svf_tick(&z->f[1], &z->c[1], m).lp;
      z->smp[0] = flushf(z->smp[0] + (sd - z->smp[0]) * dmp * 0.25f); z->smp[1] = flushf(z->smp[1] + (z->smp[0] - z->smp[1]) * hpk * 6.0f);
      sd = (z->smp[0] - z->smp[1]) * 0.12f;                              /* the very bottom stays in the middle */
      float a = vd_absf(src) * 2.2f; if (a > 1) a = 1;
      z->env += (a - z->env) * (a > z->env ? atk : rel);
      float gd = clampf(1.0f - duck * z->env * 1.15f, 0, 1); gd *= gd;
      L[i] += (m + sd) * amt * gd; R[i] += (m - sd) * amt * gd;
    } break; }
  case FX_SPRING: {                        /* two springs in a box: every trip down the coil smears the lows behind the highs, the "drip" */
    float tens = p[0], g = 0.72f + p[1] * 0.24f, a = 0.45f + p[2] * 0.3f, mix = p[3];
    enum { NA = 44, ST = 4 };                                            /* allpasses in a row, each four samples long: they chirp up to 6 kHz */
    float D[2]; for (int c = 0; c < 2; c++) D[c] = (0.062f - tens * 0.034f) * (c ? 1.13f : 1.0f) * SR;
    float lk = 1.0f - vd_coef(1.0f / (6.2832f * 6500.0f), SR), hk = 1.0f - vd_coef(1.0f / (6.2832f * 240.0f), SR);
    float lin = 1.0f - vd_coef(1.0f / (6.2832f * 12000.0f), SR), hin = 1.0f - vd_coef(1.0f / (6.2832f * 90.0f), SR);      /* a trip costs little: the tone is taken on the way out */
    for (int i = 0; i < n; i++) {
      float x = (L[i] + R[i]) * 0.5f, w[2]; z->s[12] = flushf(z->s[12] + (x - z->s[12]) * hk); x -= z->s[12]; z->ph += 0.7f * ISR; if (z->ph >= 1) z->ph -= 1;
      for (int c = 0; c < 2; c++) {
        float *b = c ? z->bufR : z->bufL, *s = z->s + c * 6;
        float bk = ring_read(b, 9000, (float)z->anchor - D[c] * (1.0f + 0.0015f * vd_sin(z->ph + (float)c * 0.4f)));
        float y = x * 1.4f - bk * g;
        float *ap = b + 10000; int k0 = z->w;                          /* a chain of stretched allpasses, one ring of four samples each */
        for (int q = 0; q < NA; q++) { float *m = ap + q * ST + k0, v = y + a * *m; float out = *m - a * v; *m = v; y = out; }
        s[0] += (y - s[0]) * lin; s[2] += (s[0] - s[2]) * hin;
        y = s[0] - s[2]; b[z->anchor] = flushf(vd_tanh(y)); s[1] += (y - s[1]) * lk; z->smp[c] += (s[1] - z->smp[c]) * lk; w[c] = z->smp[c];
      }
      for (int c = 0; c < 2; c++) for (int q = 0; q < 3; q++) z->s[c * 6 + q] = flushf(z->s[c * 6 + q]);
      z->anchor = (z->anchor + 1) % 9000; z->w = (z->w + 1) & (ST - 1);
      float wl = w[0] + w[1] * 0.35f, wr = w[1] + w[0] * 0.35f;
      L[i] = L[i] * (1.0f - mix * 0.5f) + wl * mix * 2.6f; R[i] = R[i] * (1.0f - mix * 0.5f) + wr * mix * 2.6f;
    } break; }
  }
}

void fx_track(int t, float *L, float *R, int n)
{
  for (int k = 0; k < NFX; k++) if (SONG.trk[t].fx[k].type != FX_OFF || INS[t][k].type != FX_OFF) {
    if (SONG.trk[t].fx[k].type == FX_OFF) { INS[t][k].type = FX_OFF; continue; }
    insert_run(t, k, L, R, n);
  }
}

/* ================================================================================================================ */
/* the master                                                                                                        */
/* ================================================================================================================ */
#define DLY_MAX 192000
static float dlyL[DLY_MAX], dlyR[DLY_MAX];
static int dly_w;
static float dly_lpL, dly_lpR, dly_t, dly_hpL, dly_hpR;

/* the space: eight delay lines, a Householder mix, damping, slow modulation */
#define FDN 8
#define FDN_MAX 9000
static float fdn[FDN][FDN_MAX], fdn_lp[FDN];
static int fdn_len[FDN], fdn_w[FDN];
static const int FDN_44[FDN] = { 1433, 1601, 1867, 2053, 2251, 2399, 2617, 2797 };
static float ap_buf[4][2048]; static int ap_len[4], ap_w[4];
static float rev_ph;

/* FREEZE */
typedef struct {
  float *L, *R; int size, w, active, anchor, mode;
  float mix, span, glen, gpos[2], gage[2], rate;
} freezer;
#define FRZ_MEL (192000 * 3 / 2)
#define FRZ_MST (192000 * 2)
static float frzMelL[FRZ_MEL], frzMelR[FRZ_MEL], frzMstL[FRZ_MST], frzMstR[FRZ_MST];
static freezer FM = { frzMelL, frzMelR, FRZ_MEL }, FA = { frzMstL, frzMstR, FRZ_MST };

/* TWIST */
#define TW_MAX 32768
static float twL[TW_MAX], twR[TW_MAX];
static int tw_w; static float tw_d, tw_mix, tw_g = 2400.0f;
static vd_svf talkL1, talkR1, talkL2, talkR2; static vd_svf_c talkC1, talkC2;
static float talk_f1 = 600, talk_f2 = 1200, talk_mix; static int talk_cnt;
static const float VOWELS[5][2] = { { 800, 1150 }, { 400, 1700 }, { 300, 2200 }, { 450, 800 }, { 325, 700 } };

/* reverse and tape stop: the last two beats kept */
#define REV_MAX (192000 * 2)
static float rvL[REV_MAX], rvR[REV_MAX]; static int rv_w; static float rv_pos, rv_mix, ts_rate = 1, ts_pos, ts_mix;

static float tw_k = 0.002f;                  /* how fast TWIST comes in and goes: set from the tempo every block */
static float gate_amt; static const uint8_t *gate_last;
static int drop_style; static float drop_sw; static vd_svf dsL, dsR; static vd_svf_c dsC;   /* the way into the drop */
static float gate_s = 1, lim_env, drop_s = 1, hp_s, riser_amp, boom_ph, boom_t = 99, lp_s, hpf_s;
static vd_svf bhpL, bhpR, risF, plL, plR, phL, phR, wideF, pushF[2]; static vd_svf_c bhpC, risC, plC, phC, wideC, pushC;
static vd_noise NZ2 = { 0x9E3779B9u };
static uint32_t build_seen, drop_seen, cancel_seen, land_seen, bstop_seen, hand_seen;
static int build_on, drop_state; static double build_start, build_len, drop_at;
static uint32_t last_trick;
static int dive_on; static float dive_t;
static float push_env, push_env2;

void fx_init(float sr)
{
  SR = sr; ISR = 1.0f / sr;
  float sc = clampf(sr / 44100.0f, 0.25f, 4.3f);
  for (int i = 0; i < FDN; i++) { fdn_len[i] = (int)((float)FDN_44[i] * sc); if (fdn_len[i] > FDN_MAX - 8) fdn_len[i] = FDN_MAX - 8; }
  static const int AP[4] = { 142, 107, 379, 277 };
  for (int i = 0; i < 4; i++) { ap_len[i] = (int)((float)AP[i] * sc); if (ap_len[i] > 2040) ap_len[i] = 2040; }
}

static inline float ring_rd(const float *b, int size, float pos) { return ring_read(b, size, pos); }

static void freezer_start(freezer *z, float glen, float span, int mode)
{
  z->active = 1; z->anchor = z->w; z->mode = mode; z->rate = 1.0f;
  float lim = (float)z->size * 0.9f;
  z->glen = clampf(glen, 64.0f, lim * 0.5f);
  z->span = clampf(span, z->glen, lim);
  z->gage[0] = 0; z->gage[1] = z->glen * 0.5f;
  z->gpos[0] = z->span; z->gpos[1] = z->span - z->glen * 0.5f;
}
static void freezer_tick(freezer *z, float *l, float *r, int t)
{
  if (!z->active) {
    z->L[z->w] = *l; z->R[z->w] = *r;
    if (++z->w >= z->size) z->w = 0;
    if (z->mix > 0) z->mix = clampf(z->mix - 1.0f / (0.012f * SR), 0, 1);
    if (z->mix <= 0) return;
  } else if (z->mix < 1) z->mix = clampf(z->mix + 1.0f / (0.008f * SR), 0, 1);
  float fl = 0, fr = 0;
  if (z->mode == 1) {
    float Lg = z->glen, a = z->gage[0];
    float p = (float)z->anchor - Lg + a;
    float e = clampf(a / (0.002f * SR), 0, 1) * clampf((Lg - a) / (0.002f * SR), 0, 1);
    fl = ring_rd(z->L, z->size, p) * e; fr = ring_rd(z->R, z->size, p) * e;
    z->gage[0] += 1.0f; if (z->gage[0] >= Lg) z->gage[0] = 0;
  } else {
    for (int g = 0; g < 2; g++) {
      float x = z->gage[g] / z->glen, wgt = hannf(x);
      float p = (float)z->anchor - z->gpos[g] + z->gage[g] * z->rate;
      fl += ring_rd(z->L, z->size, p) * wgt; fr += ring_rd(z->R, z->size, p) * wgt;
      z->gage[g] += 1.0f;
      if (z->gage[g] >= z->glen) {
        z->gage[g] = 0;
        float room = z->span - z->glen * (z->rate > 1 ? z->rate : 1.0f); if (room < 0) room = 0;
        z->gpos[g] = z->span - room * (float)(trand(t) & 1023) / 1023.0f;
      }
    }
  }
  *l = lerpf(*l, fl, z->mix); *r = lerpf(*r, fr, z->mix);
}

static void twist_tick(float *l, float *r, float ratio, int on, int talk_on, int vowel)
{
  twL[tw_w] = *l; twR[tw_w] = *r;
  tw_mix += ((on ? 1.0f : 0.0f) - tw_mix) * tw_k;
  if (tw_mix > 0.0005f) {
    tw_d += 1.0f - ratio;
    while (tw_d < 0) tw_d += tw_g;
    while (tw_d >= tw_g) tw_d -= tw_g;
    float d2 = tw_d + tw_g * 0.5f; if (d2 >= tw_g) d2 -= tw_g;
    float w1 = hannf(tw_d / tw_g), w2 = 1.0f - w1;
    float p1 = (float)tw_w - tw_d - 2.0f, p2 = (float)tw_w - d2 - 2.0f;
    float sl = ring_rd(twL, TW_MAX, p1) * w1 + ring_rd(twL, TW_MAX, p2) * w2;
    float sr = ring_rd(twR, TW_MAX, p1) * w1 + ring_rd(twR, TW_MAX, p2) * w2;
    *l = lerpf(*l, sl, tw_mix); *r = lerpf(*r, sr, tw_mix);
  }
  if (++tw_w >= TW_MAX) tw_w = 0;
  talk_mix += ((talk_on ? 1.0f : 0.0f) - talk_mix) * (1.0f / (0.01f * SR));
  if (talk_mix > 0.0005f) {
    talk_f1 += (VOWELS[vowel][0] - talk_f1) * 0.004f * (48000.0f * ISR);
    talk_f2 += (VOWELS[vowel][1] - talk_f2) * 0.004f * (48000.0f * ISR);
    if ((talk_cnt++ & 15) == 0) { vd_svf_set(&talkC1, talk_f1, 6.0f, SR); vd_svf_set(&talkC2, talk_f2, 7.0f, SR); }
    float yl = vd_svf_tick(&talkL1, &talkC1, *l).bp * 2.2f + vd_svf_tick(&talkL2, &talkC2, *l).bp * 1.5f + *l * 0.12f;
    float yr = vd_svf_tick(&talkR1, &talkC1, *r).bp * 2.2f + vd_svf_tick(&talkR2, &talkC2, *r).bp * 1.5f + *r * 0.12f;
    *l = lerpf(*l, yl, talk_mix); *r = lerpf(*r, yr, talk_mix);
  }
}

static void space_tick(float in, float size, float damp, float *ol, float *orr)
{
  /* input diffusion */
  float x = in;
  for (int i = 0; i < 4; i++) {
    float *b = ap_buf[i]; int w = ap_w[i], rd = w - ap_len[i]; if (rd < 0) rd += 2048;
    float d = b[rd]; float y = -0.6f * x + d; b[w] = flushf(x + 0.6f * y); ap_w[i] = (w + 1) & 2047; x = y;
  }
  rev_ph += 0.3f * ISR; if (rev_ph >= 1) rev_ph -= 1;
  float o[FDN], sum = 0;
  float fb = 0.55f + size * 0.43f, dk = 0.15f + damp * 0.7f;
  for (int i = 0; i < FDN; i++) {
    float mod = (i & 1) ? vd_sin(rev_ph + (float)i * 0.125f) * 6.0f : 0.0f;
    float rp = (float)fdn_w[i] - (float)fdn_len[i] * (0.6f + size * 0.4f) - mod;
    o[i] = ring_rd(fdn[i], FDN_MAX, rp);
    fdn_lp[i] = flushf(o[i] + (fdn_lp[i] - o[i]) * dk);
    sum += fdn_lp[i];
  }
  sum *= 2.0f / FDN;
  for (int i = 0; i < FDN; i++) {
    fdn[i][fdn_w[i]] = flushf((fdn_lp[i] - sum) * fb + (i < 4 ? x : -x) * 0.5f);
    if (++fdn_w[i] >= FDN_MAX) fdn_w[i] = 0;
  }
  *ol = (o[0] + o[2] + o[4] + o[6]) * 0.35f; *orr = (o[1] + o[3] + o[5] + o[7]) * 0.35f;
}

/* buses in: kick (never gated / twisted / high-passed), drums, melodic (freezable); the sends */
void fx_master(float *kL, float *kR, float *dL, float *dR, float *mL, float *mR, float *sD, float *sR, float *outL, float *outR, int n)
{
  const float *M = SONG.master;
  float step_sec = SEQ.step_sec;
  uint32_t trick = REQ.trick | (SEQ.playing ? SEQ_TRICK : 0u);
  /* build, drop, cancel */
  uint32_t br = REQ.build_req + SEQ_BUILDN, dr = REQ.drop_req, cr = REQ.cancel_req;
  double tick = SEQ.tick0;
  if (br != build_seen) { build_seen = br; double bar = (double)bar16() * (PPQ / 4); if (build_on) build_len += 4.0 * bar; else { build_on = 1; build_start = REQ.build_req != hand_seen ? tick : SEQ_BUILD_AT;  /* a scene's own build is seen a little before its bar */ build_len = 8.0 * bar; } }
  hand_seen = REQ.build_req;
  if (cr != cancel_seen) { cancel_seen = cr; build_on = 0; }
  if (SEQ_BSTOPN != bstop_seen) { bstop_seen = SEQ_BSTOPN; build_on = 0; if (drop_state == 1) drop_state = 0; }
  if (SEQ_LANDN != land_seen) { land_seen = SEQ_LANDN;      /* another clip came in before the build was over: the drop is on its first beat */
    if (build_on && !(drop_state == 2 && drop_at <= SEQ_LAND_AT)) { drop_state = 2; drop_sw = 0; drop_at = SEQ_LAND_AT; drop_style = (int)(SONG_DROP % NDROP); } }
  if (dr != drop_seen) { drop_seen = dr; if (!drop_state) drop_state = 1; }
  if (!SEQ.playing) { build_on = 0; drop_state = 0; }
  if (build_on && tick >= build_start + build_len - (double)bar16() * (PPQ / 4) && !drop_state) drop_state = 1;
  if (drop_state == 1) { drop_style = (int)(SONG_DROP % NDROP); double bar = (double)bar16() * (PPQ / 4); double b = (double)(long)(tick / bar) * bar;
    double from = bar - (drop_style == 1 ? 0.5 : drop_style == 2 ? 2.0 : 1.0) * PPQ;    /* CUT: half a beat before the bar; SWEEP: two beats; the others one */
    if (tick - b >= from) { drop_state = 2; drop_at = b + bar; drop_sw = 0; } }
  if (drop_state == 2 && tick >= drop_at) { drop_state = 0; boom_t = 0; boom_ph = 0; build_on = 0; VZ.drops++; }
  float bp = build_on ? clampf((float)((tick - build_start) / build_len), 0, 1) : 0.0f;

  /* tricks: on their edges */
  float glen = (0.03f + M[M_FREEZE_SIZE] * 0.17f) * SR;
  int fz = (trick >> TR_FREEZE) & 1, fza = (trick >> TR_FREEZE_ALL) & 1, dv = (trick >> TR_DIVE) & 1, st = (trick >> TR_STUTTER) & 1;
  int ofz = (last_trick >> TR_FREEZE) & 1, oall = (last_trick >> TR_FREEZE_ALL | last_trick >> TR_DIVE | last_trick >> TR_STUTTER) & 1;
  if (fz && !ofz) freezer_start(&FM, glen, glen * 3.0f, 0);
  if (!fz) FM.active = 0;
  if (FM.active) FM.rate = vd_exp2(REQ.freeze_pitch / 12.0f);
  int all = fza || dv || st;
  if (all && !oall) { if (st) freezer_start(&FA, step_sec * SR, step_sec * SR, 1); else freezer_start(&FA, glen, glen * 3.0f, 0); dive_on = dv; dive_t = 0; }
  if (!all) FA.active = 0;
  /* TAPE let go after STOP: the tape stays where it stopped till the echoes under it are gone, or they would come back at full level.
     PLAY or a note starts it again */
  { static uint32_t seen; static int left; uint32_t h = 0; for (int t = 0; t < NT; t++) h += VZ.hits[t];
    int was = last_trick >> TR_TAPESTOP & 1, on = trick >> TR_TAPESTOP & 1;
    if (was && !on && !SEQ.playing && !left) { seen = h; left = (int)(6.0f * SR); }
    if (left > 0) { left -= n; if (on || SEQ.playing || h != seen || left <= 0) left = 0; else trick |= 1u << TR_TAPESTOP; }
    if (on && !was) { ts_rate = 1; ts_pos = 0; } }
  if ((trick >> TR_REVERSE & 1) && !(last_trick >> TR_REVERSE & 1)) rv_pos = 0;
  last_trick = trick;

  tw_g = (0.015f + M[M_TWIST_SIZE] * 0.07f) * SR;
  float ratio = 1; int tw_on = 0;
  if (trick >> TR_UP & 1) { ratio = 2; tw_on = 1; }
  if (trick >> TR_DOWN & 1) { ratio = 0.5f; tw_on = 1; }
  int alt = trick >> TR_ALT & 1, talk = trick >> TR_TALK & 1;
  int gate_k = -1;
  for (int g = 0; g < 4; g++) if (trick >> (TR_GATE1 + g) & 1) gate_k = g;
  const uint8_t *gc = gate_k >= 0 ? SONG.gate[SONG.gate_sel[gate_k] & (NGATE - 1)] : 0;
  float depth = M[M_GATE_DEPTH];
  /* the tricks come in and go out in time: a gate and a filter sweep in over two beats and out over one, TWIST over a sixteenth */
  float beat_n = step_sec * 4.0f * SR; if (beat_n < 2000) beat_n = 2000;
  float g_in = 0.5f / beat_n, g_out = 1.0f / beat_n;           /* in over two beats, out over one */
  tw_k = 1.0f / (step_sec * SR * 0.8f + 1.0f);
  if (gc) gate_last = gc;

  static const float DQ[4] = { 2, 3, 4, 6 };
  int dsel = clampi((int)(M[M_DLY_TIME] * 3.0f + 0.5f), 0, 3);
  float dly_target = clampf(DQ[dsel] * step_sec * SR, 16.0f, (float)DLY_MAX - 4);
  if (dly_t <= 0) dly_t = dly_target;
  float fb = M[M_DLY_FB] * 0.85f;
  float mdrive = 1.0f + M[M_DRIVE] * 3.0f, wide = M[M_WIDE], push = M[M_PUSH], mlevel = M[M_LEVEL] > 0 ? M[M_LEVEL] * 1.25f : 1.0f;
  int lp_on = trick >> TR_LP & 1, hp_on = trick >> TR_HP & 1;
  vd_svf_set(&wideC, 140.0f, 0.7f, SR); vd_svf_set(&pushC, 100.0f, 0.7f, SR);
  float pa = vd_coef(0.0006f, SR), pr = vd_coef(0.012f, SR), ps = vd_coef(0.06f, SR);
  float peak = 0;
  for (int f = 0; f < n; f++) {
    double tk = tick + (double)f * SEQ.tps;
    double bar_pos = tk / (4.0 * PPQ); bar_pos -= (double)(long)bar_pos;
    float ml = mL[f], mr = mR[f];
    freezer_tick(&FM, &ml, &mr, NT);
    /* sends */
    float dIn = sD[f], rIn = sR[f];
    dly_t += (dly_target - dly_t) * 0.0005f;
    float rp = (float)dly_w - dly_t;
    float yl = ring_rd(dlyL, DLY_MAX, rp), yr = ring_rd(dlyR, DLY_MAX, rp);
    dly_lpL += (yl - dly_lpL) * 0.35f; dly_lpR += (yr - dly_lpR) * 0.35f;
    dly_hpL += (dly_lpL - dly_hpL) * 0.01f; dly_hpR += (dly_lpR - dly_hpR) * 0.01f;
    dlyL[dly_w] = flushf(dIn + (dly_lpR - dly_hpR) * fb);
    dlyR[dly_w] = flushf((dly_lpL - dly_hpL) * fb);
    if (++dly_w >= DLY_MAX) dly_w = 0;
    float rvl, rvr; space_tick(rIn * 0.5f, M[M_REV_SIZE], M[M_REV_DAMP], &rvl, &rvr);
    float retL = yl * 0.9f + rvl, retR = yr * 0.9f + rvr;
    /* TWIST over drums (not the kick) and melodic */
    float tL = ml + dL[f], tR = mr + dR[f];
    float rr = ratio; int on = tw_on;
    if (alt) { on = 1; rr = (((long)(tk / (PPQ / 2))) & 1) ? 2.0f : 0.5f; }
    int vowel = (int)((long)(tk / (PPQ / 4)) % 5);
    twist_tick(&tL, &tR, rr, on, talk, vowel);
    /* the build */
    hp_s += ((build_on ? 1.0f : 0.0f) - hp_s) * 0.0004f;
    if ((f & 15) == 0) { vd_svf_set(&bhpC, 20.0f * vd_exp2(bp * 5.3f), 0.8f, SR); vd_svf_set(&risC, 300.0f * vd_exp2(bp * 3.6f), 3.5f, SR); }
    if (hp_s > 0.001f) { float hl = vd_svf_tick(&bhpL, &bhpC, tL).hp, hr = vd_svf_tick(&bhpR, &bhpC, tR).hp; tL = lerpf(tL, hl, hp_s); tR = lerpf(tR, hr, hp_s); }
    riser_amp += ((build_on ? bp * bp * 0.3f : 0.0f) - riser_amp) * 0.0008f;
    float ris = riser_amp > 0.0005f ? vd_svf_tick(&risF, &risC, vd_noise_next(&NZ2)).bp * riser_amp : 0.0f;
    /* GATE */
    float gv = 1;
    gate_amt += gc ? (gate_amt < 1 ? g_in : 0) : (gate_amt > 0 ? -g_out : 0); gate_amt = clampf(gate_amt, 0, 1);
    if (gate_amt > 0 && gate_last) gv = 1.0f - depth * gate_amt * (1.0f - (float)gate_last[(int)(bar_pos * GATE_N) & (GATE_N - 1)] / 255.0f);
    gate_s += (gv - gate_s) * (1.0f / (0.0015f * SR));
    float oL = (tL + retL) * gate_s, oR = (tR + retR) * gate_s;
    /* the drop: one beat of nothing, then the boom */
    int silent = drop_state == 2 && (drop_style == 0 || drop_style == 1 || drop_style == 3);
    drop_s += ((silent ? 0.0f : 1.0f) - drop_s) * (1.0f / (0.004f * SR));
    float bm = 0;
    if (drop_state == 2 && drop_style == 2) {          /* SWEEP: the low end is drained away over two beats, then it all comes back */
      drop_sw += 1.0f / (2.0f * step_sec * 4.0f * SR); if (drop_sw > 1) drop_sw = 1;
      if ((f & 15) == 0) vd_svf_set(&dsC, 30.0f * vd_exp2(drop_sw * 7.0f), 1.4f, SR);
      oL = vd_svf_tick(&dsL, &dsC, oL).hp; oR = vd_svf_tick(&dsR, &dsC, oR).hp; }
    if (drop_state == 2 && drop_style == 3) {          /* DEEP: a swell of breath in the silence */
      drop_sw += 1.0f / (step_sec * 4.0f * SR); if (drop_sw > 1) drop_sw = 1; bm += vd_noise_next(&NZ2) * drop_sw * drop_sw * 0.12f; }
    if (boom_t < 2.0f) {
      if (drop_style == 0 && boom_t < 1.2f) { float fq = 32.0f + 90.0f * vd_exp2(-boom_t * 9.0f); boom_ph += fq * ISR; boom_ph -= (float)(int)boom_ph;
        bm = vd_tanh((vd_sin(boom_ph) * vd_exp2(-boom_t * 3.2f) + (boom_t < 0.01f ? vd_noise_next(&NZ2) * (1 - boom_t * 100) * 0.4f : 0)) * 2.0f) * 0.9f; }
      else if (drop_style == 1 && boom_t < 0.2f) {       /* CUT: a snap, no sub */
        boom_ph += 190.0f * ISR; boom_ph -= (float)(int)boom_ph;
        bm = (vd_noise_next(&NZ2) * vd_exp2(-boom_t * 90.0f) * 0.7f + vd_sin(boom_ph) * vd_exp2(-boom_t * 40.0f) * 0.6f); }
      else if (drop_style == 2 && boom_t < 1.5f) {       /* SWEEP: a wash of noise, like a crash */
        float nz = vd_noise_next(&NZ2); boom_ph = boom_ph * 0.2f + nz * 0.8f; bm = (nz - boom_ph) * vd_exp2(-boom_t * 3.0f) * 0.35f; }
      else if (drop_style == 3 && boom_t < 2.0f) {       /* DEEP: lower and longer than BOOM */
        float fq = 24.0f + 62.0f * vd_exp2(-boom_t * 6.0f); boom_ph += fq * ISR; boom_ph -= (float)(int)boom_ph;
        bm = vd_tanh(vd_sin(boom_ph) * vd_exp2(-boom_t * 1.6f) * 2.2f) * 0.95f; }
      boom_t += ISR; }
    float Lx = (kL[f] + oL) * drop_s + ris + bm + retL * (1 - drop_s) * 0.8f;
    float Rx = (kR[f] + oR) * drop_s + ris * 0.9f + bm + retR * (1 - drop_s) * 0.8f;
    /* FREEZE ALL / DIVE / STUTTER */
    if (!dive_on && FA.active && FA.mode == 0) FA.rate = vd_exp2(REQ.freeze_pitch / 12.0f);
    if (dive_on && FA.active) { dive_t += ISR; FA.rate = vd_exp2(-dive_t / (step_sec * 4.0f)); if (FA.rate < 0.25f) FA.rate = 0.25f; }
    freezer_tick(&FA, &Lx, &Rx, NT);
    /* LP / HP sweeps on the keys */
    lp_s = clampf(lp_s + (lp_on ? g_in : -g_out), 0, 1); hpf_s = clampf(hpf_s + (hp_on ? g_in : -g_out), 0, 1);
    if ((f & 15) == 0) { vd_svf_set(&plC, 18000.0f * vd_exp2(-lp_s * 7.0f), 1.2f, SR); vd_svf_set(&phC, 20.0f * vd_exp2(hpf_s * 9.0f), 1.2f, SR); }
    if (lp_s > 0.001f) { Lx = vd_svf_tick(&plL, &plC, Lx).lp; Rx = vd_svf_tick(&plR, &plC, Rx).lp; }
    if (hpf_s > 0.001f) { Lx = vd_svf_tick(&phL, &phC, Lx).hp; Rx = vd_svf_tick(&phR, &phC, Rx).hp; }
    /* reverse and tape stop */
    rvL[rv_w] = Lx; rvR[rv_w] = Rx;
    int rev = trick >> TR_REVERSE & 1, ts = trick >> TR_TAPESTOP & 1;
    rv_mix += ((rev ? 1.0f : 0.0f) - rv_mix) * 0.002f;
    if (rv_mix > 0.001f) { rv_pos += 2.0f; float p = (float)rv_w - rv_pos; Lx = lerpf(Lx, ring_rd(rvL, REV_MAX, p), rv_mix); Rx = lerpf(Rx, ring_rd(rvR, REV_MAX, p), rv_mix); }
    ts_mix += ((ts ? 1.0f : 0.0f) - ts_mix) * 0.003f;
    if (ts_mix > 0.001f) { if (ts) ts_rate *= 1.0f - 2.2f * ISR; ts_pos += 1.0f - ts_rate; float p = (float)rv_w - ts_pos; Lx = lerpf(Lx, ring_rd(rvL, REV_MAX, p) * ts_rate, ts_mix); Rx = lerpf(Rx, ring_rd(rvR, REV_MAX, p) * ts_rate, ts_mix); }
    if (++rv_w >= REV_MAX) rv_w = 0;
    /* WIDE: the sides opened, the low end kept in the middle */
    if (wide > 0.01f) {
      float m = (Lx + Rx) * 0.5f, s = (Lx - Rx) * 0.5f;
      float slo = vd_svf_tick(&wideF, &wideC, s).lp;
      s = (s - slo) * (1.0f + wide * 1.6f);
      Lx = m + s; Rx = m - s;
    }
    /* PUSH: transients up, the low band thickened, then saturated */
    if (push > 0.01f) {
      float a = vd_absf(Lx) + vd_absf(Rx);
      push_env = a > push_env ? a + (push_env - a) * pa : a + (push_env - a) * pr;
      push_env2 = a + (push_env2 - a) * ps;
      float tr = clampf((push_env - push_env2) * 3.0f, 0, 1.5f) * push;
      float lo = vd_svf_tick(&pushF[0], &pushC, (Lx + Rx) * 0.5f).lp;
      Lx = (Lx + lo * push * 0.8f) * (1 + tr); Rx = (Rx + lo * push * 0.8f) * (1 + tr);
      float d = 1 + push * 1.5f; Lx = vd_tanh(Lx * d) / d * 1.3f; Rx = vd_tanh(Rx * d) / d * 1.3f;
    }
    /* drive, limiter, soft clip */
    float g0 = mlevel * 0.9f * mdrive / (1.0f + (mdrive - 1.0f) * 0.6f);
    Lx *= g0; Rx *= g0;
    float pk = vd_maxf(vd_absf(Lx), vd_absf(Rx));
    lim_env = pk > lim_env ? pk : lim_env * 0.99985f;
    float g = lim_env > 1.1f ? 1.1f / lim_env : 1.0f;
    Lx = vd_tanh(Lx * g) * 0.94f; Rx = vd_tanh(Rx * g) * 0.94f;
    if (!(Lx == Lx)) Lx = 0; if (!(Rx == Rx)) Rx = 0;
    outL[f] = Lx; outR[f] = Rx;
    float ap = vd_absf(Lx); if (ap > peak) peak = ap;
  }
  VZ.level = peak > VZ.level ? peak : VZ.level * 0.9f;
  VZ.gate = gate_s;
  VZ.build = bp;
  VZ.build_on = build_on;
}
