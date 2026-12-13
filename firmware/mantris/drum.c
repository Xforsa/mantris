/* MANTRIS - DRUM: eight synthesized sounds per kit, one per row. Nine types with three models each, tune, decay, colour,
   snap, level and pan; hats choke each other; every hit varies a little (round robin). MIT License. */
#include "mantris.h"
#include "drum.h"

const char *const DTYPE_NAMES[NDTYPE] = { "KICK", "SNARE", "RIM", "HAT", "CLAP", "TOM", "PERC", "CYMBAL", "FX" };
const char *const DMODEL_NAMES[NDTYPE][3] = {
  { "PUNCH", "BOOM", "TIGHT" }, { "TONE", "NOISE", "CRACK" }, { "RIM", "CLICK", "WOOD" }, { "CLOSED", "OPEN", "METAL" },
  { "CLASSIC", "TIGHT", "BIG" }, { "LOW", "FM", "CONGA" }, { "BELL", "BLIP", "DROP" }, { "RIDE", "CRASH", "CHINA" },
  { "LASER", "WHOOSH", "BUBBLE" } };

static float SR = 48000.0f, ISR = 1.0f / 48000.0f;
typedef struct {
  int on, type, model; float t, vel, amp, ak, f0, f1, pk, penv, click, rel, len;
  float ph[6], ph2; vd_svf f, f2; vd_svf_c c, c2; float lp;
  uint32_t rr;
} dvoice;
static dvoice DV[NT][NROW];
static vd_noise NZ[NT];
static const float RR_TUNE[4] = { 0, 0.07f, -0.05f, 0.03f }, RR_DEC[4] = { 1, 0.96f, 1.04f, 0.98f }, RR_COL[4] = { 0, 0.02f, -0.02f, 0.01f };

void drum_init(float sr) { SR = sr; ISR = 1.0f / sr; for (int t = 0; t < NT; t++) NZ[t].s = 0xBADC0DEu + (uint32_t)t * 104729u; }

static float MORPH_M[NT];                      /* this hit's place between kit A (the track) and kit B */
static inline float dp(int t, int r, int k)
{
  float a = PCUR[t][r * DSLOTS + k], m = MORPH_M[t];
  if (m <= 0.001f) return a;
  float b = KITS[choice8(PCUR[t][DK_KITB], NKIT)][r * DSLOTS + k];
  if (k == DK_TYPE || k == DK_MODEL) return m < 0.5f ? a : b;   /* a sound's kind flips half way */
  return a + (b - a) * m;
}

