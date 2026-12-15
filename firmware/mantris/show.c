/* MANTRIS - the show (drawing flow): the stage's PICTURE view. Three layers, each listening to the music:
   the field (one of the eleven painted pictures), a look over it (mirror, kaleidoscope, a tunnel made of the field, split
   colours, mosaic) and sharp geometry drawn at full size (tunnel, stars, horizon, solids, orbits, scope, ridges, mandala,
   rain). A director changes one layer every eight bars, all of them at a drop, and cuts with a flash; the old geometry
   fades out under the new. The wheel steps through the geometry by hand (the director stops), a click on the picture
   gives it back. MIT License. */
#include "mantris.h"
#include "synth.h"
#include "ui.h"
#include "viz.h"
#include "tables.h"

#define NGEO 9
static const char *const GEO_NAMES[NGEO] = { "TUNNEL", "STARS", "HORIZON", "SOLIDS", "ORBITS", "SCOPE", "RIDGES", "MANDALA", "RAIN" };
static const uint32_t TC[NT] = { 0xFF2E88, 0xFFB020, 0xB8FF3C, 0x38E8FF, 0xA070FF, 0xFF6040, 0x40FFB0, 0xF0F0F0 };
int show_auto = 1;
static int geo = 0, geo_old = -1, look = 0, phrase_seen = -1, scene_seen = -1;
static uint32_t drop_seen; static float ridge_t;
static float fade_new = 1, flash, turn, speed;
static uint32_t sr_ = 0x2545F491u;
static inline float rnd01(void) { sr_ ^= sr_ << 13; sr_ ^= sr_ >> 17; sr_ ^= sr_ << 5; return (float)(sr_ & 0xFFFF) / 65535.0f; }
static inline float cs(float t) { return vd_sin(t + 0.25f); }
static inline float sn(float t) { return vd_sin(t); }
static uint32_t pcol(float t, float br)
{
  float r, g, b; viz_palette(t, &r, &g, &b);
  r = clampf(r * br, 0, 1); g = clampf(g * br, 0, 1); b = clampf(b * br, 0, 1);
  return (uint32_t)(r * 255) << 16 | (uint32_t)(g * 255) << 8 | (uint32_t)(b * 255);
}
static inline uint32_t dim(uint32_t c, float a) { return vg_mix(0x000000, c, clampf(a, 0, 1)); }
static void ring(float x, float y, float r, float w, uint32_t c)
{
  int n = 12 + (int)(r * 0.3f); if (n > 64) n = 64; float lx = x + r, ly = y;
  for (int i = 1; i <= n; i++) { float q = (float)i / (float)n, nx = x + vd_sin(q + 0.25f) * r, ny = y + vd_sin(q) * r; vg_line(lx, ly, nx, ny, w, c); lx = nx; ly = ny; }
}

/* ---- the geometry, each drawn with a brightness (for the fade between two) --------------------------------------------- */
static float S, CX, CY;                                  /* the scale (1 at 960 wide) and the middle */

static void g_tunnel(float a)                            /* rings fly at you, one a beat, as many sides as the bar has beats */
{
  int sides = 3 + (bar16() / 4 + VZ.scene) % 6;
  float beat = SIG.beat, ph = beat - (float)(int)beat;
  for (int k = 15; k >= 0; k--) {
    float z = ((float)k + 1.0f - ph) / 16.0f; if (z < 0.02f) continue;
    float r = 60.0f * S / z, rot = beat * 0.03f + (float)k * 0.025f * (1.0f + SIG.mid);
    float br = a * clampf(1.2f - z, 0, 1) * (k == 0 ? 1.0f + SIG.kick : 1.0f);
    uint32_t c = pcol((float)k * 0.07f + beat * 0.02f, br);
    float ox = sn(beat * 0.05f + z) * 40.0f * S * z, oy = cs(beat * 0.04f + z) * 26.0f * S * z;
    float px = 0, py = 0;
    for (int i = 0; i <= sides; i++) { float t = (float)i / (float)sides + rot;
      float x = CX + ox + cs(t) * r, y = CY + oy + sn(t) * r * 0.8f;
      if (i) vg_line(px, py, x, y, (2.0f + (1.0f - z) * 4.0f) * S, c);
      if (i < sides && k % 2 == 0) vg_line(x, y, CX + (x - CX) * 0.82f, CY + (y - CY) * 0.82f, 1.0f * S, dim(c, 0.5f));
      px = x; py = y; }
  }
}

