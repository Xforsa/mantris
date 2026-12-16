/* MANTRIS - the cat and the mantis: the gray tabby keeps time, the mantis keeps trying. Drawing flow only. MIT License. */
#include "mantris.h"
#include "viz.h"
#include "io.h"

/* ---- line_fast: see mantris.h --------------------------------------------------------------------------------------- */
static int LW_ = VIBE_SCREEN_W, LH_ = VIBE_SCREEN_H;
void line_area(int w, int h) { LW_ = w; LH_ = h; }
static uint16_t *RB_; static int RW_, RH_;
void draw_target(uint16_t *fb, int w, int h) { RB_ = fb; RW_ = w; RH_ = h; line_area(w, h); }
void rect_fast(int x, int y, int w, int h, uint32_t c, float a)
{
  if (!RB_ || a <= 0.0f) return;
  if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (x + w > RW_) w = RW_ - x; if (y + h > RH_) h = RH_ - y;
  if (w <= 0 || h <= 0) return;
  int ia = (int)(a * 256.0f); if (ia > 256) ia = 256;
  int r = (int)(c >> 19 & 31), g = (int)(c >> 10 & 63), b = (int)(c >> 3 & 31);
  for (int j = y; j < y + h; j++) { uint16_t *p = RB_ + j * RW_ + x;
    for (int i = 0; i < w; i++) { int d = p[i], dr = d >> 11, dg = d >> 5 & 63, db = d & 31;
      dr += ((r - dr) * ia) >> 8; dg += ((g - dg) * ia) >> 8; db += ((b - db) * ia) >> 8;
      p[i] = (uint16_t)(dr << 11 | dg << 5 | db); } }
}
void line_fast(float x0, float y0, float x1, float y1, float wd, uint32_t c)
{
  if (!(x0 == x0 && y0 == y0 && x1 == x1 && y1 == y1 && wd == wd) || wd <= 0) return;
  float m = wd + 2.0f, xa = -m, ya = -m, xb = (float)LW_ + m, yb = (float)LH_ + m;
  float dx = x1 - x0, dy = y1 - y0, t0 = 0, t1 = 1;          /* Liang-Barsky: the part inside the picture */
  float P[4] = { -dx, dx, -dy, dy }, Q[4] = { x0 - xa, xb - x0, y0 - ya, yb - y0 };
  for (int k = 0; k < 4; k++) {
    if (P[k] == 0) { if (Q[k] < 0) return; continue; }
    float r = Q[k] / P[k];
    if (P[k] < 0) { if (r > t1) return; if (r > t0) t0 = r; } else { if (r < t0) return; if (r < t1) t1 = r; }
  }
  float ax = x0 + dx * t0, ay = y0 + dy * t0, bx = x0 + dx * t1, by = y0 + dy * t1;
  float len = vd_sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
  float piece = 12.0f + wd * 2.0f;
  int n = len > piece ? (int)(len / piece) + 1 : 1; if (n > 400) n = 400;
  for (int k = 0; k < n; k++) {
    float u0 = (float)k / (float)n, u1 = (float)(k + 1) / (float)n;
    (vg_line)(ax + (bx - ax) * u0, ay + (by - ay) * u0, ax + (bx - ax) * u1, ay + (by - ay) * u1, wd, c);
  }
}

#define FUR 0x9A98A6
#define FUR_D 0x6E6C7A
#define FUR_L 0xC4C2CE
#define PINK 0xF07AA0
#define EYE 0xC8F040
#define MOUTH 0x5A1020
#define GREEN 0x8CE040
#define GREEN_D 0x4C9A20

static float cs_(float a) { return vd_sin(a * 0.15915494f + 0.25f); }
static float sn_(float a) { return vd_sin(a * 0.15915494f); }
static float ease(float a, float b, float k) { return a + (b - a) * k; }

/* the mood the music puts the cat in */
static float bob, ears, wide, chomp, blink_t; static int last_drops, last_bar = -1, mantis_x = -1, mantis_state, mantis_wait;
static uint32_t crr = 0x5EED5u;
static float crnd(void) { crr ^= crr << 13; crr ^= crr >> 17; crr ^= crr << 5; return (float)(crr & 0xFFFF) / 65535.0f; }

