/* MANTRIS - the pictures (drawing flow). One canvas of 240 x 135 that eleven algorithms paint, each from the same
   signals: the master's spectrum and its parts, the kick, every track's loudness and hits, the notes, the tricks, the
   knob under the finger. The display shows it dimmed under the pages, the stage shows it whole. MIT License. */
#include "mantris.h"
#include "tables.h"
#include "synth.h"
#include "objects.h"
#include "ui.h"
#include "viz.h"
#include "io.h"

sig_t SIG;

/* ---- the signals ------------------------------------------------------------------------------------------------ */
#define FN 512
static float re_[FN], im_[FN];
static uint32_t sig_frame = 0xFFFFFFFFu, hits_seen[NT], kick_seen[NT], rows_seen[NT][NROW];
static float prev_bass, slow_bass;

void viz_touch(int kind, float v, float d) { SIG.touch = kind; SIG.touch_v = v; SIG.touch_d += d; SIG.touch_t = 1.0f; }

void viz_frame(void)
{
  if (sig_frame == (uint32_t)UI.frame) return;
  sig_frame = (uint32_t)UI.frame;
  VIBE_ACQUIRE();
  uint32_t w = VZ.ring_w;
  float side = 0, mid = 0;
  for (int i = 0; i < FN; i++) {
    uint32_t k = (w - FN + (uint32_t)i) & (VZN - 1);
    re_[i] = VZ.ring[k] * hannf((float)i / FN); im_[i] = 0;
    float l = VZ.ringL[k], r = VZ.ringR[k]; mid += (l + r) * (l + r); side += (l - r) * (l - r);
  }
  SIG.width = side / (mid + side + 1e-9f);
  fft(re_, im_, FN, 0);
  float tot = 0, cen = 0;
  for (int i = 1; i < FN / 2; i++) {
    float m = vd_sqrt(re_[i] * re_[i] + im_[i] * im_[i]);
    float db = clampf((vd_log2(m + 1e-6f) * 6.02f + 54.0f) / 54.0f, 0, 1);
    SIG.spec[i] = db > SIG.spec[i] ? db : SIG.spec[i] * 0.85f + db * 0.15f;
    tot += m; cen += m * (float)i;
  }
  SIG.centroid = clampf(cen / (tot + 1e-9f) / 60.0f, 0, 1);
  for (int b = 0; b < 32; b++) {                       /* 32 log bands */
    int a = (int)(vd_exp2((float)b / 32.0f * 7.9f)), z = (int)(vd_exp2((float)(b + 1) / 32.0f * 7.9f)); if (z <= a) z = a + 1; if (z > 255) z = 255;
    float s = 0, pk = 1e-6f; for (int i = a; i < z; i++) { s += SIG.spec[i]; float m = re_[i] * re_[i] + im_[i] * im_[i]; if (m > pk) pk = m; } s /= (float)(z - a);
    { float q = clampf((vd_log2(pk) * 3.01f - 20.0f * 0.30103f * vd_log2((float)FN * 0.25f) + 46.0f + (float)b * 0.9f) / 50.0f, 0, 1); SIG.mas[b] = q > SIG.mas[b] ? q : SIG.mas[b] * 0.86f + q * 0.14f; }      /* the same bands against full scale: the master page */
    SIG.band[b] = s > SIG.band[b] ? s : SIG.band[b] * 0.88f + s * 0.12f;
  }
  float bass = 0, mids = 0, high = 0;
  for (int b = 0; b < 6; b++) bass += SIG.band[b]; for (int b = 6; b < 20; b++) mids += SIG.band[b]; for (int b = 20; b < 32; b++) high += SIG.band[b];
  SIG.bass = bass / 6; SIG.mid = mids / 14; SIG.high = high / 12;
  slow_bass += (SIG.bass - slow_bass) * 0.05f;
  float kick = 0;
  for (int t = 0; t < NT; t++) {
    uint32_t h = VZ.hits[t];
    SIG.hit[t] *= 0.86f;
    if (h != hits_seen[t]) { SIG.hit[t] = 1.0f; hits_seen[t] = h; SIG.note[t] = VZ.last_note[t]; SIG.nhits++; }
    if (SONG.trk[t].engine == E_DRUM && VZ.row_hits[t][0] != kick_seen[t]) { kick_seen[t] = VZ.row_hits[t][0]; kick = 1; }
    SIG.env[t] = clampf(VZ.env[t] * 2.0f, 0, 1);
    for (int r = 0; r < NROW && r < 8; r++) { SIG.row[t][r] *= 0.84f; if (VZ.row_hits[t][r] != rows_seen[t][r]) { rows_seen[t][r] = VZ.row_hits[t][r]; SIG.row[t][r] = 1.0f; } }
  }
  if (SIG.bass - prev_bass > 0.06f && SIG.bass > slow_bass * 1.05f) kick = 1;
  prev_bass = SIG.bass;
  SIG.kick = kick > 0 ? 1.0f : SIG.kick * 0.84f;
  SIG.level = VZ.level; SIG.build = VZ.build; SIG.trick = REQ.trick;
  SIG.beat = VZ.tickf / (float)PPQ; SIG.beat -= (float)(int)(SIG.beat / 4096.0f) * 4096.0f;
  SIG.touch_t *= 0.96f; SIG.touch_d *= 0.9f;
  SIG.t += 1.0f / 60.0f;
  SIG.mt += (clampf(SIG.level * 5.0f, 0, 1.4f) + SIG.kick * 1.2f) / 60.0f;
  for (int t = 0; t < NT; t++) SIG.tt[t] += clampf(SIG.env[t] * 300.0f, 0, 1) / 60.0f;   /* real time while the track sounds (a rate shows true), stopped in silence */
}

/* ---- the canvas, the palettes ----------------------------------------------------------------------------------- */
#define CW 240
#define CH 135
static float CR[CH][CW], CG[CH][CW], CB[CH][CW];
static float T2R[CH][CW], T2G[CH][CW], T2B[CH][CW];