#define NST 260
static float SX[NST], SY[NST], SZ[NST]; static int st_ok;
static void g_stars(float a)                             /* a star field: the bass and the build push you through it */
{
  if (!st_ok) { for (int i = 0; i < NST; i++) { SX[i] = rnd01() * 2 - 1; SY[i] = rnd01() * 2 - 1; SZ[i] = rnd01(); } st_ok = 1; }
  float v = 0.004f + SIG.bass * 0.02f + SIG.kick * 0.015f + SIG.build * 0.03f;
  for (int i = 0; i < NST; i++) {
    float z0 = SZ[i]; SZ[i] -= v;
    if (SZ[i] < 0.02f) { SX[i] = rnd01() * 2 - 1; SY[i] = rnd01() * 2 - 1; SZ[i] = 1.0f; continue; }
    float x0 = CX + SX[i] / z0 * 300.0f * S, y0 = CY + SY[i] / z0 * 300.0f * S, x1 = CX + SX[i] / SZ[i] * 300.0f * S, y1 = CY + SY[i] / SZ[i] * 300.0f * S;
    float br = a * clampf(1.1f - SZ[i], 0, 1);
    vg_line(x0, y0, x1, y1, (1.0f + (1.0f - SZ[i]) * 2.5f) * S, i % 7 == 0 ? pcol((float)i * 0.01f, br) : dim(0xFFFFFF, br));
  }
}

static void g_horizon(float a)                           /* a floor running to a sun, the spectrum as the hills */
{
  float hy = CY + 20.0f * S, beat = SIG.beat;
  float sr = 120.0f * S * (1.0f + SIG.kick * 0.08f);
  float sc = hy - sr * 0.55f;
  for (int i = 0; i < 40; i++) { float y = sc - sr + (float)i * sr / 12.0f; if (y > hy) break;   /* the sun, cut in stripes */
    float yy = y - sc; float w = vd_sqrt(clampf(sr * sr - yy * yy, 0, 1e9f));
    float th = sr / 12.0f * (y < sc ? 1.0f : 1.0f - (y - sc) / (hy - sc) * 0.7f);
    vg_line(CX - w, y, CX + w, y, th, pcol(0.1f + (float)i * 0.015f, a)); }
  /* the hills: 32 bands, mirrored */
  float lx = 0, ly = 0;
  for (int b = -31; b <= 31; b++) { float v = SIG.band[b < 0 ? -b : b]; float x = CX + (float)b * 15.5f * S, y = hy - v * v * 140.0f * S;
    if (b > -31) vg_line(lx, ly, x, y, 2.5f * S, pcol(0.6f + v * 0.3f, a)); lx = x; ly = y; }
  /* the floor */
  float bot = CY * 2.0f, ph = beat - (float)(int)beat;
  for (int k = 0; k < 12; k++) { float z = ((float)k + 1.0f - ph) / 12.0f; float y = hy + (bot - hy) * (1.0f / (z * 6.0f + 0.2f)) * 0.2f;
    if (y > bot) continue; vg_line(0, y, CX * 2, y, 1.5f * S, dim(pcol(0.85f, 1), a * clampf((y - hy) / (bot - hy) * 1.5f, 0, 1))); }
  for (int k = -12; k <= 12; k++) vg_line(CX + (float)k * 18.0f * S, hy, CX + (float)k * 140.0f * S, bot, 1.5f * S, dim(pcol(0.85f, 1), a * 0.7f));
}

static const float ICO[12][3] = { { 0, 1, 1.618f }, { 0, -1, 1.618f }, { 0, 1, -1.618f }, { 0, -1, -1.618f }, { 1, 1.618f, 0 }, { -1, 1.618f, 0 },
  { 1, -1.618f, 0 }, { -1, -1.618f, 0 }, { 1.618f, 0, 1 }, { -1.618f, 0, 1 }, { 1.618f, 0, -1 }, { -1.618f, 0, -1 } };
