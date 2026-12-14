/* MANTRIS - OBJECTS: things dropped into a box. Every note drops one or more objects; they fall, bounce, hit the walls
   and each other, and every hit strikes the object's material (glass, metal, wood, skin, stone, bell, chime, plastic):
   six modes each, the hit's speed sets how loud and how bright. A rhythm that plays itself, by physics. MIT License. */
#include "mantris.h"
#include "synth.h"
#include "objects.h"
#include "seq.h"

#define NOBJ 16
#define NMODE 6
typedef struct {
  int on, note; float x, y, vx, vy, r;          /* in a box 0..1, y up */
  float re[NMODE], im[NMODE], cr[NMODE], ci[NMODE], amp[NMODE];   /* the modes: a rotating phasor each */
  float hit, life, pan, lp, last;
} object;
static object OB[NT][NOBJ];
static float SR = 48000.0f, ISR = 1.0f / 48000.0f;
static uint32_t RS[NT];                             /* one dice per track: the jobs never share it */
static float frnd_t(int t) { uint32_t r = RS[t]; if (!r) r = 0x0B1EC75u + (uint32_t)t * 7919u; r ^= r << 13; r ^= r >> 17; r ^= r << 5; RS[t] = r; return (float)(r & 0xFFFF) / 65535.0f; }

const char *const MAT_NAMES[NMAT] = { "GLASS", "METAL", "WOOD", "SKIN", "STONE", "BELL", "CHIME", "PLASTIC" };
static const float MR[NMAT][NMODE] = {           /* mode ratios */
  { 1, 2.32f, 4.25f, 6.63f, 9.38f, 12.6f },      /* glass */
  { 1, 2.76f, 5.40f, 8.93f, 13.3f, 18.6f },      /* metal bar */
  { 1, 3.98f, 9.38f, 16.2f, 2.71f, 5.9f },       /* wood */
  { 1, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f },      /* skin (membrane) */
  { 1, 1.41f, 2.18f, 3.09f, 3.73f, 4.41f },      /* stone */
  { 0.5f, 1, 1.19f, 1.5f, 2.0f, 2.5f },          /* bell */
  { 1, 2.756f, 5.404f, 8.933f, 1.002f, 2.762f }, /* chime: beating pairs */
  { 1, 1.7f, 2.9f, 4.1f, 5.6f, 7.3f },           /* plastic */
};
static const float MD[NMAT] = { 0.9f, 2.2f, 0.18f, 0.25f, 0.12f, 3.5f, 4.0f, 0.15f };     /* decay of the lowest mode, s */
static const float MW[NMAT][NMODE] = {
  { 1, 0.7f, 0.5f, 0.35f, 0.25f, 0.15f }, { 1, 0.8f, 0.6f, 0.4f, 0.3f, 0.2f }, { 1, 0.5f, 0.25f, 0.1f, 0.3f, 0.15f },
  { 1, 0.8f, 0.6f, 0.5f, 0.4f, 0.3f }, { 1, 0.6f, 0.4f, 0.3f, 0.2f, 0.1f }, { 0.8f, 1, 0.6f, 0.5f, 0.35f, 0.25f },
  { 1, 0.5f, 0.3f, 0.2f, 0.9f, 0.45f }, { 1, 0.4f, 0.2f, 0.1f, 0.05f, 0.03f } };

volatile float OVIS[NT][NOBJ][3];                 /* x, y, the glow of the last hit (audio writes, the picture reads) */

void objects_init(float sr) { SR = sr; ISR = 1.0f / sr; for (int t = 0; t < NT; t++) for (int i = 0; i < NOBJ; i++) OVIS[t][i][2] = -1; }