const char *const PAL_NAMES[NPAL] = { "NEON", "ACID", "EMBER", "ICE", "TABBY", "PRISM" };
static const float PAL[NPAL][4][3] = {   /* a + b cos(2 pi (c t + d)), per channel */
  { { 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f }, { 1.0f, 1.0f, 1.0f }, { 0.80f, 0.20f, 0.45f } },
  { { 0.5f, 0.5f, 0.3f }, { 0.5f, 0.5f, 0.3f }, { 1.0f, 1.0f, 0.5f }, { 0.30f, 0.10f, 0.60f } },
  { { 0.5f, 0.3f, 0.2f }, { 0.5f, 0.4f, 0.3f }, { 1.0f, 1.0f, 1.0f }, { 0.00f, 0.10f, 0.20f } },
  { { 0.3f, 0.5f, 0.6f }, { 0.3f, 0.4f, 0.4f }, { 1.0f, 1.0f, 1.0f }, { 0.60f, 0.65f, 0.70f } },
  { { 0.55f, 0.5f, 0.5f }, { 0.45f, 0.4f, 0.45f }, { 1.0f, 1.0f, 1.0f }, { 0.95f, 0.05f, 0.25f } },
  { { 0.5f, 0.5f, 0.5f }, { 0.5f, 0.5f, 0.5f }, { 2.0f, 1.0f, 0.0f }, { 0.50f, 0.20f, 0.25f } },
};
int viz_pal;
static inline void pal(float t, float *r, float *g, float *b)
{
  const float (*P)[3] = PAL[viz_pal];
  *r = P[0][0] + P[1][0] * vd_sin(P[2][0] * t + P[3][0] + 0.25f);
  *g = P[0][1] + P[1][1] * vd_sin(P[2][1] * t + P[3][1] + 0.25f);
  *b = P[0][2] + P[1][2] * vd_sin(P[2][2] * t + P[3][2] + 0.25f);
}
static inline void splat(float x, float y, float r, float g, float b)
{
  int ix = (int)x, iy = (int)y; if (ix < 0 || iy < 0 || ix >= CW - 1 || iy >= CH - 1) return;
  float fx = x - (float)ix, fy = y - (float)iy;
  float w00 = (1 - fx) * (1 - fy), w10 = fx * (1 - fy), w01 = (1 - fx) * fy, w11 = fx * fy;
  CR[iy][ix] += r * w00; CG[iy][ix] += g * w00; CB[iy][ix] += b * w00;
  CR[iy][ix + 1] += r * w10; CG[iy][ix + 1] += g * w10; CB[iy][ix + 1] += b * w10;
  CR[iy + 1][ix] += r * w01; CG[iy + 1][ix] += g * w01; CB[iy + 1][ix] += b * w01;
  CR[iy + 1][ix + 1] += r * w11; CG[iy + 1][ix + 1] += g * w11; CB[iy + 1][ix + 1] += b * w11;
}
static void cline(float x0, float y0, float x1, float y1, float r, float g, float b)
{
  float dx = x1 - x0, dy = y1 - y0, l = vd_sqrt(dx * dx + dy * dy); int n = (int)l + 1; if (n > 400) n = 400;
  for (int i = 0; i <= n; i++) { float k = (float)i / (float)n; splat(x0 + dx * k, y0 + dy * k, r, g, b); }
}
static void fade(float k) { for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) { CR[y][x] *= k; CG[y][x] *= k; CB[y][x] *= k; } }
static uint32_t vr = 0x51ED27u;
static inline float rndf(void) { vr ^= vr << 13; vr ^= vr >> 17; vr ^= vr << 5; return (float)(vr & 0xFFFF) / 65535.0f; }
static inline float fsin(float x) { return vd_sin(x); }
static inline float fcos(float x) { return vd_sin(x + 0.25f); }
static inline float absf(float x) { return x < 0 ? -x : x; }

/* ---- 0 WARP: the frame zooms into itself, turns, and the music is drawn into its middle ---------------------------- */
static float warp_rot;
static void a_warp(int mirror)
{
  float zoom = 0.965f - SIG.kick * 0.05f - SIG.build * 0.03f, rot = 0.004f + SIG.bass * 0.012f + SIG.touch_d * 0.002f;
  warp_rot += rot;
  float cs = fcos(rot) * zoom, sn = fsin(rot) * zoom, cx = CW * 0.5f, cy = CH * 0.5f;
  float shift = 0.002f + SIG.high * 0.01f, dec = 0.90f - SIG.level * 0.04f;
  for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
    float dx = (float)x - cx, dy = ((float)y - cy) * 1.0f;
    float sx = cx + dx * cs - dy * sn, sy = cy + dx * sn + dy * cs;
    int ix = (int)sx, iy = (int)sy;
    if (ix < 0 || iy < 0 || ix >= CW - 1 || iy >= CH - 1) { T2R[y][x] = T2G[y][x] = T2B[y][x] = 0; continue; }
    float fx = sx - (float)ix, fy = sy - (float)iy;
    #define BL(A) ((A[iy][ix] * (1 - fx) + A[iy][ix + 1] * fx) * (1 - fy) + (A[iy + 1][ix] * (1 - fx) + A[iy + 1][ix + 1] * fx) * fy)
    float r = BL(CR), g = BL(CG), b = BL(CB);
    #undef BL
    T2R[y][x] = (r * (1 - shift) + g * shift) * dec; T2G[y][x] = (g * (1 - shift) + b * shift) * dec; T2B[y][x] = (b * (1 - shift) + r * shift) * dec;
  }
  for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) { CR[y][x] = T2R[y][x]; CG[y][x] = T2G[y][x]; CB[y][x] = T2B[y][x]; }
  /* the spectrum as a ring, every band a spoke */
  int sym = mirror ? 1 : 2;
  int MN = 3 + (SIG.note[0] + SIG.note[3]) % 5; if (SIG.trick >> TR_TWIST_BREAK & 1) MN = 2;
  for (int b = 0; b < 32; b++) {
    float v = SIG.band[b]; if (v < 0.08f) continue;
    float r, g, bl; pal((float)b / 32.0f + SIG.mt * 0.05f + SIG.centroid * 0.5f, &r, &g, &bl);
    for (int s = 0; s < sym; s++) {
      float a = mirror ? (float)b / 32.0f / (float)MN + warp_rot * 0.02f : (float)b / 64.0f + (float)s * 0.5f + warp_rot * 0.1f;
      float r0 = 6.0f + SIG.kick * 8.0f, r1 = r0 + v * (mirror ? 55.0f : 30.0f), k = mirror ? 0.16f : 0.22f;
      cline(cx + fcos(a) * r0 * 1.4f, cy + fsin(a) * r0, cx + fcos(a) * r1 * 1.4f, cy + fsin(a) * r1, r * v * k, g * v * k, bl * v * k);
    }
  }
  /* sparks from the top */
  int ns = (int)(SIG.high * 18.0f);
  for (int i = 0; i < ns; i++) { float a = rndf(), d = 10.0f + rndf() * 40.0f; float r, g, b; pal(rndf(), &r, &g, &b); splat(cx + fcos(a) * d * 1.6f, cy + fsin(a) * d, r, g, b); }
  for (int t = 0; t < NT; t++) if (SIG.hit[t] > 0.95f) { float r, g, b; pal((float)t / 8.0f, &r, &g, &b); float a = (float)SIG.note[t] / 24.0f; for (int k = 0; k < 12; k++) splat(cx + fcos(a + (float)k / 12.0f) * 20.0f, cy + fsin(a + (float)k / 12.0f) * 14.0f, r * 0.8f, g * 0.8f, b * 0.8f); }
  if (mirror) {                                       /* 6 MIRROR: folded into N wedges (N from the last note) */
    int N = MN;
    float seg = 1.0f / (float)N;
    for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
      float dx = ((float)x - cx) / 1.4f, dy = (float)y - cy;
      float r = vd_sqrt(dx * dx + dy * dy);
      /* the angle in turns, from a fast atan2 */
      float ax = absf(dx), ay = absf(dy), mn = ax < ay ? ax : ay, mx = ax > ay ? ax : ay, q = mn / (mx + 1e-6f), s = q * q;
      float at = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * q + q;
      if (ay > ax) at = 1.5707963f - at; if (dx < 0) at = 3.14159265f - at; if (dy < 0) at = -at;
      float turn = at / 6.2831853f + 0.5f;
      float k = turn - (float)(int)(turn / seg) * seg; if (((int)(turn / seg)) & 1) k = seg - k;
      float a2 = k + warp_rot * 0.02f;
      int sx = (int)(cx + fcos(a2) * r * 1.4f), sy = (int)(cy + fsin(a2) * r);
      if (sx < 0) sx = 0; if (sy < 0) sy = 0; if (sx >= CW) sx = CW - 1; if (sy >= CH) sy = CH - 1;
      T2R[y][x] = CR[sy][sx]; T2G[y][x] = CG[sy][sx]; T2B[y][x] = CB[sy][sx];
    }
    for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) { CR[y][x] = T2R[y][x] * 0.9f; CG[y][x] = T2G[y][x] * 0.9f; CB[y][x] = T2B[y][x] * 0.9f; }
  }
}