void drum_hit(int t, int r, float vel, int semis)
{
  dvoice *v = &DV[t][r & 7];
  { const float *p = PCUR[t]; uint32_t h = NZ[t].s * 1664525u + 1013904223u; NZ[t].s = h;
    float rn = (float)(h >> 8 & 0xFFFF) / 65535.0f - 0.5f;
    MORPH_M[t] = clampf(p[DK_MORPH] + p[DK_VMORPH] * (vel - 0.6f) * 2.0f + p[DK_RMORPH] * rn, 0, 1); }
  int type = choice8(dp(t, r, DK_TYPE), NDTYPE), model = choice8(dp(t, r, DK_MODEL), 3);
  if (type == 3) for (int k = 0; k < NROW; k++) if (k != r && DV[t][k].on && DV[t][k].type == 3) DV[t][k].rel = 0.999f;   /* hats choke */
  uint32_t rr = v->rr++ & 3;
  float tune = (dp(t, r, DK_TUNE) - 0.5f) * 24.0f + (float)semis + RR_TUNE[rr];
  float dec = (0.15f + dp(t, r, DK_DECAY) * 1.7f) * RR_DEC[rr];
  float col = clampf(dp(t, r, DK_COLOR) + RR_COL[rr], 0, 1), snap = dp(t, r, DK_SNAP);
  v->on = 1; v->type = type; v->model = model; v->t = 0; v->vel = vel; v->amp = 1; v->rel = 1.0f; v->lp = 0;
  for (int k = 0; k < 6; k++) v->ph[k] = 0;
  v->ph2 = 0;
  float tr = vd_exp2(tune / 12.0f);
  switch (type) {
  case 0: {                                    /* kick */
    float base = model == 1 ? 44.0f : model == 2 ? 58.0f : 50.0f;
    v->f1 = base * tr; v->f0 = v->f1 * (4.0f + snap * 10.0f);
    v->pk = vd_coef(0.004f + (1 - snap) * 0.025f, SR); v->penv = 1;
    v->len = (model == 1 ? 0.35f : model == 2 ? 0.06f : 0.1f) * dec * SR;
    v->ak = vd_coef(v->len * ISR * (model == 1 ? 0.32f : 0.8f), SR); v->click = 0.5f + snap;   /* the long one fades out before it ends, no rumble under the next */
    break; }
  case 1: v->f0 = 180.0f * tr; v->f1 = 330.0f * tr; v->ak = vd_coef(0.05f + dec * 0.1f, SR); v->len = 0.4f * dec * SR;
          vd_svf_set(&v->c, 1800.0f + col * 4000.0f, 0.8f, SR); vd_svf_set(&v->c2, 6000.0f + col * 3000.0f, 0.7f, SR); break;
  case 2: v->f0 = (model == 2 ? 620.0f : 1700.0f) * tr; v->f1 = 460.0f * tr; v->ak = vd_coef(0.008f + dec * 0.02f, SR); v->len = 0.08f * SR;
          vd_svf_set(&v->c, v->f0, model == 1 ? 1.0f : 6.0f, SR); break;
  case 3: { float tone = (5200.0f + col * 4200.0f) * tr;
          float d = model == 1 ? 0.08f + dec * 0.3f : model == 2 ? 0.05f + dec * 0.2f : 0.01f + dec * 0.035f;
          v->ak = vd_coef(d, SR); v->len = d * 6 * SR; vd_svf_set(&v->c, tone, 0.8f, SR); vd_svf_set(&v->c2, tone * 0.5f, 0.6f, SR);
          v->f0 = 40.0f * tr; break; }
  case 4: v->len = (0.25f + dec * 0.5f) * SR; vd_svf_set(&v->c, (1000.0f + col * 900.0f) * tr, model == 1 ? 2.0f : 1.2f, SR); v->ak = dec; break;
  case 5: v->f1 = (model == 2 ? 190.0f : 85.0f) * tr; v->f0 = v->f1 * (1.6f + snap); v->pk = vd_coef(0.03f, SR); v->penv = 1;
          v->ak = vd_coef(0.08f + dec * (model == 2 ? 0.08f : 0.25f), SR); v->len = 0.9f * SR; break;
  case 6: v->f0 = (model == 0 ? 540.0f : model == 1 ? 900.0f : 300.0f) * tr; v->f1 = (model == 0 ? 800.0f : 1.0f) * tr;
          v->ak = vd_coef(model == 1 ? 0.02f + dec * 0.04f : 0.05f + dec * 0.15f, SR); v->len = 0.6f * SR; v->penv = 1;
          vd_svf_set(&v->c, v->f1 > 2 ? v->f1 : 800, 3.0f, SR); break;
  case 7: v->ak = vd_coef(model == 1 ? 0.6f + dec * 1.2f : 0.3f + dec * 0.8f, SR); v->len = 3.0f * SR;
          vd_svf_set(&v->c, (model == 0 ? 7000.0f : 4500.0f + col * 3000.0f) * tr, 0.7f, SR); v->f0 = 400.0f * tr; break;
  case 8: v->f0 = 2200.0f * tr; v->len = (0.08f + dec * 0.4f) * (model == 1 ? 3.0f : 1.0f) * SR; break;
  }
}

static const float MET[6] = { 1.0f, 1.342f, 1.2312f, 1.6532f, 1.9523f, 2.1523f };   /* six square partials, 808-like */