static const float CUBE[8][3] = { { -1, -1, -1 }, { 1, -1, -1 }, { 1, 1, -1 }, { -1, 1, -1 }, { -1, -1, 1 }, { 1, -1, 1 }, { 1, 1, 1 }, { -1, 1, 1 } };
static void solid(const float (*P)[3], int n, float lim, float sz, float ra, float rb, float jit, float a, float ct)
{
  float X[12], Y[12], Z[12];
  for (int i = 0; i < n; i++) {
    float x = P[i][0], y = P[i][1], z = P[i][2];
    float c1 = cs(ra), s1 = sn(ra), c2 = cs(rb), s2 = sn(rb);
    float x1 = x * c1 - z * s1, z1 = x * s1 + z * c1; float y1 = y * c2 - z1 * s2, z2 = y * s2 + z1 * c2;
    float j = 1.0f + jit * (rnd01() - 0.5f);
    float pz = 4.0f / (4.0f + z2); X[i] = CX + x1 * sz * pz * j; Y[i] = CY + y1 * sz * pz * j; Z[i] = z2;
  }
  for (int i = 0; i < n; i++) for (int k = i + 1; k < n; k++) {
    float dx = P[i][0] - P[k][0], dy = P[i][1] - P[k][1], dz = P[i][2] - P[k][2];
    if (dx * dx + dy * dy + dz * dz > lim) continue;
    float depth = clampf(0.6f - (Z[i] + Z[k]) * 0.12f, 0.15f, 1.0f);
    vg_line(X[i], Y[i], X[k], Y[k], (1.5f + depth * 3.0f) * S, pcol(ct + (float)(i + k) * 0.02f, a * depth));
  }
  for (int i = 0; i < n; i++) vg_circle(X[i], Y[i], (2.0f + SIG.hit[i % NT] * 6.0f) * S, dim(TC[i % NT], a * (0.4f + SIG.hit[i % NT])));
}
static void g_solids(float a)                            /* two wire solids, one in the other, turning against each other */
{
  float b = SIG.beat;
  float big = (150.0f + SIG.kick * 40.0f + SIG.bass * 30.0f) * S;
  if (VZ.scene & 1) solid(CUBE, 8, 4.1f, big * 0.9f, b * 0.02f, b * 0.013f, SIG.high * 0.1f, a, 0.0f);
  else solid(ICO, 12, 4.1f, big * 0.62f, b * 0.02f, b * 0.013f, SIG.high * 0.1f, a, 0.0f);
  if (VZ.scene & 1) solid(ICO, 12, 4.1f, big * 0.28f, -b * 0.035f, b * 0.02f, 0, a, 0.5f);
  else solid(CUBE, 8, 4.1f, big * 0.35f, -b * 0.035f, b * 0.02f, 0, a, 0.5f);
}

static void g_orbits(float a)                            /* the eight tracks go round; what plays at once is joined */
{
  float b = SIG.beat, X[NT], Y[NT];
  for (int t = 0; t < NT; t++) {
    float r = (70.0f + (float)t * 28.0f) * S, sp = 0.02f / (1.0f + (float)t * 0.35f);
    float ang = b * sp * (t & 1 ? -1.0f : 1.0f) + (float)t * 0.13f;
    X[t] = CX + cs(ang) * r * 1.5f; Y[t] = CY + sn(ang) * r * 0.75f;
    for (int i = 0; i < 48; i++) { float q0 = (float)i / 48.0f, q1 = (float)(i + 1) / 48.0f;
      vg_line(CX + cs(q0) * r * 1.5f, CY + sn(q0) * r * 0.75f, CX + cs(q1) * r * 1.5f, CY + sn(q1) * r * 0.75f, 1.0f * S, dim(TC[t], a * 0.18f)); }
    float h = SIG.hit[t];
    if (h > 0.05f) { ring(X[t], Y[t], (10.0f + (1.0f - h) * 60.0f) * S, 3.0f * S, dim(TC[t], a * h)); ring(X[t], Y[t], (6.0f + (1.0f - h) * 30.0f) * S, 1.5f * S, dim(TC[t], a * h * 0.6f)); }
    vg_circle(X[t], Y[t], (5.0f + SIG.env[t] * 12.0f) * S, dim(TC[t], a));
  }
  for (int t = 0; t < NT; t++) for (int u = t + 1; u < NT; u++) if (SIG.hit[t] > 0.5f && SIG.hit[u] > 0.5f)
    vg_line(X[t], Y[t], X[u], Y[u], 2.0f * S, dim(vg_mix(TC[t], TC[u], 0.5f), a * SIG.hit[t] * SIG.hit[u]));
  vg_circle(CX, CY, (18.0f + SIG.kick * 22.0f) * S, pcol(0.0f, a));
  ring(CX, CY, (30.0f + SIG.kick * 60.0f) * S, 2.0f * S, pcol(0.1f, a * SIG.kick));
}

