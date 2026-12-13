/* MANTRIS - wavetables: made at start from formulas (no outside tables), band-limited by FFT into one copy per octave.
   Also the FFT the picture uses. MIT License. */
#include "mantris.h"
#include "tables.h"

float WT[NTAB][NF][NMIP][TL];
const char *const TABLE_NAMES[NTAB] = {
  "BASIC", "SAW>SQUARE", "PULSE", "SYNC", "VOX A-O", "VOX E-I", "ORGAN", "BELL", "GLASS", "BRASS", "GROWL", "FM BELL",
  "DIGITAL", "BITS", "FOLD", "SQUEAL", "HOLLOW", "COMB", "TWIN SAW", "CHOIR", "METAL", "SUB STACK", "OCTAVES", "DUST", "DRAWN",
  "LAB 1", "LAB 2", "LAB 3", "LAB 4" };

/* ---- FFT (radix 2, in place) ------------------------------------------------------------------------------------ */
static float tw_re[2048], tw_im[2048];
static int tw_n;
static void fft_tables(int n)
{
  if (tw_n == n) return;
  tw_n = n;
  for (int i = 0; i < n / 2; i++) { float x = (float)i / (float)n; tw_re[i] = vd_sin(x + 0.25f); tw_im[i] = -vd_sin(x); }
}
void fft(float *re, float *im, int n, int inverse)
{
  fft_tables(n);
  for (int i = 1, j = 0; i < n; i++) {
    int b = n >> 1;
    for (; j & b; b >>= 1) j ^= b;
    j ^= b;
    if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
  }
  for (int len = 2; len <= n; len <<= 1) {
    int step = n / len, h = len / 2;
    for (int i = 0; i < n; i += len)
      for (int k = 0; k < h; k++) {
        float wr = tw_re[k * step], wi = inverse ? -tw_im[k * step] : tw_im[k * step];
        float *ar = &re[i + k], *ai = &im[i + k], *br = &re[i + k + h], *bi = &im[i + k + h];
        float xr = *br * wr - *bi * wi, xi = *br * wi + *bi * wr;
        *br = *ar - xr; *bi = *ai - xi; *ar += xr; *ai += xi;
      }
  }
  if (inverse) { float s = 1.0f / (float)n; for (int i = 0; i < n; i++) { re[i] *= s; im[i] *= s; } }
}

/* ---- the tables ---------------------------------------------------------------------------------------------------- */
static uint32_t seed;
static float frand(void) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float)(seed & 0xFFFFFF) / 16777216.0f; }
static float fr(float x) { return x - (float)(int)x - (x < 0 && x != (float)(int)x ? 1.0f : 0.0f); }
static float tri(float x) { x = fr(x); return x < 0.25f ? 4 * x : x < 0.75f ? 2 - 4 * x : 4 * x - 4; }
static float saw(float x) { return 2.0f * fr(x) - 1.0f; }