static void tune(object *o, const float *p)
{
  int mat = choice(p[O_MAT], NMAT);
  float f0 = vd_mtof(tuned((float)o->note) + (p[O_SIZE] - 0.5f) * 48.0f);
  float dec = MD[mat] * (0.25f + p[O_DECAY] * 2.5f);
  for (int k = 0; k < NMODE; k++) {
    float f = f0 * MR[mat][k]; if (f > SR * 0.45f) f = SR * 0.45f;
    float d = dec / (1.0f + (float)k * (mat == 2 || mat == 4 || mat == 7 ? 1.5f : 0.4f));
    float r = 1.0f - ISR / d;                         /* always under 1: vd_exp2 near 0 may round over it */
    float w = f * ISR;
    float cs = vd_sin(w + 0.25f), sn = vd_sin(w), m = r / vd_sqrt(cs * cs + sn * sn);   /* exactly r long: sin's error would grow */
    o->cr[k] = cs * m; o->ci[k] = sn * m;
    o->amp[k] = MW[mat][k];
  }
}

void objects_note_on(int t, int note, float vel)
{
  const float *p = PCUR[t];
  int cnt = 1 + choice(p[O_COUNT], 4);
  { float g = 1.5f + p[O_GRAVITY] * p[O_GRAVITY] * 30.0f;          /* the new note jolts the box: what lies on the floor hops */
    for (int i = 0; i < NOBJ; i++) { object *o = &OB[t][i];
      if (o->on && o->life > 0.15f && o->y < o->r + 0.02f) { o->vy = vd_sqrt(2.0f * g * (0.03f + 0.05f * vel)); o->vx += (frnd_t(t) - 0.5f) * (0.3f + p[O_SCATTER]); } } }
  for (int c = 0; c < cnt; c++) {
    int best = 0; float bl = 1e9f;
    for (int i = 0; i < NOBJ; i++) { if (!OB[t][i].on) { best = i; bl = -1; break; } if (OB[t][i].life < bl) { bl = OB[t][i].life; best = i; } }
    object *o = &OB[t][best];
    for (int k = 0; k < NMODE; k++) o->re[k] = o->im[k] = 0;
    o->on = 1; o->note = note; o->life = 0; o->hit = 0; o->lp = 0; o->last = -1;
    o->x = 0.2f + 0.6f * frnd_t(t); o->y = 0.25f + (0.2f + p[O_HEIGHT] * 0.8f) * (0.4f + 0.6f * vel) * 0.75f;
    o->vx = (frnd_t(t) - 0.5f) * p[O_SCATTER] * 3.0f; o->vy = 0;
    o->r = 0.03f + 0.02f * frnd_t(t);
    int sy = choice(p[O_SYNC], 5);                 /* in time: the first hit lands a sixteenth, an eighth .. a half later */
    if (sy) {
      static const float DIV[5] = { 0, 1, 2, 4, 8 };
      float g = 1.5f + p[O_GRAVITY] * p[O_GRAVITY] * 30.0f, tf = SEQ.step_sec * DIV[sy];
      float h = o->y - o->r;
      o->vy = (0.5f * g * tf * tf - h) / tf;          /* y(tf) = r:  h + vy tf - g tf^2 / 2 = 0 */
    }
    tune(o, p);
  }
}

/* strike: the hit's speed into every mode, brighter for a harder hit */
static void strike(object *o, float speed, float bright)
{
  if (o->life - o->last < 0.018f || speed < 0.12f) return;   /* resting contact and jitter are not hits */
  o->last = o->life;
  float e = 0; for (int k = 0; k < NMODE; k++) e += o->re[k] * o->re[k] + o->im[k] * o->im[k];
  float room = clampf(1.0f - e * 0.5f, 0, 1);                 /* a ringing object takes less */
  float s = clampf(speed * 0.6f, 0, 1.5f) * room;
  float tilt = 0.3f + bright * 0.7f * clampf(s, 0, 1);
  for (int k = 0; k < NMODE; k++) { float w = o->amp[k] * (k == 0 ? 1.0f : vd_pow(tilt, (float)k * 0.5f)); o->im[k] += s * w; }
  o->hit = 1.0f;
}