static int frames;
static int awake;   /* the song runs, or you play: it wakes for any sound, not only the sequencer */
void cat_tick(void)
{
  frames++;
  { static int quiet; quiet = SIG.level > 0.012f ? 0 : quiet + 1; awake = VZ.playing || quiet < 90; }
  bob = ease(bob, awake ? (VZ.playing ? SIG.kick : SIG.level * 3.0f) : 0.0f, 0.5f);
  ears = ease(ears, awake ? SIG.high * 2.0f : 0.0f, 0.3f);
  wide = ease(wide, VZ.build_on ? VZ.build : 0.0f, 0.2f);
  if (CALM) { bob = ears = wide = chomp = blink_t = 0; last_drops = (int)VZ.drops; mantis_state = 0; mantis_x = -1; return; }
  if (VZ.drops != (uint32_t)last_drops) { last_drops = (int)VZ.drops; chomp = 1.0f; }
  chomp *= 0.93f;
  if (blink_t <= 0 && crnd() < 0.006f) blink_t = 8;
  if (blink_t > 0) blink_t -= 1;
  /* the mantis: walks in from the right on the sixteenths, the cat eats it at the left, it comes back later. It never learns */
  if (!VZ.playing) return;
  int step = VZ.bar * bar16() + VZ.beat16;
  if (step == last_bar) return;
  last_bar = step;
  switch (mantis_state) {
  case 0: if (++mantis_wait > 96) { mantis_state = 1; mantis_x = 470; mantis_wait = 0; } break;
  case 1: mantis_x -= 6 + (VZ.beat16 % 4 == 0 ? 4 : 0); if (mantis_x < 44) { mantis_state = 2; chomp = 1.0f; mantis_wait = 0; } break;
  case 2: if (++mantis_wait > 6) { mantis_state = 0; mantis_wait = 0; mantis_x = -1; } break;
  }
}

/* the mantis, side on, facing left; k = leg phase */
void mantis_draw(float x, float y, float s, int k)
{
  float lp = (k & 1) ? 1.0f : -1.0f;
  vg_line(x + 2 * s, y, x + 14 * s, y - 2 * s, 3.0f * s, GREEN);              /* body */
  vg_line(x + 14 * s, y - 2 * s, x + 20 * s, y - 1 * s, 2.0f * s, GREEN_D);
  vg_line(x + 2 * s, y, x - 1 * s, y - 7 * s, 2.0f * s, GREEN);                 /* neck */
  vg_circle(x - 2 * s, y - 8 * s, 2.2f * s, GREEN);                              /* head */
  vg_circle(x - 3.5f * s, y - 9 * s, 0.9f * s, 0x101010);
  vg_line(x - 2 * s, y - 10 * s, x - 7 * s, y - 15 * s, 0.8f * s, 0xD8F070);    /* feelers */
  vg_line(x - 1 * s, y - 10 * s, x - 3 * s, y - 16 * s, 0.8f * s, 0xD8F070);
  vg_line(x, y - 5 * s, x - 5 * s, y - 3 * s, 1.6f * s, GREEN);                 /* the praying arms */
  vg_line(x - 5 * s, y - 3 * s, x - 3 * s, y - 6 * s, 1.4f * s, GREEN);
  for (int i = 0; i < 2; i++) {                                                 /* legs */
    float lx = x + (7 + i * 6) * s, ph = (i ? -lp : lp) * 2.0f * s;
    vg_line(lx, y - 1 * s, lx - 2 * s + ph, y + 4 * s, 1.0f * s, GREEN_D);
  }
}