static void g_scope(float a)                             /* left against right, four times, turning */
{
  uint32_t w = VZ.ring_w; float rot = SIG.beat * 0.01f;
  for (int m = 0; m < 4; m++) {
    float ang = rot + (float)m * 0.25f, c = cs(ang), s = sn(ang);
    float lx = 0, ly = 0;
    for (int i = 0; i < 600; i += 2) {
      uint32_t k = (w - 600 + (uint32_t)i) & (VZN - 1);
      float l = VZ.ringL[k], r = VZ.ringR[k]; float u = (l + r) * 0.7f, v = (l - r) * 0.7f + (l + r) * 0.25f;
      float x = CX + (u * c - v * s) * 380.0f * S, y = CY + (u * s + v * c) * 380.0f * S;
      if (i) vg_line(lx, ly, x, y, 2.0f * S, pcol((float)m * 0.25f + (float)i * 0.0005f, a * (0.3f + (float)i / 600.0f)));
      lx = x; ly = y;
    }
  }
}

#define NRG 28
static float RG[NRG][48]; static int rg_w, rg_n;
static void g_ridges(float a)                            /* the spectrum, line after line, going back like hills */
{
  if (ridge_t >= 4.0f) { ridge_t = 0; for (int b = 0; b < 48; b++) { float x = (float)b / 47.0f; int band = (int)(x * 31.0f); RG[rg_w][b] = SIG.band[band] * (0.4f + 0.6f * vd_sin(x * 0.5f)); }
    rg_w = (rg_w + 1) % NRG; if (rg_n < NRG) rg_n++; }
  float W = CX * 2;
  for (int k = 0; k < rg_n; k++) {                       /* oldest at the back, at the top */
    int idx = (rg_w - rg_n + k + NRG * 2) % NRG; float d = (float)(rg_n - k) / (float)NRG;
    float base = CY * 0.35f + (1.0f - d) * CY * 1.45f, sc = 0.5f + (1.0f - d) * 0.8f, x0 = CX - W * 0.36f * sc, x1 = CX + W * 0.36f * sc;
    float lx = 0, ly = 0;
    for (int b = 0; b < 48; b++) { float x = x0 + (x1 - x0) * (float)b / 47.0f, y = base - RG[idx][b] * RG[idx][b] * 190.0f * S * sc;
      vg_rect((int)x, (int)y, (int)((x1 - x0) / 47.0f) + 1, (int)(base - y) + 2, 0x000000);   /* the hill hides what is behind */
      if (b) vg_line(lx, ly, x, y, 2.0f * S, pcol(0.5f + d * 0.4f, a * (1.1f - d)));
      lx = x; ly = y; }
  }
}

static void g_mandala(float a)                           /* the spectrum turned into petals, as many as the scene asks */
{
  int fold = 6 + (VZ.scene % 4) * 2; float b = SIG.beat;
  for (int ring = 0; ring < 4; ring++) {
    float r0 = (50.0f + (float)ring * 55.0f) * S * (1.0f + SIG.kick * 0.1f), rot = b * 0.01f * (ring & 1 ? -1.0f : 1.0f);
    for (int f = 0; f < fold; f++) {
      float lx = 0, ly = 0;
      for (int i = 0; i <= 16; i++) {
        float q = (float)i / 16.0f, band = SIG.band[(ring * 8 + i / 2) & 31];
        float ang = rot + ((float)f + q) / (float)fold, rr = r0 + vd_sin(q * 0.5f) * (30.0f + band * 90.0f) * S;
        float x = CX + cs(ang) * rr, y = CY + sn(ang) * rr;
        if (i) vg_line(lx, ly, x, y, 2.0f * S, pcol((float)ring * 0.2f + q * 0.2f, a * (0.5f + band)));
        lx = x; ly = y;
      }
    }
  }
  vg_circle(CX, CY, (14.0f + SIG.kick * 20.0f) * S, pcol(0.95f, a));
}