void objects_render(int t, float *L, float *R, int n)
{
  const float *p = PCUR[t];
  float g = 1.5f + p[O_GRAVITY] * p[O_GRAVITY] * 30.0f;          /* box heights per second squared */
  float rest = 0.3f + p[O_BOUNCE] * 0.68f, bright = p[O_BRIGHT], tilt = (p[O_TILT] - 0.5f) * 2.0f;
  float spread = p[O_SPREAD], lvl = p[SL_LEVEL] > 0 ? p[SL_LEVEL] * 1.5f : 0.6f;
  const int CRB = 16;
  for (int i0 = 0; i0 < n; i0 += CRB) {
    int m = n - i0 < CRB ? n - i0 : CRB;
    float dt = (float)m * ISR;
    /* the physics, once per 16 samples */
    for (int a = 0; a < NOBJ; a++) {
      object *o = &OB[t][a]; if (!o->on) continue;
      o->life += dt;
      o->vy -= g * dt; o->vx += tilt * g * 0.3f * dt;
      o->x += o->vx * dt; o->y += o->vy * dt;
      if (o->y < o->r) { o->y = o->r; if (o->vy < -0.05f) { strike(o, -o->vy, bright); o->vy = -o->vy * rest; } else o->vy = 0; o->vx *= 0.995f; }
      if (o->x < o->r) { o->x = o->r; if (o->vx < -0.05f) strike(o, -o->vx * 0.6f, bright); o->vx = -o->vx * rest; }
      if (o->x > 1 - o->r) { o->x = 1 - o->r; if (o->vx > 0.05f) strike(o, o->vx * 0.6f, bright); o->vx = -o->vx * rest; }
      for (int b = a + 1; b < NOBJ; b++) {                       /* two objects meet: they swap their speeds along the line */
        object *q = &OB[t][b]; if (!q->on) continue;
        float dx = q->x - o->x, dy = q->y - o->y, rr = o->r + q->r, d2 = dx * dx + dy * dy;
        if (d2 < rr * rr && d2 > 1e-8f) {
          float d = vd_sqrt(d2), nx = dx / d, ny = dy / d;
          float rv = (q->vx - o->vx) * nx + (q->vy - o->vy) * ny;
          if (rv < -0.15f) {
            float imp = -rv * (1 + rest) * 0.5f;
            o->vx -= imp * nx; o->vy -= imp * ny; q->vx += imp * nx; q->vy += imp * ny;
            strike(o, -rv * 0.8f, bright); strike(q, -rv * 0.8f, bright);
          }
          float push = (rr - d) * 0.5f; o->x -= nx * push; o->y -= ny * push; q->x += nx * push; q->y += ny * push;
        }
      }
      o->pan = (o->x - 0.5f) * 2.0f * spread;
      o->hit *= 0.9f;
      /* asleep: on the floor, still, and silent */
      float e = 0; for (int k = 0; k < NMODE; k++) e += vd_absf(o->re[k]) + vd_absf(o->im[k]);
      if ((o->life > 0.5f && o->y <= o->r + 0.001f && vd_absf(o->vy) < 0.06f && e < 0.0005f) || o->life > 30.0f) o->on = 0;
      OVIS[t][a][0] = o->x; OVIS[t][a][1] = o->y; OVIS[t][a][2] = o->on ? o->hit : -1;
    }
    /* the sound */
    for (int a = 0; a < NOBJ; a++) {
      object *o = &OB[t][a]; if (!o->on) continue;
      float gl = lvl * (o->pan > 0 ? 1 - o->pan : 1), gr = lvl * (o->pan < 0 ? 1 + o->pan : 1);
      for (int i = 0; i < m; i++) {
        float s = 0;
        for (int k = 0; k < NMODE; k++) {
          float re = o->re[k] * o->cr[k] - o->im[k] * o->ci[k], im = o->re[k] * o->ci[k] + o->im[k] * o->cr[k];
          o->re[k] = re; o->im[k] = im; s += im;
        }
        s *= 0.25f;
        L[i0 + i] += s * gl; R[i0 + i] += s * gr;
      }
      for (int k = 0; k < NMODE; k++) { o->re[k] = flushf(o->re[k]); o->im[k] = flushf(o->im[k]); }
    }
  }
}
void objects_all_off(int t) { for (int i = 0; i < NOBJ; i++) OB[t][i].life = 29.9f; }
int objects_active(int t) { int n = 0; for (int i = 0; i < NOBJ; i++) n += OB[t][i].on; return n; }