/* ---- 1 SKIN: Gray-Scott reaction-diffusion; the notes seed it, the filter moves feed and kill, FREEZE stops it ---- */
static float RU[CH][CW], RV[CH][CW], RU2[CH][CW], RV2[CH][CW]; static int rd_init;
static void a_skin(void)
{
  if (!rd_init) { for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) { RU[y][x] = 1; RV[y][x] = 0; }
    for (int k = 0; k < 40; k++) { int sx = (int)(rndf() * (CW - 8)) + 4, sy = (int)(rndf() * (CH - 8)) + 4; for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { RV[sy + y][sx + x] = 0.5f; RU[sy + y][sx + x] = 0.25f; } }
    rd_init = 1; }
  /* every sounding track paints where its point travels (its note sets the path), a hit paints a blot */
  for (int t = 0; t < NT; t++) if (SIG.env[t] > 0.05f || SIG.hit[t] > 0.95f) {
    float a = SIG.mt * (0.05f + 0.01f * (float)t) + (float)SIG.note[t] / 24.0f + (float)t / 8.0f;
    int sx = (int)(CW * 0.5f + fcos(a) * (30.0f + 60.0f * fsin(SIG.mt * 0.03f + (float)t))), sy = (int)(CH * 0.5f + fsin(a * 1.7f) * 50.0f);
    int rr = SIG.hit[t] > 0.95f ? 4 : 1;
    for (int y = -rr; y <= rr; y++) for (int x = -rr; x <= rr; x++) { int yy = sy + y, xx = sx + x; if (yy >= 0 && yy < CH && xx >= 0 && xx < CW) { RV[yy][xx] = 0.5f; RU[yy][xx] = 0.25f; } }
  }
  if (SIG.kick > 0.95f) { float rad = 12.0f + rndf() * 40.0f; for (int k = 0; k < 64; k++) { float a = (float)k / 64.0f; int xx = (int)(CW * 0.5f + fcos(a) * rad * 1.6f), yy = (int)(CH * 0.5f + fsin(a) * rad);
      if (yy >= 0 && yy < CH && xx >= 0 && xx < CW) { RV[yy][xx] = 0.6f; RU[yy][xx] = 0.2f; } } }
  { static float drift; drift += 0.3f + SIG.bass * 1.5f;            /* the skin slides, faster with the bass */
    while (drift >= 1) { drift -= 1; int dir = ((int)(SIG.mt * 0.1f)) & 3;
      for (int y = 0; y < CH; y++) { float u0, v0;
        if (dir & 1) { u0 = RU[y][CW - 1]; v0 = RV[y][CW - 1]; for (int x = CW - 1; x > 0; x--) { RU[y][x] = RU[y][x - 1]; RV[y][x] = RV[y][x - 1]; } RU[y][0] = u0; RV[y][0] = v0; }
        else { u0 = RU[y][0]; v0 = RV[y][0]; for (int x = 0; x < CW - 1; x++) { RU[y][x] = RU[y][x + 1]; RV[y][x] = RV[y][x + 1]; } RU[y][CW - 1] = u0; RV[y][CW - 1] = v0; } } } }
  /* the music keeps it alive: loud, it spreads; quiet, the kill wins and it shrinks back to what the notes paint */
  float f = 0.026f + SIG.mid * 0.008f, k = 0.0655f - clampf(SIG.level * 1.5f, 0, 1) * 0.0075f + SIG.high * 0.002f;
  if (SIG.touch_t > 0.1f && (SIG.touch == VT_FILTER)) { f = 0.018f + SIG.touch_v * 0.04f; k = 0.050f + SIG.touch_v * 0.015f; }
  int frozen = (SIG.trick >> TR_FREEZE & 1) || (SIG.trick >> TR_FREEZE_ALL & 1);
  int iters = frozen ? 0 : 6 + (int)(SIG.kick * 6.0f);
  for (int it = 0; it < iters; it++) {
    for (int y = 0; y < CH; y++) { int ym = y ? y - 1 : CH - 1, yp = y < CH - 1 ? y + 1 : 0;
      for (int x = 0; x < CW; x++) { int xm = x ? x - 1 : CW - 1, xp = x < CW - 1 ? x + 1 : 0;
        float u = RU[y][x], v = RV[y][x];
        float lu = RU[ym][x] + RU[yp][x] + RU[y][xm] + RU[y][xp] - 4 * u, lv = RV[ym][x] + RV[yp][x] + RV[y][xm] + RV[y][xp] - 4 * v;
        float uvv = u * v * v;
        RU2[y][x] = u + (0.16f * lu - uvv + f * (1 - u)); RV2[y][x] = v + (0.08f * lv + uvv - (f + k) * v);
      } }
    for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) { RU[y][x] = RU2[y][x]; RV[y][x] = clampf(RV2[y][x], 0, 1); }
  }
  for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
    float v = RV[y][x] * 3.0f; if (v > 1) v = 1;
    int xp = x < CW - 1 ? x + 1 : x, yp = y < CH - 1 ? y + 1 : y;
    float gr = absf(RV[y][xp] - RV[y][x]) + absf(RV[yp][x] - RV[y][x]);          /* the edges of the cells shine */
    float r, g, b; pal(v * 0.7f + SIG.centroid * 0.3f + SIG.mt * 0.02f, &r, &g, &b);
    float l = v * (0.15f + SIG.kick * 0.6f) + clampf(gr * 12.0f, 0, 1) * (0.25f + SIG.level * 0.9f + SIG.kick * 1.2f);
    CR[y][x] = r * l; CG[y][x] = g * l; CB[y][x] = b * l;
  }
}