/* the cat's head, centre (cx, cy), radius r */
void cat_draw(float cx, float cy, float r, int with_mantis)
{
  cy -= bob * r * 0.12f;
  float ew = r * (0.18f + 0.1f * wide), eh = r * (0.2f + 0.12f * wide);
  float er = ears * r * 0.1f;
  /* ears */
  vg_tri(cx - r * 0.95f, cy - r * 0.25f, cx - r * 0.75f - er, cy - r * 1.15f, cx - r * 0.2f, cy - r * 0.8f, FUR);
  vg_tri(cx + r * 0.95f, cy - r * 0.25f, cx + r * 0.75f + er, cy - r * 1.15f, cx + r * 0.2f, cy - r * 0.8f, FUR);
  vg_tri(cx - r * 0.78f, cy - r * 0.4f, cx - r * 0.7f - er, cy - r * 0.95f, cx - r * 0.38f, cy - r * 0.72f, PINK);
  vg_tri(cx + r * 0.78f, cy - r * 0.4f, cx + r * 0.7f + er, cy - r * 0.95f, cx + r * 0.38f, cy - r * 0.72f, PINK);
  /* head and cheeks; the fur bristles as the build rises */
  vg_circle(cx, cy, r, FUR);
  vg_circle(cx - r * 0.55f, cy + r * 0.35f, r * 0.5f, FUR);
  vg_circle(cx + r * 0.55f, cy + r * 0.35f, r * 0.5f, FUR);
  if (wide > 0.05f) for (int i = 0; i < 9; i++) {
    float a = 3.4f + (float)i * 0.33f, ln = r * (1.0f + 0.25f * wide);
    vg_tri(cx + cs_(a - 0.08f) * r * 0.95f, cy + sn_(a - 0.08f) * r * 0.95f, cx + cs_(a) * ln, cy + sn_(a) * ln,
           cx + cs_(a + 0.08f) * r * 0.95f, cy + sn_(a + 0.08f) * r * 0.95f, FUR);
  }
  /* the tabby M */
  float lw = r > 20 ? 2.0f : 1.2f;
  vg_line(cx - r * 0.3f, cy - r * 0.45f, cx - r * 0.3f, cy - r * 0.75f, lw, FUR_D);
  vg_line(cx - r * 0.3f, cy - r * 0.75f, cx, cy - r * 0.5f, lw, FUR_D);
  vg_line(cx, cy - r * 0.5f, cx + r * 0.3f, cy - r * 0.75f, lw, FUR_D);
  vg_line(cx + r * 0.3f, cy - r * 0.75f, cx + r * 0.3f, cy - r * 0.45f, lw, FUR_D);
  vg_line(cx - r * 0.95f, cy - r * 0.05f, cx - r * 0.7f, cy, lw, FUR_D);
  vg_line(cx + r * 0.95f, cy - r * 0.05f, cx + r * 0.7f, cy, lw, FUR_D);
  /* muzzle */
  vg_circle(cx, cy + r * 0.45f, r * 0.38f, FUR_L);
  float mo = chomp;
  if (mo > 0.15f) {                                              /* the scream from the logo */
    vg_circle(cx, cy + r * 0.5f, r * (0.18f + 0.3f * mo), MOUTH);
    vg_circle(cx, cy + r * (0.6f + 0.1f * mo), r * 0.18f * mo, PINK);
    vg_tri(cx - r * 0.2f, cy + r * 0.2f, cx - r * 0.12f, cy + r * 0.38f, cx - r * 0.04f, cy + r * 0.2f, 0xFFFFFF);
    vg_tri(cx + r * 0.2f, cy + r * 0.2f, cx + r * 0.12f, cy + r * 0.38f, cx + r * 0.04f, cy + r * 0.2f, 0xFFFFFF);
  } else {
    vg_tri(cx - r * 0.1f, cy + r * 0.28f, cx + r * 0.1f, cy + r * 0.28f, cx, cy + r * 0.38f, PINK);
    vg_line(cx, cy + r * 0.38f, cx - r * 0.14f, cy + r * 0.52f, lw * 0.8f, FUR_D);
    vg_line(cx, cy + r * 0.38f, cx + r * 0.14f, cy + r * 0.52f, lw * 0.8f, FUR_D);
  }
  /* whiskers */
  for (int i = -1; i <= 1; i++) {
    float wy = cy + r * (0.42f + 0.1f * (float)i), tw = (float)i * r * 0.12f + bob * r * 0.1f;
    vg_line(cx - r * 0.35f, wy, cx - r * 1.35f, wy + tw, 1.0f, 0xE8E8F0);
    vg_line(cx + r * 0.35f, wy, cx + r * 1.35f, wy + tw, 1.0f, 0xE8E8F0);
  }
  /* eyes: asleep when stopped, > < when screaming, wide when the build climbs, following the mantis otherwise */
  float ex = r * 0.4f, ey = cy - r * 0.08f;
  if (!awake) {
    vg_line(cx - ex - ew, ey, cx - ex + ew, ey + eh * 0.3f, lw, 0x2A2830);
    vg_line(cx + ex - ew, ey + eh * 0.3f, cx + ex + ew, ey, lw, 0x2A2830);
    float z = CALM ? 0.3f : (float)(frames % 120) / 120.0f;
    if (r > 20) vg_text("z", (int)(cx + r * (1.0f + z * 0.6f)), (int)(cy - r * (0.6f + z * 0.9f)), r > 20 ? VG_MED : VG_SMALL, vg_mix(0xC8C0D8, 0x1A1824, z), 0);
  } else if (chomp > 0.15f) {
    vg_line(cx - ex - ew, ey - eh, cx - ex + ew, ey, lw * 1.4f, 0x101010); vg_line(cx - ex + ew, ey, cx - ex - ew, ey + eh, lw * 1.4f, 0x101010);
    vg_line(cx + ex + ew, ey - eh, cx + ex - ew, ey, lw * 1.4f, 0x101010); vg_line(cx + ex - ew, ey, cx + ex + ew, ey + eh, lw * 1.4f, 0x101010);
  } else if (blink_t > 0) {
    vg_line(cx - ex - ew, ey, cx - ex + ew, ey, lw, 0x2A2830); vg_line(cx + ex - ew, ey, cx + ex + ew, ey, lw, 0x2A2830);
  } else {
    float look = mantis_state == 1 ? 0.5f : 0.0f;
    for (int s = -1; s <= 1; s += 2) {
      vg_circle(cx + (float)s * ex, ey, eh, EYE);
      float pw = ew * (0.45f - 0.25f * wide);
      vg_rect((int)(cx + (float)s * ex - pw + look * ew), (int)(ey - eh * 0.85f), (int)(pw * 2) + 1, (int)(eh * 1.7f), 0x101010);
    }
  }
  if (with_mantis && !awake) mantis_draw(cx + r * 1.32f, cy + r * 0.92f, r * 0.036f, 0);   /* asleep: the mantis sits next to it, facing it */
}

/* the header strip on the display: the cat at the left, the mantis on its way */
void cat_header(int x, int y)
{
  cat_draw((float)x, (float)y, 12.0f, 1);
}
int cat_mantis_x(void) { return mantis_state == 1 ? mantis_x : -1; }