/* vowel formants (Hz) a e i o u for a 130 Hz voice: a harmonic's weight */
static const float VF[5][3] = { { 800, 1150, 2900 }, { 400, 1700, 2600 }, { 300, 2200, 3000 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
static float formant_w(float hz, const float *f)
{
  float w = 0, bw[3] = { 80, 100, 140 }, g[3] = { 1.0f, 0.5f, 0.25f };
  for (int i = 0; i < 3; i++) { float d = (hz - f[i]) / bw[i]; w += g[i] / (1.0f + d * d); }
  return w;
}

/* spectral tables: amplitude of harmonic k (sine phase) */
static int spectral(int t) { return t == 4 || t == 5 || t == 6 || t == 7 || t == 8 || t == 9 || t == 12 || t == 15 || t == 16 || t == 17 || t == 19 || t == 20; }
static float harm(int t, float x, int k, float *phase)
{
  float kk = (float)k;
  *phase = 0;
  switch (t) {
  case 4: case 5: case 19: {
    float pos = t == 19 ? x * 4.0f : x;
    int a = t == 4 ? 0 : t == 5 ? 1 : (int)pos, b = t == 4 ? 3 : t == 5 ? 2 : (int)pos + 1;
    float m = t == 19 ? pos - (float)(int)pos : x;
    if (b > 4) b = 4;
    float hz = 130.0f * kk, w = formant_w(hz, VF[a]) * (1 - m) + formant_w(hz, VF[b]) * m;
    return w / kk * 4.0f; }
  case 6: { static const float DB[9] = { 1, 3, 2, 4, 6, 8, 10, 12, 16 };   /* drawbar footages as harmonics */
    float a = 0; for (int i = 0; i < 9; i++) if ((int)DB[i] == k) { float lv = i == 0 ? 1.0f : i < 3 ? 0.8f * (1 - x * 0.5f) : 0.15f + x * 0.75f * (float)(9 - i) / 6.0f; a += lv; }
    return a; }
  case 7: { float a = (k == 1) ? 1.0f : 0.0f; int peaks[4] = { 3, 5, 9, 14 };
    for (int i = 0; i < 4; i++) { int p = peaks[i] + (int)(x * 6.0f * (float)i); if (k == p) a += 0.7f / (float)(i + 1); }
    return a; }
  case 8: { float c = 6.0f + x * 40.0f, d = (kk - c) / (2.0f + x * 3.0f); return 1.0f / kk * 0.3f + 1.0f / (1.0f + d * d); }
  case 9: { float tilt = 1.2f - x * 0.9f; return vd_pow(kk, -tilt); }
  case 12: { seed = 0xABCDu * (uint32_t)(k + 1); float a0 = frand(), a1 = frand(); float v = a0 + (a1 - a0) * x; return v * v / vd_sqrt(kk); }
  case 15: { float c = 2.0f + x * 38.0f, d = (kk - c) / 1.5f; return 0.5f / kk + 1.4f / (1.0f + d * d); }
  case 16: { if (!(k & 1)) return 0; return vd_pow(kk, -(1.6f - x * 1.0f)); }
  case 17: { float notch = 0.5f + 0.5f * vd_sin(kk * (0.05f + x * 0.4f)); return notch / kk; }
  case 20: { seed = 0x5151u * (uint32_t)(k * 7 + 3); float r = frand(); int on = r > 0.82f - x * 0.2f && k > 2; return (k == 1 ? 0.8f : 0.0f) + (on ? 0.6f * frand() : 0.0f); }
  }
  return 0;
}

/* time-domain tables: one cycle, x = frame 0..1, p = phase 0..1 */
static float wave(int t, float x, float p)
{
  switch (t) {
  case 0: { float a = x * 3.0f; int i = (int)a; float m = a - (float)i;
    float w[4] = { vd_sin(p), tri(p), saw(p), p < 0.5f ? 1.0f : -1.0f };
    if (i >= 3) return w[3];
    return w[i] * (1 - m) + w[i + 1] * m; }
  case 1: { float s = saw(p), q = p < 0.5f ? 1.0f : -1.0f; return s * (1 - x) + q * x; }
  case 2: { float d = 0.5f - x * 0.45f; return p < d ? 1.0f : -1.0f; }
  case 3: { float r = 1.0f + x * 7.0f; return saw(p * r) * (1.0f - p * 0.3f); }
  case 10: { float idx = x * 6.0f; return vd_sin(p + idx * 0.159f * vd_sin(p * 2.0f)); }
  case 11: { float idx = 0.2f + x * 4.0f; return vd_sin(p + idx * 0.159f * vd_sin(p * 3.0f)); }
  case 13: { float steps = 32.0f - x * 29.0f; float s = vd_sin(p) * 0.5f + saw(p) * 0.5f; return (float)(int)(s * steps + (s >= 0 ? 0.5f : -0.5f)) / steps; }
  case 14: { float g = 1.0f + x * 7.0f, s = vd_sin(p) * g; for (int i = 0; i < 6; i++) { if (s > 1) s = 2 - s; if (s < -1) s = -2 - s; } return s; }
  case 18: { float o = x * 0.5f; return 0.5f * (saw(p) + saw(p + o)); }
  case 21: { return vd_sin(p) + (0.2f + x * 0.6f) * vd_sin(p * 2.0f) + x * 0.5f * vd_sin(p * 3.0f); }
  case 22: { float r = 1.0f + (float)(int)(x * 3.99f); return 0.6f * saw(p) + 0.5f * saw(p * r * 2.0f) * x; }
  case 23: { seed = 0x77u + (uint32_t)(x * 7.0f + 0.5f) * 31u; float a = 0; int n = 8 + (int)(x * 56.0f);
    for (int i = 0; i < n; i++) { float ph = frand(), amp = frand(); a += amp * vd_sin(p * (float)(1 + i) + ph) / (float)(1 + i / 4); }
    return a; }
  case 24: return vd_sin(p) * (1 - x) + saw(p) * x;
  }
  return vd_sin(p);
}

static float re[TL], im[TL], sre[TL], sim[TL];
static void lab_frame(int u, int f);

static void make_frame(int t, int f, const float *custom)
{
  float x = (float)f / (float)(NF - 1);
  if (spectral(t)) {
    for (int i = 0; i < TL; i++) sre[i] = sim[i] = 0;
    for (int k = 1; k < TL / 2; k++) { float ph; float a = harm(t, x, k, &ph); sim[k] = -a * 0.5f; sim[TL - k] = a * 0.5f; }
  } else {
    for (int i = 0; i < TL; i++) { sre[i] = custom ? custom[i] : wave(t, x, (float)i / (float)TL); sim[i] = 0; }
    fft(sre, sim, TL, 0);
    sre[0] = sim[0] = 0;
  }
  float gain = 1.0f;
  for (int m = 0; m < NMIP; m++) {
    int H = (TL / 2) >> m; if (m == 0) H = TL / 2 - 1;
    for (int i = 0; i < TL; i++) { re[i] = sre[i]; im[i] = sim[i]; }
    for (int k = H + 1; k <= TL - H - 1; k++) re[k] = im[k] = 0;
    fft(re, im, TL, 1);
    if (m == 0) { float pk = 1e-6f; for (int i = 0; i < TL; i++) { float a = vd_absf(re[i]); if (a > pk) pk = a; } gain = 0.98f / pk; }
    for (int i = 0; i < TL; i++) WT[t][f][m][i] = re[i] * gain;
  }
}

void tables_init(float sr)
{
  (void)sr;
  for (int t = 0; t < T_LAB; t++) for (int f = 0; f < NF; f++) make_frame(t, f, 0);
  for (int u = 0; u < NLAB; u++) for (int f = 0; f < NF; f++) lab_frame(u, f);
}

/* the drawn table: 16 points per frame, frame 0 = the points, the others morph toward a saw */
void table_draw(const float *pts, int n)
{
  static float c[TL];
  for (int f = 0; f < NF; f++) {
    float x = (float)f / (float)(NF - 1);
    for (int i = 0; i < TL; i++) {
      float p = (float)i * (float)n / (float)TL; int a = (int)p; float m = p - (float)a;
      float v = pts[a % n] * (1 - m) + pts[(a + 1) % n] * m;
      c[i] = v * (1 - x * 0.7f) + saw((float)i / (float)TL) * x * 0.7f;
    }
    make_frame(T_DRAWN, f, c);
  }
}

volatile int WAVE_DIRTY = 1;
void wave_rebuild(void)
{
  WAVE_DIRTY = 0;
  float pts[32]; int any = 0;
  for (int i = 0; i < 32; i++) { pts[i] = (float)SONG_WAVE[i] / 127.5f - 1.0f; if (SONG_WAVE[i]) any = 1; }
  if (!any) for (int i = 0; i < 32; i++) pts[i] = vd_sin((float)i / 32.0f) * 0.8f + vd_sin((float)i * 3.0f / 32.0f) * 0.2f;
  table_draw(pts, 32);
}

/* ---- LAB: a table made of two others ----------------------------------------------------------------------------- */
/* layered (8 ways), then folded and crushed, then shaped in its spectrum; the position can sweep one of the steps.
   The recipe lives in the song: SONG.spare[20 + u * 4 ..], 12 bytes and a flag (byte 15) that it was edited. */
const char *const LMODE_NAMES[NLMODE] = { "STACK", "MORPH", "SPECTRAL", "RING", "FM", "VOCODE", "SPLICE", "MAX" };
const char *const LSWEEP_NAMES[NLSWEEP] = { "FRAMES", "LAYER", "FOLD", "SMOOTH", "SHIFT", "CRUSH" };
static const uint8_t LAB_DEF[NLAB][NLABP] = {          /* A, B, mode, amount, tilt, odd, smooth, shift, fold, crush, phase, sweep */
  { 4, 20, 2, 140, 128, 128, 0, 0, 0, 0, 0, 1 },        /* a voice turning into metal */
  { 8, 0, 0, 80, 150, 128, 0, 0, 170, 0, 0, 2 },        /* glass, folded more and more */
  { 9, 19, 1, 128, 128, 128, 40, 0, 0, 0, 60, 0 },      /* brass becoming a choir */
  { 18, 5, 5, 210, 110, 128, 0, 60, 0, 0, 0, 4 } };     /* saws through a vowel, the harmonics climbing */
volatile int LAB_DIRTY;
static uint8_t *lab_rec(int u) { return (uint8_t *)&SONG.spare[20 + u * 4]; }
static int lab_byte(int u, int i) { uint8_t *r = lab_rec(u); return r[15] ? r[i] : LAB_DEF[u][i]; }
static int lab_src(int u, int i) { int v = lab_byte(u, i); return v < T_LAB ? v : 0; }
float lab_get(int u, int i)
{
  int v = lab_byte(u, i);
  if (i == LP_SRCA || i == LP_SRCB) return (float)v / (float)(T_LAB - 1);
  if (i == LP_MODE) return (float)v / (float)(NLMODE - 1);
  if (i == LP_SWEEP) return (float)v / (float)(NLSWEEP - 1);
  return (float)v / 255.0f;
}
void lab_set(int u, int i, float v)
{
  uint8_t *r = lab_rec(u);
  if (!r[15]) { for (int k = 0; k < NLABP; k++) r[k] = LAB_DEF[u][k]; r[15] = 1; }
  int n = (i == LP_SRCA || i == LP_SRCB) ? T_LAB : i == LP_MODE ? NLMODE : i == LP_SWEEP ? NLSWEEP : 0;
  r[i] = (uint8_t)(n ? (int)(v * (float)(n - 1) + 0.5f) : (int)(v * 255.0f + 0.5f));
  LAB_DIRTY |= 1 << u;
}
void lab_reset(int u) { uint8_t *r = lab_rec(u); for (int k = 0; k < 16; k++) r[k] = 0; LAB_DIRTY |= 1 << u; }

static float la[TL], lb[TL], ly[TL], Are[TL], Aim[TL], Bre[TL], Bim[TL];
static float read_at(const float *w, float ph) { ph -= (float)(int)ph; if (ph < 0) ph += 1; float x = ph * (float)TL; int i = (int)x; float m = x - (float)i; i &= TL - 1; return w[i] + (w[(i + 1) & (TL - 1)] - w[i]) * m; }
static void lab_frame(int u, int f)
{
  float x = (float)f / (float)(NF - 1);
  int A = lab_src(u, LP_SRCA), B = lab_src(u, LP_SRCB), mode = lab_byte(u, LP_MODE) % NLMODE, sw = lab_byte(u, LP_SWEEP) % NLSWEEP;
  #define LV(i, s) ((float)lab_byte(u, i) / 255.0f * (sw == (s) ? x : 1.0f))
  float amt = LV(LP_AMT, 1), fold = LV(LP_FOLD, 2), smooth = LV(LP_SMOOTH, 3), shift = LV(LP_SHIFT, 4), crush = LV(LP_CRUSH, 5);
  float tilt = ((float)lab_byte(u, LP_TILT) - 128.0f) / 128.0f, odd = (float)lab_byte(u, LP_ODD) / 255.0f, phase = (float)lab_byte(u, LP_PHASE) / 255.0f;
  #undef LV
  for (int i = 0; i < TL; i++) { la[i] = WT[A][f][0][i]; lb[i] = WT[B][f][0][i]; }
  /* the layer */
  if (mode == 2 || mode == 5) {
    for (int i = 0; i < TL; i++) { Are[i] = la[i]; Aim[i] = 0; Bre[i] = lb[i]; Bim[i] = 0; }
    fft(Are, Aim, TL, 0); fft(Bre, Bim, TL, 0);
    float env[TL / 2], pk = 1e-9f;
    if (mode == 5) for (int k = 1; k < TL / 2; k++) { float s = 0; int n = 0; for (int j = k - 3; j <= k + 3; j++) if (j >= 1 && j < TL / 2) { s += vd_sqrt(Bre[j] * Bre[j] + Bim[j] * Bim[j]); n++; } env[k] = s / (float)n; if (env[k] > pk) pk = env[k]; }
    for (int k = 1; k < TL / 2; k++) {
      float ma = vd_sqrt(Are[k] * Are[k] + Aim[k] * Aim[k]), mb = vd_sqrt(Bre[k] * Bre[k] + Bim[k] * Bim[k]);
      float m = mode == 2 ? ma * (1 - amt) + mb * amt : ma * (1 - amt + amt * env[k] / pk * 2.0f);
      float cr = ma > 1e-6f ? Are[k] / ma : (mb > 1e-6f ? Bre[k] / mb : 1), ci = ma > 1e-6f ? Aim[k] / ma : (mb > 1e-6f ? Bim[k] / mb : 0);
      Are[k] = m * cr; Aim[k] = m * ci; Are[TL - k] = Are[k]; Aim[TL - k] = -Aim[k];
    }
    Are[0] = Aim[0] = Are[TL / 2] = Aim[TL / 2] = 0;
    fft(Are, Aim, TL, 1);
    for (int i = 0; i < TL; i++) ly[i] = Are[i];
  } else for (int i = 0; i < TL; i++) {
    float ph = (float)i / (float)TL, a = la[i], b = lb[i], y;
    switch (mode) {
    case 1: { float e = vd_exp2((0.5f - amt) * 4.0f), t = vd_pow(x, e); y = a * (1 - t) + b * t; break; }
    case 3: y = a * (1 - amt) + a * b * 2.0f * amt; break;
    case 4: y = read_at(la, ph + amt * 0.35f * b); break;
    case 6: { float s = 0.15f + 0.7f * amt; y = ph < s ? read_at(la, ph / s) : read_at(lb, (ph - s) / (1 - s)); break; }
    case 7: { float m = vd_absf(a) > vd_absf(b) ? a : b; y = a + (m - a) * amt; break; }
    default: y = a * (1 - amt) + b * amt;
    }
    ly[i] = y;
  }
  /* fold and crush */
  if (fold > 0.004f || crush > 0.004f) {
    float g = 1.0f + fold * 6.0f, lv = 2.0f + (1.0f - crush) * (1.0f - crush) * 62.0f;
    for (int i = 0; i < TL; i++) { float s = ly[i] * g; for (int k = 0; k < 8; k++) { if (s > 1) s = 2 - s; if (s < -1) s = -2 - s; }
      if (crush > 0.004f) s = (float)(int)(s * lv + (s >= 0 ? 0.5f : -0.5f)) / lv; ly[i] = s; }
  }
  /* the spectrum: tilt, odd against even, smooth, shift, phases */
  for (int i = 0; i < TL; i++) { Are[i] = ly[i]; Aim[i] = 0; }
  fft(Are, Aim, TL, 0);
  for (int i = 0; i < TL; i++) { Bre[i] = Bim[i] = 0; }
  float K = 1.0f + 510.0f * (1.0f - smooth) * (1.0f - smooth);
  int sh = (int)(shift * 48.0f + 0.5f);
  uint32_t sd = 0x9E3779B9u * (uint32_t)(u + 1);
  for (int k = 1; k < TL / 2; k++) {
    float kk = (float)k, g = vd_pow(kk, tilt * 1.5f) * ((k & 1) ? clampf(2.0f * (1.0f - odd), 0, 1) : clampf(2.0f * odd, 0, 1));
    float r = kk / K; g /= 1.0f + r * r * r * r;
    int k2 = k + sh; if (k2 >= TL / 2) continue;
    float re = Are[k] * g, im = Aim[k] * g;
    if (phase > 0.004f) { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; float a = phase * (float)(sd & 0xFFFF) / 65536.0f, c = vd_sin(a + 0.25f), s = vd_sin(a); float nr = re * c - im * s; im = re * s + im * c; re = nr; }
    Bre[k2] += re; Bim[k2] += im; Bre[TL - k2] = Bre[k2]; Bim[TL - k2] = -Bim[k2];
  }
  fft(Bre, Bim, TL, 1);
  float pk = 1e-6f; for (int i = 0; i < TL; i++) if (vd_absf(Bre[i]) > pk) pk = vd_absf(Bre[i]);
  if (pk < 1e-4f) for (int i = 0; i < TL; i++) Bre[i] = vd_sin((float)i / (float)TL);
  make_frame(T_LAB + u, f, Bre);
}
void lab_step(void)
{
  static int u = -1, f = 0;
  if (u < 0) { if (!LAB_DIRTY) return; for (u = 0; u < NLAB && !(LAB_DIRTY & (1 << u)); u++); f = 0; LAB_DIRTY &= ~(1 << u); }
  for (int n = 0; n < 2 && f < NF; n++) lab_frame(u, f++);
  if (f >= NF) u = -1;
}