/* ---- 2 SMOKE: stable fluids on 64 x 36; a turned knob stirs it its way, the kick blows from the middle -------------- */
#define FW 64
#define FH 36
static float VXf[FH][FW], VYf[FH][FW], VX0[FH][FW], VY0[FH][FW], DR[FH][FW], DG[FH][FW], DB[FH][FW], D0[FH][FW], PP[FH][FW], DV[FH][FW];
static float samp(float A[FH][FW], float x, float y)
{
  if (x < 0) x = 0; if (y < 0) y = 0; if (x > FW - 1.001f) x = FW - 1.001f; if (y > FH - 1.001f) y = FH - 1.001f;
  int ix = (int)x, iy = (int)y; float fx = x - (float)ix, fy = y - (float)iy;
  return (A[iy][ix] * (1 - fx) + A[iy][ix + 1] * fx) * (1 - fy) + (A[iy + 1][ix] * (1 - fx) + A[iy + 1][ix + 1] * fx) * fy;
}
static void advect(float D[FH][FW], float S[FH][FW], float dt)
{
  for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) D[y][x] = samp(S, (float)x - VXf[y][x] * dt, (float)y - VYf[y][x] * dt);
}
static void a_smoke(void)
{
  float dt = 1.0f;
  /* forces */
  float cx = FW * 0.5f, cy = FH * 0.5f;
  if (SIG.bass > 0.05f) for (int y = 2; y < FH - 2; y++) for (int x = 2; x < FW - 2; x++) { float dx = (float)x - cx, dy = (float)y - cy; VXf[y][x] += -dy * SIG.bass * 0.012f; VYf[y][x] += dx * SIG.bass * 0.012f; }
  if (SIG.kick > 0.6f) for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) { float dx = (float)x - cx, dy = (float)y - cy, d = vd_sqrt(dx * dx + dy * dy) + 1; float s = 1.2f / d * (d < 14 ? 1 : 0); VXf[y][x] += dx * s; VYf[y][x] += dy * s; }
  if (absf(SIG.touch_d) > 0.02f) for (int y = 8; y < FH - 8; y++) for (int x = 10; x < FW - 10; x++) { float dx = (float)x - cx, dy = (float)y - cy; VXf[y][x] += -dy * SIG.touch_d * 0.02f; VYf[y][x] += dx * SIG.touch_d * 0.02f; }
  for (int t = 0; t < NT; t++) if (SIG.hit[t] > 0.95f || SIG.env[t] > 0.03f) {
    float a = (float)t / 8.0f + SIG.mt * (0.08f + 0.02f * (float)t), px = cx + fcos(a) * (12.0f + 10.0f * fsin(SIG.mt * 0.05f + (float)t)), py = cy + fsin(a) * 11.0f;
    float r, g, b; pal((float)t / 8.0f + SIG.mt * 0.01f, &r, &g, &b);
    float am = SIG.env[t] * 1.4f + (SIG.hit[t] > 0.95f ? 1.2f : 0);
    for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) { int yy = (int)py + y, xx = (int)px + x; if (yy < 1 || xx < 1 || yy >= FH - 1 || xx >= FW - 1) continue;
      DR[yy][xx] += r * am * 0.7f; DG[yy][xx] += g * am * 0.7f; DB[yy][xx] += b * am * 0.7f; VXf[yy][xx] += fcos(a + 0.25f) * am * 1.6f; VYf[yy][xx] += fsin(a + 0.25f) * am * 1.6f; }
  }
  /* advect the velocity, project (divergence free), advect the dye */
  for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) { VX0[y][x] = VXf[y][x]; VY0[y][x] = VYf[y][x]; }
  advect(VXf, VX0, dt); advect(VYf, VY0, dt);
  for (int y = 1; y < FH - 1; y++) for (int x = 1; x < FW - 1; x++) { DV[y][x] = -0.5f * (VXf[y][x + 1] - VXf[y][x - 1] + VYf[y + 1][x] - VYf[y - 1][x]); PP[y][x] = 0; }
  for (int it = 0; it < 12; it++) for (int y = 1; y < FH - 1; y++) for (int x = 1; x < FW - 1; x++) PP[y][x] = (DV[y][x] + PP[y][x - 1] + PP[y][x + 1] + PP[y - 1][x] + PP[y + 1][x]) * 0.25f;
  float visc = 0.985f - SONG.master[M_REV_SIZE] * 0.03f;
  for (int y = 1; y < FH - 1; y++) for (int x = 1; x < FW - 1; x++) { VXf[y][x] = (VXf[y][x] - 0.5f * (PP[y][x + 1] - PP[y][x - 1])) * visc; VYf[y][x] = (VYf[y][x] - 0.5f * (PP[y + 1][x] - PP[y - 1][x])) * visc; }
  for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) D0[y][x] = DR[y][x]; advect(DR, D0, dt);
  for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) D0[y][x] = DG[y][x]; advect(DG, D0, dt);
  for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) D0[y][x] = DB[y][x]; advect(DB, D0, dt);
  for (int y = 0; y < FH; y++) for (int x = 0; x < FW; x++) { DR[y][x] *= 0.975f; DG[y][x] *= 0.975f; DB[y][x] *= 0.975f; }
  for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
    float fx = (float)x * (FW - 1) / (float)CW, fy = (float)y * (FH - 1) / (float)CH;
    float r = samp(DR, fx, fy), g = samp(DG, fx, fy), b = samp(DB, fx, fy);
    CR[y][x] = r * (0.6f + r) * 2.4f; CG[y][x] = g * (0.6f + g) * 2.4f; CB[y][x] = b * (0.6f + b) * 2.4f;
  }
}

/* ---- 3 SWARM: a flock per track; loudness is speed, notes are births, GATE scatters, FREEZE crystallizes ------------ */
#define NB 192
typedef struct { float x, y, vx, vy; int t; } boid;
static boid BD[NB]; static int bd_init;
static void a_swarm(void)
{
  if (!bd_init) { for (int i = 0; i < NB; i++) { BD[i].x = rndf() * CW; BD[i].y = rndf() * CH; BD[i].vx = rndf() - 0.5f; BD[i].vy = rndf() - 0.5f; BD[i].t = i % NT; } bd_init = 1; }
  int frozen = (SIG.trick >> TR_FREEZE & 1) || (SIG.trick >> TR_FREEZE_ALL & 1);
  int gate = (SIG.trick >> TR_GATE1 & 15) != 0;
  fade(frozen ? 0.97f : 0.86f);
  for (int i = 0; i < NB; i++) {
    boid *b = &BD[i];
    if (frozen) continue;
    float cx = 0, cy = 0, ax = 0, ay = 0, sx = 0, sy = 0; int n = 0;
    for (int j = 0; j < NB; j += 2) {
      if (j == i) continue; boid *o = &BD[j];
      float dx = o->x - b->x, dy = o->y - b->y, d2 = dx * dx + dy * dy;
      if (d2 > 400) continue;
      if (o->t == b->t) { cx += o->x; cy += o->y; ax += o->vx; ay += o->vy; n++; }
      if (d2 < 25) { sx -= dx; sy -= dy; }
    }
    if (n) { b->vx += (cx / (float)n - b->x) * 0.004f + (ax / (float)n - b->vx) * 0.05f; b->vy += (cy / (float)n - b->y) * 0.004f + (ay / (float)n - b->vy) * 0.05f; }
    b->vx += sx * 0.05f; b->vy += sy * 0.05f;
    /* each flock is pulled to its own place, which circles */
    float ha = (float)b->t * 0.785f + SIG.mt * (0.15f + SIG.bass * 0.3f), hr = 0.55f + SIG.bass * 0.5f + SIG.env[b->t] * 0.3f;
    float hx = CW * 0.5f + fcos(ha) * 70.0f * hr, hy = CH * 0.5f + fsin(ha) * 40.0f * hr;
    b->vx += (hx - b->x) * 0.002f; b->vy += (hy - b->y) * 0.002f;
    if (SIG.kick > 0.6f) { float dx = b->x - CW * 0.5f, dy = b->y - CH * 0.5f, d = vd_sqrt(dx * dx + dy * dy) + 1.0f; b->vx += dx / d * SIG.kick * 0.8f; b->vy += dy / d * SIG.kick * 0.8f; }   /* the kick blows them out */
    if (SIG.hit[b->t] > 0.95f) { b->vx += (rndf() - 0.5f) * 3.0f; b->vy += (rndf() - 0.5f) * 3.0f; }
    if (gate && SIG.kick > 0.9f) { b->vx *= -1.5f; b->vy *= 1.5f; }
    float sp = vd_sqrt(b->vx * b->vx + b->vy * b->vy) + 1e-6f, mx = 1.0f + SIG.env[b->t] * 3.5f + SIG.kick * 2.0f;
    if (sp > mx) { b->vx *= mx / sp; b->vy *= mx / sp; }
    if (sp < 0.7f) { b->vx *= 0.7f / sp; b->vy *= 0.7f / sp; }
    b->x += b->vx; b->y += b->vy;
    if (b->x < 0) b->x += CW; if (b->x >= CW) b->x -= CW; if (b->y < 0) b->y += CH; if (b->y >= CH) b->y -= CH;
  }
  for (int i = 0; i < NB; i++) {
    boid *b = &BD[i]; float r, g, bl; pal((float)b->t / 8.0f, &r, &g, &bl);
    float l = 0.5f + SIG.env[b->t] + SIG.hit[b->t];
    if (frozen) { for (int k = -2; k <= 2; k++) { splat(b->x + (float)k, b->y, 0.5f, 0.7f, 1.0f); splat(b->x, b->y + (float)k, 0.5f, 0.7f, 1.0f); } }
    else for (int k = 0; k < 4; k++) { float f = 1.0f - (float)k * 0.22f; splat(b->x - b->vx * (float)k, b->y - b->vy * (float)k, r * l * f, g * l * f, bl * l * f); }
  }
}