#define NDROP 96
typedef struct { float x, z, age, amp; int t; } drop_t;
static drop_t DR[NDROP]; static uint32_t rain_seen[NT]; static float rain_beat = -1;
static void g_rain(float a)              /* water seen from above the shore: every note splashes at once, in its track's colour, at its
                                            pitch (left low, right high) and its track's distance; the rings run out over one beat */
{
  float hy = CY * 0.62f, by = CY * 2.0f - 10.0f * S;         /* the horizon and the near shore */
  if (rain_beat < 0) for (int i = 0; i < NDROP; i++) DR[i].age = 1;
  float db = rain_beat < 0 ? 0 : SIG.beat - rain_beat; if (db <= 0 || db > 1) db = 0.02f; rain_beat = SIG.beat;   /* (stopped: they still fade) */
  for (int t = 0; t < NT; t++) if (VZ.hits[t] != rain_seen[t]) { rain_seen[t] = VZ.hits[t];
    for (int i = 0; i < NDROP; i++) if (DR[i].age >= 1) { int n = VZ.last_note[t];
      DR[i].x = 0.08f + 0.84f * (float)((n % 36 + 36) % 36) / 35.0f + (rnd01() - 0.5f) * 0.03f; DR[i].z = 0.95f - 0.7f * (float)t / (float)(NT - 1);
      DR[i].age = 0; DR[i].amp = 0.6f + SIG.env[t] * 0.8f; DR[i].t = t; break; } }
  /* the water: lines towards the horizon, they swell with the bass and the kick */
  for (int k = 0; k < 14; k++) { float z = (float)k / 13.0f, y = hy + (by - hy) * z * z, w = (0.3f + 0.7f * z) * CX;
    float sw = (SIG.bass * 4.0f + SIG.kick * 6.0f) * S * z, lx = 0, ly = 0;
    for (int i = 0; i <= 32; i++) { float u = (float)i / 32.0f, x = CX - w + u * 2.0f * w, yy = y + vd_sin(u * 3.0f + SIG.beat * 0.25f + z) * sw;
      if (i) vg_line(lx, ly, x, yy, 1.0f * S, pcol(0.6f + z * 0.2f, a * (0.12f + 0.25f * z))); lx = x; ly = yy; } }
  for (int i = 0; i < NDROP; i++) { drop_t *d = &DR[i]; if (d->age >= 1) continue;
    float z = d->z, y = hy + (by - hy) * z * z, w = (0.3f + 0.7f * z) * CX, x = CX - w + d->x * 2.0f * w, sc = (0.35f + 0.9f * z) * S;
    uint32_t c = TC[d->t];
    for (int r = 0; r < 3; r++) { float ra = d->age - (float)r * 0.14f; if (ra <= 0) continue;
      float rr = ra * 130.0f * sc * d->amp, al = a * (1.0f - d->age) * (1.0f - (float)r * 0.25f);
      float lx = 0, ly = 0; for (int q = 0; q <= 28; q++) { float u = (float)q / 28.0f, px = x + vd_sin(u) * rr, py = y + vd_sin(u + 0.25f) * rr * (0.18f + 0.2f * z);
        if (q) vg_line(lx, ly, px, py, (3.0f - (float)r) * S, dim(c, al)); lx = px; ly = py; } }
    if (d->age < 0.12f) { float h = (1.0f - d->age / 0.12f) * 40.0f * sc * d->amp;    /* the splash: a column and drops */
      vg_line(x, y, x, y - h, 4.0f * sc, dim(0xFFFFFF, a)); for (int q = -2; q <= 2; q++) vg_circle(x + (float)q * 9.0f * sc, y - h * (0.5f + 0.1f * (float)(2 - (q < 0 ? -q : q))), 3.0f * sc, dim(c, a)); }
    d->age += db; }
}