static float dvoice_tick(int t, dvoice *v, float col)
{
  vd_noise *nz = &NZ[t];
  float o = 0, x = v->t * ISR;
  switch (v->type) {
  case 0: {
    float f = v->f1 + (v->f0 - v->f1) * v->penv; v->penv *= v->pk;
    v->ph[0] += f * ISR; if (v->ph[0] >= 1) v->ph[0] -= 1;
    o = vd_sin(v->ph[0]) * v->amp; v->amp *= v->ak;
    float c = vd_noise_next(nz) * v->click; v->click *= 0.82f;
    if (v->t > v->len) { v->rel -= 1.0f / (0.006f * SR); }
    float d = 1.0f + col * 5.0f + (v->model == 1 ? 1.5f : 0);
    o = vd_tanh((o + c * 0.25f) * d) / vd_tanh(d);
    break; }
  case 1: {
    v->ph[0] += v->f0 * ISR; v->ph[1] += v->f1 * ISR; v->ph[0] -= (float)(int)v->ph[0]; v->ph[1] -= (float)(int)v->ph[1];
    float tone = (vd_sin(v->ph[0]) + 0.6f * vd_sin(v->ph[1])) * vd_exp2(-x * 40.0f);
    float n = vd_noise_next(nz);
    float nb = v->model == 1 ? vd_svf_tick(&v->f2, &v->c2, n).hp : vd_svf_tick(&v->f, &v->c, n).bp * 1.6f;
    float mixn = v->model == 0 ? 0.55f : v->model == 1 ? 0.85f : 0.7f;
    o = tone * (1 - mixn) + nb * mixn * v->amp;
    if (v->model == 2 && x < 0.02f) o += n * (1 - x * 50.0f) * 0.6f;
    v->amp *= v->ak;
    o *= vd_exp2(-x * 6.0f);
    break; }
  case 2: {
    v->ph[0] += v->f0 * ISR; v->ph[0] -= (float)(int)v->ph[0]; v->ph[1] += v->f1 * ISR; v->ph[1] -= (float)(int)v->ph[1];
    if (v->model == 1) o = (x < 0.002f ? 1.0f : 0.0f) * 0.8f + vd_svf_tick(&v->f, &v->c, vd_noise_next(nz)).bp * v->amp;
    else o = vd_svf_tick(&v->f, &v->c, (vd_sin(v->ph[0]) + 0.5f * vd_sin(v->ph[1])) * v->amp + (x < 0.001f ? 0.5f : 0)).bp + vd_sin(v->ph[1]) * v->amp * 0.3f;
    v->amp *= v->ak;
    break; }
  case 3: {
    float src;
    if (v->model == 2) { src = 0; for (int k = 0; k < 6; k++) { v->ph[k] += v->f0 * 10.0f * MET[k] * ISR; v->ph[k] -= (float)(int)v->ph[k]; src += v->ph[k] < 0.5f ? 1.0f : -1.0f; } src *= 0.2f; }
    else src = vd_noise_next(nz);
    vd_svf_out y = vd_svf_tick(&v->f, &v->c, src);
    float s = y.bp * 0.8f + y.hp * 0.3f;
    v->lp += (s - v->lp) * 0.6f;
    o = v->lp * v->amp; v->amp *= v->ak;
    break; }
  case 4: {
    float e;
    float gap = v->model == 1 ? 0.006f : v->model == 2 ? 0.013f : 0.009f;
    int n = v->model == 2 ? 4 : 3;
    if (x < gap * (float)n) { float k = x - (float)(int)(x / gap) * gap; e = vd_exp2(-k * 900.0f); }
    else e = 0.6f * vd_exp2(-(x - gap * (float)n) * (40.0f - v->ak * 30.0f));
    o = vd_svf_tick(&v->f, &v->c, vd_noise_next(nz)).bp * e * 1.6f;
    break; }
  case 5: {
    float f = v->f1 + (v->f0 - v->f1) * v->penv; v->penv *= v->pk;
    v->ph[0] += f * ISR; v->ph[0] -= (float)(int)v->ph[0];
    float m = v->model == 1 ? vd_sin(v->ph[0] * 2.0f) * 0.15f * v->amp : 0.0f;
    float ph = v->ph[0] + m; ph -= (float)(int)ph; if (ph < 0) ph += 1;
    o = vd_sin(ph) * v->amp + (x < 0.003f ? vd_noise_next(nz) * 0.3f : 0);
    v->amp *= v->ak;
    break; }
  case 6: {
    if (v->model == 0) { v->ph[0] += v->f0 * ISR; v->ph[1] += v->f1 * ISR; v->ph[0] -= (float)(int)v->ph[0]; v->ph[1] -= (float)(int)v->ph[1];
      o = vd_svf_tick(&v->f, &v->c, ((v->ph[0] < 0.5f ? 1.0f : -1.0f) + (v->ph[1] < 0.5f ? 1.0f : -1.0f)) * 0.5f).bp * v->amp * 2.0f; }
    else if (v->model == 1) { float f = v->f0 * (1.0f + 2.0f * v->penv); v->penv *= 0.995f; v->ph[0] += f * ISR; v->ph[0] -= (float)(int)v->ph[0];
      v->ph[1] += f * 2.5f * ISR; v->ph[1] -= (float)(int)v->ph[1]; float ph = v->ph[0] + vd_sin(v->ph[1]) * 0.2f * v->amp; ph -= (float)(int)ph; if (ph < 0) ph += 1; o = vd_sin(ph) * v->amp; }
    else { float f = v->f0 * vd_exp2(-x * 12.0f) + 60.0f; v->ph[0] += f * ISR; v->ph[0] -= (float)(int)v->ph[0]; o = vd_sin(v->ph[0]) * v->amp; }
    v->amp *= v->ak;
    break; }
  case 7: {
    float met = 0;
    for (int k = 0; k < 6; k++) { v->ph[k] += v->f0 * MET[k] * 3.1f * ISR; v->ph[k] -= (float)(int)v->ph[k]; met += v->ph[k] < 0.5f ? 1.0f : -1.0f; }
    float n = vd_noise_next(nz);
    float src = v->model == 0 ? met * 0.15f + n * 0.3f : v->model == 1 ? n + met * 0.05f : met * 0.2f * n * 2.0f;
    o = vd_svf_tick(&v->f, &v->c, src).hp * v->amp * 0.8f;
    v->amp *= v->ak;
    break; }
  case 8: {
    float xl = v->t / v->len; if (xl >= 1) { v->on = 0; return 0; }
    float env = (1 - xl) * (1 - xl);
    if (v->model == 0) { float f = 50.0f + v->f0 * vd_exp2(-xl * 7.0f); v->ph[1] += f * 1.5f * ISR; v->ph[1] -= (float)(int)v->ph[1];
      v->ph[0] += f * ISR + vd_sin(v->ph[1]) * 0.0025f * (1 - xl); v->ph[0] -= (float)(int)v->ph[0]; if (v->ph[0] < 0) v->ph[0] += 1; o = vd_sin(v->ph[0]) * env; }
    else if (v->model == 1) { if (((int)v->t & 15) == 0) vd_svf_set(&v->c, 250.0f * vd_exp2(xl * 4.2f), 5.0f, SR);
      float e = xl < 0.85f ? xl / 0.85f : (1 - xl) / 0.15f; o = vd_svf_tick(&v->f, &v->c, vd_noise_next(nz)).bp * e * 1.6f; }
    else { float f = v->f0 * 0.25f * (1.0f + 0.5f * vd_sin(xl * 9.0f)) * vd_exp2(-xl * 2.0f); v->ph[0] += f * ISR; v->ph[0] -= (float)(int)v->ph[0];
      o = vd_square(v->ph[0], f * ISR) * 0.5f * env; }
    break; }
  }
  v->t += 1;
  if (v->rel < 1.0f) { if (v->rel > 0.99f && v->rel < 1.0f && v->type == 3) v->rel = 0.98f; v->rel -= 1.0f / (0.004f * SR); }
  if (v->type == 3 && v->rel < 0.999f) v->rel -= 1.0f / (0.003f * SR);
  if (v->rel <= 0 || (v->type != 8 && v->type != 4 && v->amp < 0.0003f && v->t > 0.01f * SR) || (v->type == 4 && x > 1.2f) || v->t > 4.0f * SR) { v->on = 0; return 0; }
  return o * v->vel * (v->rel < 1.0f ? v->rel : 1.0f);
}

void drum_render(int t, float *L, float *R, float *K, int n)
{
  for (int r = 0; r < NROW; r++) {
    dvoice *v = &DV[t][r];
    if (!v->on) continue;
    float lv = dp(t, r, DK_LEVEL) * 0.85f, pan = dp(t, r, DK_PAN) * 2.0f - 1.0f, col = dp(t, r, DK_COLOR);
    float gl = lv * (pan > 0 ? 1 - pan : 1), gr = lv * (pan < 0 ? 1 + pan : 1);
    float *dst = v->type == 0 ? K : 0;
    for (int i = 0; i < n && v->on; i++) {
      float s = dvoice_tick(t, v, col);
      if (dst) { dst[i] += s * lv; }
      else { L[i] += s * gl; R[i] += s * gr; }
    }
  }
}
void drum_kill(int t) { for (int r = 0; r < NROW; r++) DV[t][r].on = 0; }
void drum_all_off(int t) { for (int r = 0; r < NROW; r++) if (DV[t][r].on) DV[t][r].rel = 0.99f; }
int drum_active(int t) { int n = 0; for (int r = 0; r < NROW; r++) n += DV[t][r].on; return n; }
int drum_type(int t, int r) { return choice8(dp(t, r, DK_TYPE), NDTYPE); }