/* ---- 4 SILK: a Clifford attractor; its four numbers ride the LFOs and the macros ------------------------------------ */
static float ax_, ay_;
static void a_silk(void)
{
  fade(0.86f);
  int t = UI.track;
  /* it travels on its own too: four slow drifts that never line up, so the shape keeps folding into new ones */
  float tt = SIG.mt;
  float a = -1.4f + LFOV[t][0] * 0.3f + SONG.trk[t].p[SL_MAC0] * 0.6f + SIG.bass * 0.2f + fsin(tt * 0.23f) * 0.18f;
  float b = 1.6f + LFOV[t][1] * 0.3f + SONG.trk[t].p[SL_MAC0 + 1] * 0.5f + fsin(tt * 0.17f + 1.3f) * 0.15f;
  float c = 1.0f + SONG.trk[t].p[SL_MAC0 + 2] * 0.8f + fsin(SIG.mt * 0.01f) * 0.3f;
  float d = 0.7f + SONG.trk[t].p[SL_MAC0 + 3] * 0.6f + SIG.kick * 0.15f + fsin(tt * 0.31f + 2.1f) * 0.12f;
  static float rot; rot += 0.004f + SIG.bass * 0.01f + SIG.kick * 0.02f;   /* and it turns, faster when the low end pushes */
  float cr = fcos(rot), sr = fsin(rot), zoom = 1.0f + SIG.kick * 0.12f;
  float r, g, bl; pal(SIG.centroid + SIG.mt * 0.01f, &r, &g, &bl);
  float k = 0.05f + SIG.level * 0.08f;
  for (int i = 0; i < 9000; i++) {
    float nx = fsin(a * ay_ / 6.2831853f) + c * fcos(a * ax_ / 6.2831853f);
    float ny = fsin(b * ax_ / 6.2831853f) + d * fcos(b * ay_ / 6.2831853f);
    ax_ = nx; ay_ = ny;
    float qx = (nx * cr - ny * sr) * zoom, qy = (nx * sr + ny * cr) * zoom;
    float px = CW * 0.5f + qx * 36.0f, py = CH * 0.5f + qy * 24.0f;
    float h = (float)i / 9000.0f; float rr, gg, bb; pal(h * 0.3f + SIG.centroid, &rr, &gg, &bb);
    splat(px, py, (r + rr) * k, (g + gg) * k, (bl + bb) * k);
  }
}

/* ---- 5 JULIA: c walks a circle in time with the beat, the bass opens it, TWIST throws it -------------------------- */
static float jc_jump;
static void a_julia(void)
{
  if ((SIG.trick >> TR_UP & 1) || (SIG.trick >> TR_DOWN & 1) || (SIG.trick >> TR_ALT & 1)) jc_jump += 0.05f;
  float ang = SIG.beat / 16.0f + jc_jump, rad = 0.7885f + SIG.bass * 0.03f - SIG.kick * 0.02f;
  float cr = rad * fcos(ang), ci = rad * fsin(ang);
  const int JW = CW, JH = CH; int maxi = 26;
  for (int y = 0; y < JH; y++) for (int x = 0; x < JW; x++) {
    float zr = ((float)x - JW * 0.5f) / (JW * 0.3f), zi = ((float)y - JH * 0.5f) / (JH * 0.5f);
    int i = 0; float m = 0;
    for (; i < maxi; i++) { float r2 = zr * zr, i2 = zi * zi; m = r2 + i2; if (m > 4) break; zi = 2 * zr * zi + ci; zr = r2 - i2 + cr; }
    float v = i >= maxi ? 0 : ((float)i + 1 - vd_log2(vd_log2(m + 1.0001f) + 1e-4f) * 0.5f) / (float)maxi;
    float r, g, b; pal(v * 1.5f + SIG.mt * 0.03f, &r, &g, &b);
    float l = clampf(v * 1.6f, 0, 1) * (0.6f + SIG.level * 0.5f);
    CR[y][x] = r * l; CG[y][x] = g * l; CB[y][x] = b * l;
  }
}

/* ---- 7 SCOPE: the stereo picture, X = left, Y = right turned 45 degrees, with afterglow ------------------------------ */
static void a_scope(void)
{
  static float sc_gain = 4.0f;
  fade(0.78f - SIG.kick * 0.2f);
  uint32_t w = VZ.ring_w;
  float pk = 1e-4f;
  for (int i = 0; i < 1024; i++) { uint32_t k = (w - 1024 + (uint32_t)i) & (VZN - 1); float a = absf(VZ.ringL[k]) + absf(VZ.ringR[k]); if (a > pk) pk = a; }
  static float sc_rot; sc_rot += 0.002f + SIG.bass * 0.01f;
  float sc_c = fcos(sc_rot), sc_s = fsin(sc_rot);
  int sc_lag = 12 + (SIG.note[1] * 7 + SIG.note[3] * 3) % 60;
  float want = 0.9f / pk; sc_gain += (want - sc_gain) * (want < sc_gain ? 0.5f : 0.05f);
  float px = 0, py = 0, r, g, b;
  for (int i = 0; i < 1024; i++) {
    uint32_t k = (w - 1024 + (uint32_t)i) & (VZN - 1);
    uint32_t k2 = (k - (uint32_t)sc_lag) & (VZN - 1);
    float m = (VZ.ringL[k] + VZ.ringR[k]) * sc_gain * 0.5f, m2 = (VZ.ringL[k2] + VZ.ringR[k2]) * sc_gain * 0.5f, sd = (VZ.ringL[k] - VZ.ringR[k]) * sc_gain;
    float u = m + sd * 0.5f, v = m2;                  /* the sound against itself a moment ago: loops, knots, flowers */
    float x = CW * 0.5f + (u * sc_c - v * sc_s) * 62.0f, y = CH * 0.5f - (u * sc_s + v * sc_c) * 56.0f;
    pal((float)i / 1024.0f * 0.5f + SIG.centroid + SIG.mt * 0.02f, &r, &g, &b);
    if (i) cline(px, py, x, y, r * 0.35f, g * 0.35f, b * 0.35f);
    px = x; py = y;
  }
  /* and the same, mirrored, faint: a butterfly */
  for (int i = 0; i < 1024; i += 2) { uint32_t k = (w - 1024 + (uint32_t)i) & (VZN - 1), k2 = (k - (uint32_t)sc_lag) & (VZN - 1);
    float u = (VZ.ringL[k] + VZ.ringR[k]) * sc_gain * 0.5f, v = (VZ.ringL[k2] + VZ.ringR[k2]) * sc_gain * 0.5f;
    splat(CW * 0.5f - (u * sc_c - v * sc_s) * 62.0f, CH * 0.5f - (u * sc_s + v * sc_c) * 56.0f, 0.12f, 0.08f, 0.22f); }
}