static void geo_draw(int g, float a)
{
  if (a <= 0.01f) return;
  switch (g) {
  case 0: g_tunnel(a); break; case 1: g_stars(a); break; case 2: g_horizon(a); break; case 3: g_solids(a); break;
  case 4: g_orbits(a); break; case 5: g_scope(a); break; case 6: g_ridges(a); break; case 7: g_mandala(a); break; default: g_rain(a); break;
  }
}

/* ---- the director ------------------------------------------------------------------------------------------------------ */
static void cut_geo(int g) { if (g == geo) return; geo_old = geo; geo = g; fade_new = 0; }
static void direct(void)
{
  int phrase = VZ.playing ? VZ.bar / 8 : (int)(SIG.mt / 12.0f);   /* stopped: it changes as you play, not by itself */
  if (VZ.drops != drop_seen) {                           /* a drop: everything new, with a flash */
    drop_seen = VZ.drops; flash = 1.0f;
    if (show_auto) { cut_geo((geo + 3 + (int)(rnd01() * 5.0f)) % NGEO); look = (look + 1 + (int)(rnd01() * 6.0f)) % NLOOK; }
  }
  if (VZ.scene != scene_seen) {
    if (scene_seen >= 0 && show_auto) { cut_geo((geo + 1 + (int)(rnd01() * 3.0f)) % NGEO); flash = 0.6f; }
    scene_seen = VZ.scene;
  }
  if (phrase != phrase_seen) {
    if (phrase_seen >= 0 && show_auto) {
      int which = phrase % 3;                            /* in turn: the geometry, the look, the field */
      if (which == 0) cut_geo((geo + 1 + (int)(rnd01() * (NGEO - 1))) % NGEO);
      else if (which == 1) look = (look + 1 + (int)(rnd01() * (NLOOK - 1))) % NLOOK;
      else { viz_mode = (viz_mode + 1 + (int)(rnd01() * (NVIZ - 1))) % NVIZ; flash = 0.35f; }
    }
    phrase_seen = phrase;
  }
}

void show_wheel(int d) { show_auto = 0; cut_geo((geo + (d > 0 ? 1 : NGEO - 1)) % NGEO); }
const char *show_geo_name(void) { return show_auto ? "AUTO" : GEO_NAMES[geo]; }
void show_auto_on(void) { show_auto = 1; }
void show_click(void) { if (!show_auto) { show_auto = 1; } else { look = (look + 1) % NLOOK; } }
void show_title(char *b, int n)
{
  int i = 0; const char *p[3] = { GEO_NAMES[geo], LOOK_NAMES[look], VIZ_NAMES[viz_mode] };
  for (int k = 0; k < 3; k++) { const char *s = p[k]; while (*s && i < n - 4) b[i++] = *s++; if (k < 2) { b[i++] = ' '; b[i++] = '/'; b[i++] = ' '; } }
  if (!show_auto && i < n - 8) { const char *s = "  HAND"; while (*s) b[i++] = *s++; }
  b[i] = 0;
}

void show_draw(uint16_t *fb, int W, int H, float n)        /* n: sixtieths of a second since the last picture */
{
  ridge_t += n; float k30 = n / 3.0f;
  direct();
  S = (float)W / 960.0f; CX = (float)W * 0.5f; CY = (float)H * 0.5f;
  speed += ((0.004f + SIG.bass * 0.01f + SIG.build * 0.02f) - speed) * clampf(0.05f * k30, 0, 1); turn += speed * k30; if (turn > 1000) turn -= 1000;
  viz_blit_look(fb, W, W, H, look, turn, SIG.kick * 0.6f + SIG.high * 0.4f);
  if (fade_new < 1) { fade_new += n / 60.0f; if (fade_new > 1) fade_new = 1; }
  if (geo_old >= 0 && fade_new < 1) geo_draw(geo_old, 1.0f - fade_new);
  geo_draw(geo, fade_new);
  /* the flash of a cut and the strobe of a build's last bars */
  float st = VZ.build_on && VZ.build > 0.8f && SIG.kick > 0.7f ? 0.25f : 0;
  if (flash > 0.01f || st > 0) { vg_rect_a(0, 0, W, H, 0xFFFFFF, clampf(flash * 0.7f + st, 0, 0.8f)); }
  flash *= vd_exp2(-0.1f * n);
}