/* ---- 8 TERRAIN: the spectrum as mountains that come towards you ----------------------------------------------------- */
#define TR_ROWS 40
static float TER[TR_ROWS][48]; static int ter_w;
static void a_terrain(void)
{
  for (int i = 0; i < CH; i++) for (int x = 0; x < CW; x++) { CR[i][x] = CG[i][x] = CB[i][x] = 0; }
  for (int b = 0; b < 48; b++) { int s = (int)(vd_exp2((float)b / 48.0f * 7.8f)); TER[ter_w][b] = SIG.spec[s < 255 ? s : 255]; }
  float hor = CH * 0.22f;
  for (int k = TR_ROWS - 1; k >= 0; k--) {                 /* far to near: each ridge hides what is behind it */
    int row = (ter_w - k + TR_ROWS) % TR_ROWS;
    float z = 1.0f + (float)k * 0.11f, py0 = hor + 100.0f / z;
    float r, g, bl; pal((float)k / TR_ROWS * 0.6f + SIG.centroid * 0.4f + SIG.mt * 0.01f, &r, &g, &bl);
    float l = (1.0f - (float)k / TR_ROWS) * (0.7f + SIG.kick * 0.5f);
    float lx = 0, ly = 0;
    for (int b = 0; b < 48; b++) {
      float e = (float)b / 47.0f; e = 1.0f - (2 * e - 1) * (2 * e - 1);   /* the middle stands up, the sides lie down */
      float hgt = TER[row][b] * (0.3f + 0.7f * e);
      float xx = ((float)b - 23.5f) * 7.0f / z + CW * 0.5f, yy = py0 - hgt * hgt * 80.0f / z;
      if (b) {
        int x0 = (int)lx, x1 = (int)xx;
        for (int x = x0 < 0 ? 0 : x0; x <= x1 && x < CW; x++) {
          float f = x1 > x0 ? (float)(x - x0) / (float)(x1 - x0) : 0; int yt = (int)(ly + (yy - ly) * f) + 1;
          for (int y = yt < 0 ? 0 : yt; y < CH && y < (int)py0 + 30; y++) { CR[y][x] = CG[y][x] = CB[y][x] = 0; }
        }
        cline(lx, ly, xx, yy, r * l, g * l, bl * l);
      }
      lx = xx; ly = yy;
    }
  }
  /* the sun: the kick */
  float sr_ = 10.0f + SIG.bass * 14.0f + SIG.kick * 6.0f;
  for (int y = 0; y < (int)hor + 4; y++) for (int x = 0; x < CW; x++) { float dx = (float)x - CW * 0.5f, dy = ((float)y - hor) * 1.6f, d = vd_sqrt(dx * dx + dy * dy);
    if (d < sr_ && CR[y][x] < 0.01f && ((y / 2) & 1 || d < sr_ * 0.6f)) { float r, g, b; pal(0.9f + (float)y / CH, &r, &g, &b); CR[y][x] = r * 0.7f; CG[y][x] = g * 0.5f; CB[y][x] = b * 0.6f; } }
  ter_w = (ter_w + 1) % TR_ROWS;
}

/* ---- 9 CELLS: eight cells, one per track; loud tracks grow, hits flash ----------------------------------------------- */
static void a_cells(void)
{
  float sx[NT], sy[NT], wt[NT], cr[NT], cg[NT], cb[NT];
  for (int t = 0; t < NT; t++) {
    float a = (float)t / 8.0f + SIG.mt * (0.01f + 0.004f * (float)t);
    sx[t] = CW * 0.5f + fcos(a) * (40.0f + 30.0f * fsin(SIG.mt * 0.013f + (float)t)); sy[t] = CH * 0.5f + fsin(a * 1.3f) * 40.0f;
    wt[t] = 1.0f + SIG.env[t] * 1.2f + SIG.hit[t] * 0.4f;
    pal((float)t / 8.0f, &cr[t], &cg[t], &cb[t]);
  }
  for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
    float best = 1e9f, sec = 1e9f; int bi = 0;
    for (int t = 0; t < NT; t++) { float dx = (float)x - sx[t], dy = (float)y - sy[t], d = (dx * dx + dy * dy) / (wt[t] * wt[t]); if (d < best) { sec = best; best = d; bi = t; } else if (d < sec) sec = d; }
    float gap = vd_sqrt(sec) - vd_sqrt(best);
    float edge = clampf(1.0f - gap * 1.2f, 0, 1); edge *= edge * edge;
    float d = vd_sqrt(best) / 60.0f, core = clampf(1.0f - d, 0, 1);
    float l = core * core * (0.08f + SIG.env[bi] * 0.5f + SIG.hit[bi] * 0.8f);
    float e = edge * (0.5f + SIG.hit[bi]);
    CR[y][x] = cr[bi] * (l + e); CG[y][x] = cg[bi] * (l + e); CB[y][x] = cb[bi] * (l + e);
  }
}

/* ---- 10 VINE: a plant that grows a segment with every note; chance branches it, velocity is the length ------------ */
#define NSEG 900
typedef struct { float x0, y0, x1, y1, life; int t; } seg;
static seg VS[NSEG]; static int vs_n, vs_w; static float tipx[NT], tipy[NT], tipa[NT]; static int tip_init;
static void a_vine(void)
{
  fade(0.6f);
  if (!tip_init) { for (int t = 0; t < NT; t++) { tipx[t] = 20.0f + (float)t * 28.0f; tipy[t] = CH - 2; tipa[t] = 0.25f; } tip_init = 1; }
  for (int t = 0; t < NT; t++) if (SIG.hit[t] > 0.95f || (SIG.env[t] > 0.08f && rndf() < 0.2f + SIG.env[t] * 0.6f)) {
    int branch = (SIG.note[t] + SIG.nhits) % 4 == 0;
    float len = 3.0f + SIG.env[t] * 6.0f + SIG.hit[t] * 3.0f;
    tipa[t] += ((float)(SIG.note[t] % 7) - 3.0f) * 0.015f + (rndf() - 0.5f) * 0.12f + (0.25f - tipa[t]) * 0.15f; tipa[t] = clampf(tipa[t], 0.05f, 0.45f);
    float nx = tipx[t] + fcos(tipa[t]) * len, ny = tipy[t] - fsin(tipa[t]) * len;
    seg *s = &VS[vs_w]; s->x0 = tipx[t]; s->y0 = tipy[t]; s->x1 = nx; s->y1 = ny; s->life = 1; s->t = t; vs_w = (vs_w + 1) % NSEG; if (vs_n < NSEG) vs_n++;
    if (branch) { seg *q = &VS[vs_w]; q->x0 = nx; q->y0 = ny; q->x1 = nx + fcos(tipa[t] + 0.12f) * len * 0.7f; q->y1 = ny - fsin(tipa[t] + 0.12f) * len * 0.7f; q->life = 1; q->t = t; vs_w = (vs_w + 1) % NSEG; if (vs_n < NSEG) vs_n++; }
    tipx[t] = nx; tipy[t] = ny;
    if (ny < 6 + (float)((t * 37) % 40) || nx < 2 || nx > CW - 2) { tipx[t] = 20.0f + (float)t * 28.0f + (rndf() - 0.5f) * 10.0f; tipy[t] = CH - 2; tipa[t] = 0.25f; }
  }
  for (int i = 0; i < vs_n; i++) {
    seg *s = &VS[i]; float r, g, b; pal((float)s->t / 8.0f + 0.1f, &r, &g, &b);
    float l = s->life * (0.5f + SIG.env[s->t] * 1.5f);
    float sw0 = fsin(SIG.mt * 1.1f + s->y0 * 0.03f) * (CH - s->y0) * (0.05f + SIG.bass * 0.14f), sw1 = fsin(SIG.mt * 1.1f + s->y1 * 0.03f) * (CH - s->y1) * (0.05f + SIG.bass * 0.14f);
    cline(s->x0 + sw0, s->y0, s->x1 + sw1, s->y1, r * l * 0.8f, g * l * 0.8f, b * l * 0.8f);
    cline(s->x0 + sw0 + 1, s->y0, s->x1 + sw1 + 1, s->y1, r * l * 0.4f, g * l * 0.4f, b * l * 0.4f);
    if (s->life > 0.98f) for (int k = 0; k < 16; k++) splat(s->x1 + sw1 + (rndf() - 0.5f) * 9, s->y1 + (rndf() - 0.5f) * 9, r, g, b);
    if (SIG.hit[s->t] > 0.9f && (i & 7) == 0) { float a = rndf() * 6.283f; splat(s->x1 + sw1 + fcos(a) * 5, s->y1 + fsin(a) * 5, r * 1.5f, g * 1.5f, b * 1.5f); }   /* the track's hit lights its vine */
    s->life *= 0.998f;
  }
}

/* ---- the run ---------------------------------------------------------------------------------------------------- */
const char *const VIZ_NAMES[NVIZ] = { "WARP", "SKIN", "SMOKE", "SWARM", "SILK", "JULIA", "MIRROR", "SCOPE", "TERRAIN", "CELLS", "VINE" };
int viz_mode, viz_auto = 1, viz_show;
int viz_pal_auto = 1; static int pal_n;
void viz_step(int d)
{
  if (CALM) { io_set(IO_LIGHT, OWN_SONG ? LIGHT_ON : LIGHT_DEMOS); viz_auto = d > 0; if (d < 0) viz_mode = NVIZ - 1; return; }
  if (viz_auto ? d < 0 : d > 0 && viz_mode == NVIZ - 1) { io_set(IO_LIGHT, OWN_SONG ? LIGHT_DEMOS : LIGHT_OFF); return; }       /* between the last one and AUTO: OFF */
  if (!viz_auto && d < 0 && viz_mode == 0) { viz_auto = 1; return; }
  viz_auto = 0; viz_mode = (viz_mode + (d > 0 ? 1 : NVIZ - 1)) % NVIZ;
}
void viz_pal_step(int d)
{
  if (viz_pal_auto) { viz_pal_auto = 0; pal_n = 0; }
  pal_n += d > 0 ? 1 : -1;
  if (pal_n > NPAL || pal_n < -NPAL) { viz_pal_auto = 1; return; }
  viz_pal = (viz_pal + (d > 0 ? 1 : NPAL - 1)) % NPAL;
}
void viz_pal_label(char *b) { for (const char *s = PAL_NAMES[viz_pal]; *s; s++) *b++ = *s; if (viz_pal_auto) for (const char *s = ", AUTO"; *s; s++) *b++ = *s; *b = 0; }
static uint32_t viz_ran = 0xFFFFFFFFu; static int last_scene = -1; static uint32_t last_drops;
void viz_run(void)
{
  if (viz_ran == (uint32_t)UI.frame) return;
  viz_ran = (uint32_t)UI.frame;
  viz_frame();
  if (CALM && !viz_show) return;
  if (viz_auto && (VZ.scene != last_scene || VZ.drops != last_drops)) {   /* a new scene or a drop: the next picture */
    if (last_scene >= 0) viz_mode = (viz_mode + 1 + (int)(VZ.drops & 1)) % NVIZ;
    last_scene = VZ.scene; last_drops = VZ.drops;
  }
  if (viz_pal_auto && VZ.scene >= 0) viz_pal = VZ.scene % NPAL;          /* every scene its own colours */
  switch (viz_mode) {
  case 0: a_warp(0); break; case 1: a_skin(); break; case 2: a_smoke(); break; case 3: a_swarm(); break; case 4: a_silk(); break;
  case 5: a_julia(); break; case 6: a_warp(1); break; case 7: a_scope(); break; case 8: a_terrain(); break; case 9: a_cells(); break;
  default: a_vine(); break;
  }
}

/* ---- out to a picture: scaled, with a brightness ------------------------------------------------------------------- */
static inline uint16_t rgb565(float r, float g, float b)
{
  int R = (int)(r * 31.0f), G = (int)(g * 63.0f), B = (int)(b * 31.0f);
  if (R > 31) R = 31; if (G > 63) G = 63; if (B > 31) B = 31; if (R < 0) R = 0; if (G < 0) G = 0; if (B < 0) B = 0;
  return (uint16_t)(R << 11 | G << 5 | B);
}
void viz_blit(uint16_t *fb, int stride, int x0, int y0, int w, int h, float gain, uint32_t bg)
{
  /* the canvas is 240 x 135. The colour (soft knee, gain, background) is worked out once per canvas cell into bytes,
     then stretched with integer bilinear steps, one sample per 2 x 2 pixels (the stage is drawn on the audio thread) */
  static uint8_t QR[CH][CW], QG[CH][CW], QB[CH][CW]; static int cx_i[1280 / 2 + 2], cx_f[1280 / 2 + 2];
  float br = (float)(bg >> 16 & 255), bgc = (float)(bg >> 8 & 255), bb = (float)(bg & 255), g255 = gain * 255.0f;
  for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
    float r = CR[y][x], g = CG[y][x], b = CB[y][x];
    r = r / (1.0f + r * 0.6f) * 1.4f; g = g / (1.0f + g * 0.6f) * 1.4f; b = b / (1.0f + b * 0.6f) * 1.4f;   /* a soft knee: bright, never flat white */
    float R = br + r * g255, G = bgc + g * g255, B = bb + b * g255;
    QR[y][x] = (uint8_t)(R < 0 ? 0 : R > 255 ? 255 : R); QG[y][x] = (uint8_t)(G < 0 ? 0 : G > 255 ? 255 : G); QB[y][x] = (uint8_t)(B < 0 ? 0 : B > 255 ? 255 : B);
  }
  int st = 2;
  int hw = (w + st - 1) / st, hh = (h + st - 1) / st; if (hw > 1280 / 2 + 1) hw = 1280 / 2 + 1;
  for (int x = 0; x < hw; x++) { int s = (int)((float)(x * st) * (float)(CW - 1) / (float)w * 256.0f); int ix = s >> 8; if (ix >= CW - 1) { ix = CW - 2; s = (ix + 1) << 8; } cx_i[x] = ix; cx_f[x] = s - (ix << 8); }
  for (int y = 0; y < hh; y++) {
    int s = (int)((float)(y * st) * (float)(CH - 1) / (float)h * 256.0f), iy = s >> 8; if (iy >= CH - 1) { iy = CH - 2; s = (iy + 1) << 8; }
    int fy = s - (iy << 8), gy = 256 - fy;
    const uint8_t *r0 = QR[iy], *r1 = QR[iy + 1], *g0 = QG[iy], *g1 = QG[iy + 1], *b0 = QB[iy], *b1 = QB[iy + 1];
    uint16_t *row = fb + (y0 + y * st) * stride + x0; int rows = h - y * st < st ? h - y * st : st;
    for (int x = 0; x < hw; x++) {
      int ix = cx_i[x], fx = cx_f[x], gx = 256 - fx;
      int R = ((r0[ix] * gx + r0[ix + 1] * fx) * gy + (r1[ix] * gx + r1[ix + 1] * fx) * fy) >> 16;
      int G = ((g0[ix] * gx + g0[ix + 1] * fx) * gy + (g1[ix] * gx + g1[ix + 1] * fx) * fy) >> 16;
      int B = ((b0[ix] * gx + b0[ix + 1] * fx) * gy + (b1[ix] * gx + b1[ix + 1] * fx) * fy) >> 16;
      uint16_t c = (uint16_t)(((R & 0xF8) << 8) | ((G & 0xFC) << 3) | (B >> 3));
      int xx = x * st, cols = w - xx < st ? w - xx : st;
      for (int q = 0; q < rows; q++) { uint16_t *d = row + q * stride + xx; for (int k = 0; k < cols; k++) d[k] = c; }
    }
  }
}

/* the display's background: the picture, dimmed, under the pages */
void viz_draw(uint16_t *fb, int w, int h, int mode)
{
  (void)mode;
  viz_run();
  if (CALM) return;
  viz_blit(fb, w, 0, 38, w, h - 38, 0.32f, 0x0B0A10);
}

/* ---- the field with a look over it (the show): mirror, kaleidoscope, a tunnel made of the picture, split colours, mosaic.
   Drawn at half size and doubled: (W / 2) x (H / 2) samples. The polar looks keep each pixel's radius and folded angle in a
   table, rebuilt when the look or the size changes; the turn is added per frame. ------------------------------------------ */
const char *const LOOK_NAMES[NLOOK] = { "PLAIN", "MIRROR", "QUAD", "KALEIDO 6", "KALEIDO 8", "TUNNEL", "SPLIT", "MOSAIC" };
static float atan2f_(float y, float x)              /* turns, 0..1 */
{
  float ax = absf(x), ay = absf(y), mx = ax > ay ? ax : ay, mn = ax > ay ? ay : ax;
  if (mx < 1e-9f) return 0;
  float a = mn / mx, s = a * a, r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ay > ax) r = 1.57079637f - r; if (x < 0) r = 3.14159274f - r; if (y < 0) r = -r;
  r *= 0.159154943f; return r < 0 ? r + 1.0f : r;
}
#define LW 640
#define LH 360
static float LUT_R[LH * LW], LUT_A[LH * LW]; static int lut_look = -1, lut_w, lut_h;
static inline void sample(float sx, float sy, float *r, float *g, float *b)
{
  if (sx < 0) sx = 0; if (sy < 0) sy = 0; if (sx > CW - 1.001f) sx = CW - 1.001f; if (sy > CH - 1.001f) sy = CH - 1.001f;
  int ix = (int)sx, iy = (int)sy; float fx = sx - (float)ix, fy = sy - (float)iy;
  #define BL(A) ((A[iy][ix] * (1 - fx) + A[iy][ix + 1] * fx) * (1 - fy) + (A[iy + 1][ix] * (1 - fx) + A[iy + 1][ix + 1] * fx) * fy)
  *r = BL(CR); *g = BL(CG); *b = BL(CB);
  #undef BL
}
static inline float tone(float v) { return v / (1.0f + v * 0.6f) * 1.4f; }
void viz_blit_look(uint16_t *fb, int stride, int W, int H, int look, float turn, float amt)
{
  int w = W / 2, h = H / 2; if (w > LW) w = LW; if (h > LH) h = LH;
  int polar = look >= 3 && look <= 5;
  if (polar && (lut_look != look || lut_w != w || lut_h != h)) {
    lut_look = look; lut_w = w; lut_h = h;
    float seg = look == 3 ? 6.0f : 8.0f;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
      float dx = ((float)x - (float)w * 0.5f) / (float)h, dy = ((float)y - (float)h * 0.5f) / (float)h;
      float r = vd_sqrt(dx * dx + dy * dy), a = atan2f_(dy, dx);
      if (look == 5) { LUT_R[y * w + x] = 0.12f / (r + 0.02f); LUT_A[y * w + x] = a; continue; }
      float s = a * seg; s -= (float)(int)s; if (s > 0.5f) s = 1.0f - s;          /* fold: every other slice mirrored */
      LUT_R[y * w + x] = r; LUT_A[y * w + x] = s / seg;
    }
  }
  float sh = 1.0f + amt * 3.0f;                          /* SPLIT: how far the colours part; MOSAIC: the block */
  int blk = 2 + (int)(amt * 6.0f);
  for (int y = 0; y < h; y++) {
    uint16_t *row0 = fb + (y * 2) * stride, *row1 = row0 + stride;
    for (int x = 0; x < w; x++) {
      float u = (float)x / (float)(w - 1), v = (float)y / (float)(h - 1), sx, sy, r, g, b;
      switch (look) {
      case 1: { float uu = u < 0.5f ? u * 2.0f : (1.0f - u) * 2.0f; sx = uu * 0.5f * (CW - 1); sy = v * (CH - 1); break; }
      case 2: { float uu = u < 0.5f ? u * 2.0f : (1.0f - u) * 2.0f, vv = v < 0.5f ? v * 2.0f : (1.0f - v) * 2.0f;
        sx = uu * 0.5f * (CW - 1); sy = vv * 0.5f * (CH - 1); break; }
      case 3: case 4: { float rr = LUT_R[y * w + x], a = LUT_A[y * w + x] + turn;
        sx = (float)CW * 0.5f + fcos(a) * rr * (float)CH; sy = (float)CH * 0.5f + fsin(a) * rr * (float)CH; break; }
      case 5: { float d = LUT_R[y * w + x] + turn * 6.0f, a = LUT_A[y * w + x] + turn * 0.5f;
        d -= (float)(int)d; a -= (float)(int)a; sx = a * (CW - 1); sy = d * (CH - 1);
        float rr = LUT_R[y * w + x]; float fog = rr > 6.0f ? 0 : 1.0f - rr / 6.0f;
        sample(sx, sy, &r, &g, &b); r *= fog; g *= fog; b *= fog; goto out; }
      case 6: { sx = u * (CW - 1); sy = v * (CH - 1);
        float t0, t1, t2; sample(sx - sh, sy, &r, &t0, &t1); sample(sx, sy, &t0, &g, &t1); sample(sx + sh, sy, &t0, &t1, &t2); b = t2; goto out; }
      case 7: { int bx = (x / blk) * blk, by = (y / blk) * blk; sx = (float)bx / (float)(w - 1) * (CW - 1); sy = (float)by / (float)(h - 1) * (CH - 1);
        sample(sx, sy, &r, &g, &b); if (x % blk == 0 || y % blk == 0) { r *= 0.4f; g *= 0.4f; b *= 0.4f; } goto out; }
      default: sx = u * (CW - 1); sy = v * (CH - 1); break;
      }
      sample(sx, sy, &r, &g, &b);
    out:;
      uint16_t c = rgb565(tone(r), tone(g), tone(b));
      row0[x * 2] = row0[x * 2 + 1] = row1[x * 2] = row1[x * 2 + 1] = c;
    }
  }
}
void viz_palette(float t, float *r, float *g, float *b) { pal(t, r, g, b); }
