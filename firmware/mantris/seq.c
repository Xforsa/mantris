/* MANTRIS - the sequencer. Clips of rows, every row with its own length, rate, direction and swing; per step velocity,
   length, offset, repeats, pitch, chance, condition, deviation and a parameter lock. Runs in the audio flow and hands
   each track a list of notes for the block. MIT License. */
#include "mantris.h"
#include "seq.h"
#include "mind.h"

song_t SONG;
req_t REQ;
viz_t VZ;
live_note LQ[QN];
volatile uint32_t LQ_w, LQ_r;

const int RATE_TICKS[RT_COUNT] = { 12, 16, 24, 32, 48, 64, 96, 192, 384 };
const char *const RATE_NAMES[RT_COUNT] = { "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2", "1/1" };
const char *const DIR_NAMES[DIR_COUNT] = { "FORWARD", "BACKWARD", "PING-PONG", "RANDOM", "PENDULUM", "WALK" };
const char *const COND_NAMES[C_COUNT] = { "ALWAYS", "1:2", "2:2", "1:3", "2:3", "3:3", "1:4", "2:4", "3:4", "4:4",
  "FILL", "NOT FILL", "FIRST", "NOT FIRST", "PREV", "NOT PREV" };
const char *const KEY_NAMES[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

/* ---- scales: semitones from the key, the count first -------------------------------------------------------------- */
static const uint8_t SCALES[NSCALE][13] = {
  { 7, 0, 2, 4, 5, 7, 9, 11 },  { 7, 0, 2, 3, 5, 7, 8, 10 },  { 7, 0, 1, 3, 5, 7, 8, 10 },  { 7, 0, 2, 3, 5, 7, 9, 10 },
  { 7, 0, 2, 4, 6, 7, 9, 11 },  { 7, 0, 2, 4, 5, 7, 9, 10 },  { 7, 0, 1, 3, 5, 6, 8, 10 },  { 7, 0, 2, 3, 5, 7, 8, 11 },
  { 7, 0, 2, 3, 5, 7, 9, 11 },  { 7, 0, 1, 4, 5, 7, 8, 10 },  { 7, 0, 1, 4, 5, 7, 8, 11 },  { 7, 0, 2, 3, 6, 7, 8, 11 },
  { 5, 0, 2, 4, 7, 9 },         { 5, 0, 3, 5, 7, 10 },        { 6, 0, 3, 5, 6, 7, 10 },     { 6, 0, 2, 4, 6, 8, 10 },
  { 5, 0, 1, 5, 7, 8 },         { 5, 0, 2, 3, 7, 8 },         { 5, 0, 1, 5, 6, 10 },        { 5, 0, 2, 5, 7, 9 },
  { 8, 0, 2, 3, 5, 6, 8, 9, 11 }, { 8, 0, 1, 3, 4, 6, 7, 9, 10 }, { 7, 0, 1, 3, 4, 6, 8, 10 },
  { 12, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
};
/* offsets from equal temperament in semitones, by pitch class above the key */
const char *const TUNE_NAMES[NTUNE] = { "EQUAL", "JUST", "PYTHAGOREAN", "MEANTONE", "QUARTER 3 7", "SLENDRO", "PELOG", "STRETCHED" };
const float TUNE_C[NTUNE][12] = {
  { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
  { 0, 0.117f, 0.039f, 0.156f, -0.137f, -0.020f, -0.098f, 0.020f, 0.137f, -0.157f, 0.176f, -0.118f },
  { 0, -0.098f, 0.039f, -0.059f, 0.078f, -0.020f, 0.117f, 0.020f, -0.078f, 0.059f, -0.039f, 0.098f },
  { 0, 0.176f, -0.068f, 0.103f, -0.137f, 0.034f, -0.205f, -0.034f, 0.137f, -0.103f, 0.068f, -0.171f },
  { 0, 0, 0, 0.5f, -0.5f, 0, 0, 0, 0, 0, 0.5f, -0.5f },
  { 0, 1.4f, 0.4f, 1.8f, 0.8f, -0.2f, 1.2f, 0.2f, 1.6f, 0.6f, -0.4f, 1.0f },
  { 0, 0.2f, 0.7f, -0.3f, 0.6f, 0.4f, 0.9f, -0.3f, -0.15f, 0.7f, -0.5f, 0.3f },
  { 0, 0.01f, 0.02f, 0.03f, 0.04f, 0.05f, 0.06f, 0.07f, 0.08f, 0.09f, 0.1f, 0.11f },
};
const char *const SCALE_NAMES[NSCALE] = {
  "MAJOR", "MINOR", "PHRYGIAN", "DORIAN", "LYDIAN", "MIXOLYDIAN", "LOCRIAN", "HARM MINOR",
  "MELOD MINOR", "PHRYG DOM", "DOUBLE HARM", "HUNGARIAN", "PENTA MAJOR", "PENTA MINOR", "BLUES", "WHOLE TONE",
  "IN SEN", "HIRAJOSHI", "IWATO", "EGYPTIAN", "DIMINISHED", "DIM HALF", "SUPER LOCRIAN", "CHROMATIC",
};

const uint8_t *scale_tab(int scale) { return SCALES[clampi(scale, 0, NSCALE - 1)]; }
int scale_note(int scale, int key, int degree, int base)
{
  const uint8_t *s = SCALES[clampi(scale, 0, NSCALE - 1)];
  int n = s[0], oct = degree >= 0 ? degree / n : -((-degree + n - 1) / n);
  int d = degree - oct * n;
  return base - base % 12 + key + oct * 12 + s[1 + d];
}
int scale_fold(int scale, int key, int note)
{
  const uint8_t *s = SCALES[clampi(scale, 0, NSCALE - 1)];
  int best = note, bd = 99;
  for (int o = -1; o <= 1; o++)
    for (int i = 0; i < s[0]; i++) {
      int c = (note - note % 12) + o * 12 + key + s[1 + i];
      int d = c > note ? c - note : note - c;
      if (d < bd || (d == bd && c < best)) { bd = d; best = c; }
    }
  return best;
}

uint32_t s_pack_a(int vel, int len, int off, int rep, int ramp)
{
  return (uint32_t)clampi(vel, 0, 127) | (uint32_t)clampi(len, 0, 255) << 8 | (uint32_t)(uint8_t)(int8_t)clampi(off, -32, 31) << 16 |
         (uint32_t)clampi(rep - 1, 0, 15) << 24 | (uint32_t)(clampi(ramp, -8, 7) & 15) << 28;
}
uint32_t s_pack_b(int pitch, int chance, int cond, int dev)
{
  return (uint32_t)(uint8_t)(int8_t)clampi(pitch, -64, 63) | (uint32_t)(100 - clampi(chance, 0, 100)) << 8 |
         (uint32_t)clampi(cond, 0, C_COUNT - 1) << 16 | (uint32_t)clampi(dev, 0, 127) << 24;
}
uint32_t r_pack_a(int len, int rate, int dir, int swing)
{
  return (uint32_t)clampi(len - 1, 0, 127) | (uint32_t)clampi(rate, 0, RT_COUNT - 1) << 8 | (uint32_t)clampi(dir, 0, DIR_COUNT - 1) << 16 |
         (uint32_t)clampi(swing, 0, 100) << 24;
}
uint32_t r_pack_b(int note, int mute, int solo, int group)
{
  return (uint32_t)clampi(note, 0, 127) | (uint32_t)(mute & 1) << 8 | (uint32_t)(solo & 1) << 9 | (uint32_t)(group & 3) << 16;
}

void live_push(int track, int note, int vel, int on)
{
  uint32_t w = LQ_w;
  if (w - LQ_r >= QN) return;
  live_note *q = &LQ[w % QN];
  q->track = (uint8_t)track; q->note = (uint8_t)note; q->vel = (uint8_t)vel; q->on = (uint8_t)on;
  VIBE_RELEASE();
  LQ_w = w + 1;
}

/* ================================================================================================================ */
/* audio flow from here on                                                                                           */
/* ================================================================================================================ */
static float SR = 48000.0f;
bev BEV[NT][NBEV];
int AUT_S[NT][2]; float AUT_V[NT][2];
volatile uint32_t SEQ_TRICK, SEQ_BUILDN, SEQ_LANDN, SEQ_BSTOPN; double SEQ_BUILD_AT, SEQ_LAND_AT;
volatile uint32_t AUT_HOLD[NT], AUT_LAUNCH[NT];
static int build_prev[NT];
int BEVN[NT];
seq_info SEQ;

typedef struct { double next; int pos, dir; uint32_t loops; int prev; } rowplay;
typedef struct { double t; float vel; uint32_t lock; uint8_t on, note, row, legato; } pend;
#define NPEND 192
static rowplay RP[NT][NROW];
static pend PQ[NT][NPEND];
static int PQN[NT];
static int cur_clip[NT] = { -1, -1, -1, -1, -1, -1, -1, -1 }, next_clip[NT] = { -2, -2, -2, -2, -2, -2, -2, -2 };
static double clip_t0[NT];
static uint32_t join_seen[NT], clip_seen[NT], scene_seen, play_seen, aud_seen;
static int playing;
static double tick;                 /* now */
static double horizon;              /* everything before it is scheduled */
static int scene_cur = -1, scene_bars = 0; static uint32_t scene_f;      /* the scene, the bars it has left, and the length and THEN they were counted from */
static int scene_wait;              /* a scene was picked while playing: it starts at the next bar, and its bars count from there */
static double scene_bar_next = 0, scene_t0 = 0;      /* the scene's next bar, and the tick it began at */
static uint32_t rng = 0x1234567u;
static inline uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

#define LOOK 32.0                   /* ticks of look-ahead: room for negative offsets */
#define BAR ((double)bar16() * (PPQ / 4))
const int METER_16[NMETER] = { 16, 12, 20, 14, 12, 28, 18 };
const char *const METER_NAMES[NMETER] = { "4/4", "3/4", "5/4", "7/8", "6/8", "7/4", "9/8" };
const char *const SCENE_NAMES[NSCN] = { "INTRO", "GROOVE", "BUILD", "DROP", "BREAK", "BUILD 2", "DROP 2", "TWIST", "OUTRO", "VERSE",
  "CHORUS", "BRIDGE", "HOOK", "FILL", "RISE", "PEAK", "CALM", "DARK", "SOLO", "JAM", "THEME", "END",
  "INTRO 2", "GROOVE 2", "BREAK 2", "TWIST 2", "OUTRO 2", "VERSE 2", "CHORUS 2", "BUILD 3", "DROP 3", "GROOVE 3" };
const char *scene_name(int i)
{
  i &= NCLIP - 1; int k = SONG_SCN[i];
  return k > 0 && k <= NSCN ? SCENE_NAMES[k - 1] : SCENE_NAMES[i];
}
int bar16(void) { return METER_16[SONG_METER % NMETER]; }

void seq_init(float sr)
{
  SR = sr;
  for (int t = 0; t < NT; t++) { VZ.cur_clip[t] = -1; AUT_S[t][0] = AUT_S[t][1] = -1; }
}

volatile float REC_SKIP[NT][NROW]; volatile uint32_t REC_SKIPN[NT][NROW]; static uint32_t skip_seen[NT][NROW];
static void push(int t, double when, int on, int note, int row, float vel, uint32_t lock, int legato)
{
  if (PQN[t] >= NPEND) return;
  pend *p = &PQ[t][PQN[t]++];
  p->t = when; p->on = (uint8_t)on; p->note = (uint8_t)clampi(note, 0, 127); p->row = (uint8_t)row; p->vel = vel;
  p->lock = lock; p->legato = (uint8_t)legato;
}

static int build_from[NT];                /* the clip (from 1) whose lane began a build */
static void clip_start(int t, int c, double t0)
{
  if (build_from[t] && build_from[t] != c + 1) { build_from[t] = 0; if (c >= 0) { SEQ_LAND_AT = t0; SEQ_LANDN++; } else SEQ_BSTOPN++; }      /* you went on before its build was over: it lands here */
  if (cur_clip[t] >= 0) {               /* notes of the old clip still waiting: only their note-offs stay */
    int k = 0;
    for (int i = 0; i < PQN[t]; i++) if (!PQ[t][i].on) {
      pend q = PQ[t][i];                  /* the old clip ends here: its notes too, a tied one just after, to carry on */
      if (q.t > t0) q.t = q.legato == 2 ? t0 + 0.5 : t0 - 0.5;
      PQ[t][k++] = q;
    }
    PQN[t] = k;
  }
  cur_clip[t] = c; clip_t0[t] = t0; VZ.clip_start[t] = (float)t0; AUT_LAUNCH[t]++;
  for (int r = 0; r < NROW; r++) skip_seen[t][r] = REC_SKIPN[t][r];
  if (c < 0) return;
  const clip_t *cl = &SONG.clip[t][c];
  for (int r = 0; r < NROW; r++) {
    rowplay *rp = &RP[t][r];
    rp->next = t0; rp->loops = 0; rp->prev = 1; rp->dir = 1;
    rp->pos = R_DIR(cl->row[r]) == DIR_BACK ? R_LEN(cl->row[r]) - 1 : 0;
  }
}

static void clip_join(int t, int c)                   /* where it would be, had it started with the scene */
{
  double t0 = scene_t0 <= tick ? scene_t0 : (double)((long)(tick / BAR)) * BAR;
  clip_start(t, c, t0);
  for (int r = 0; r < NROW; r++) {
    rowplay *rp = &RP[t][r]; row_t rw = SONG.clip[t][c].row[r]; int len = R_LEN(rw), tps = RATE_TICKS[R_RATE(rw)];
    int k = (int)((tick - t0) / (double)tps); if (t0 + (double)k * tps < tick) k++;
    rp->next = t0 + (double)k * tps; rp->loops = (uint32_t)(k / len); rp->pos = R_DIR(rw) == DIR_BACK ? len - 1 - k % len : k % len;
  }
}

static int cond_ok(int c, rowplay *rp)
{
  uint32_t L = rp->loops;
  switch (c) {
  case C_ALWAYS: return 1;
  case C_1_2: return L % 2 == 0; case C_2_2: return L % 2 == 1;
  case C_1_3: return L % 3 == 0; case C_2_3: return L % 3 == 1; case C_3_3: return L % 3 == 2;
  case C_1_4: return L % 4 == 0; case C_2_4: return L % 4 == 1; case C_3_4: return L % 4 == 2; case C_4_4: return L % 4 == 3;
  case C_FILL: return REQ.fill != 0; case C_NOFILL: return REQ.fill == 0;
  case C_FIRST: return L == 0; case C_NOFIRST: return L != 0;
  case C_PREV: return rp->prev; case C_NOPREV: return !rp->prev;
  }
  return 1;
}

/* one step of one row, at its grid time g */
static void row_step(int t, int r, const clip_t *cl, double g, int any_solo)
{
  rowplay *rp = &RP[t][r];
  row_t rw = cl->row[r];
  int len = R_LEN(rw), tps = RATE_TICKS[R_RATE(rw)];
  int pos = rp->pos;
  step_t s = cl->st[r][pos];
  VZ.row_pos[t][r] = pos;
  /* advance first */
  int dir = R_DIR(rw), np = pos;
  if (dir == DIR_FWD) { np = pos + 1; if (np >= len) { np = 0; rp->loops++; } }
  else if (dir == DIR_BACK) { np = pos - 1; if (np < 0) { np = len - 1; rp->loops++; } }
  else if (dir == DIR_PING) {
    np = pos + rp->dir;
    if (np >= len) { rp->dir = -1; np = len > 1 ? len - 2 : 0; }
    if (np < 0) { rp->dir = 1; np = len > 1 ? 1 : 0; rp->loops++; }
  } else if (dir == DIR_PEND) {           /* like ping-pong, but the ends play twice: 1 2 3 4 4 3 2 1 1 */
    np = pos + rp->dir;
    if (np >= len) { rp->dir = -1; np = len - 1; }
    if (np < 0) { rp->dir = 1; np = 0; rp->loops++; }
  } else if (dir == DIR_WALK) {           /* a drunk walk: a step on or back, now and then a jump */
    uint32_t u = rnd() % 8u; np = pos + (u < 5 ? 1 : u < 7 ? -1 : 2);
    if (np >= len) { np -= len; rp->loops++; } if (np < 0) np += len;
  } else { np = (int)(rnd() % (uint32_t)len); if (pos == len - 1) rp->loops++; }
  rp->pos = np;
  rp->next = g + tps;

  { uint32_t (*seen)[NROW] = skip_seen; if (seen[t][r] != REC_SKIPN[t][r]) { double d = g - (double)REC_SKIP[t][r]; if (d > -0.5 * tps) seen[t][r] = REC_SKIPN[t][r]; if (d > -0.5 * tps && d < 0.5 * tps) return; } }
  int vel = S_VEL(s);
  if (!vel || R_MUTE(rw) || (any_solo && !R_SOLO(rw))) return;
  int c = S_COND(s);
  if (c != C_ALWAYS) { int ok = cond_ok(c, rp); if (c != C_PREV && c != C_NOPREV) rp->prev = ok; if (!ok) return; }
  int ch = S_CHANCE(s);
  if (ch < 100) { int ok = (int)(rnd() % 100) < ch; rp->prev = ok; if (!ok) return; }
  int grp = R_GROUP(rw);
  if (grp) {                              /* play one: of the rows in the group with a step here, one wins */
    int cand[NROW], nc = 0, me = -1;
    for (int k = 0; k < NROW; k++) {
      row_t o = cl->row[k];
      if (R_GROUP(o) != grp) continue;
      int op = k == r ? pos : RP[t][k].pos - 1;
      if (k != r) { if (op < 0) op = R_LEN(o) - 1; if (RATE_TICKS[R_RATE(o)] != tps) continue; }
      if (S_VEL(cl->st[k][op % R_LEN(o)])) { if (k == r) me = nc; cand[nc++] = k; }
    }
    if (nc > 1) {
      uint32_t h = (uint32_t)(int64_t)g * 2654435761u ^ (uint32_t)(t * 977 + grp * 131);
      h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
      if ((int)(h % (uint32_t)nc) != me) return;
    }
  }
  /* timing: swing on the odd steps, the offset */
  int sw = R_SWING(rw) ? R_SWING(rw) : (int)(SONG.swing * 100.0f);
  double when = g + ((pos & 1) ? (double)sw * 0.01 * tps * 0.5 : 0.0) + (double)S_OFF(s) * tps / 64.0;
  double steps = S_LEN(s) ? (double)S_LEN(s) / 16.0 : 1.0;
  int tie = S_LEN(s) == S_TIE;
  if (tie) {                              /* TIE: held until the row's next note, or round the whole row */
    int L = R_LEN(rw) > 0 ? R_LEN(rw) : 1, k = 1;
    while (k < L && !S_VEL(cl->st[r][(pos + k) % L])) k++;
    steps = (double)k;
  }
  double dur = steps * tps;
  int dev = S_DEV(s);
  int reps = S_REP(s), ramp = S_RAMP(s);
  int note;
  if (SONG.trk[t].engine == E_DRUM) note = 60 + S_PITCH(s);
  else note = mind_map(t, R_NOTE(rw) + S_PITCH(s), g);
  uint32_t lock = LOCK_REF(cl - SONG.clip[t], r, pos);   /* the engines look the step's locks up */
  /* legato: this note reaches the next one on the row */
  int legato = steps > 1.01;
  for (int k = 0; k < reps; k++) {
    float v = (float)vel;
    if (dev) v += ((float)(rnd() % 2001) / 1000.0f - 1.0f) * (float)dev;
    v += (float)(ramp * k) * 16.0f / (float)(reps > 1 ? reps - 1 : 1) * (ramp ? 1.0f : 0.0f) / 2.0f;
    v = clampf(v, 1.0f, 127.0f) / 127.0f;
    double on = when + (double)k * (tps / (double)reps);
    double gl = reps > 1 ? tps / (double)reps * 0.55 : tie ? dur + tps * 0.02 : dur * 0.94;
    /* a tied note ends just after this one starts: the same note here carries it on, no new attack */
    int carried = 0;
    if (reps == 1) for (int i = 0; i < PQN[t]; i++) { pend *q = &PQ[t][i];
      if (!q->on && q->legato == 2 && q->note == (uint8_t)clampi(note, 0, 127) && q->row == (uint8_t)r && q->t > on - 1.0 && q->t < on + tps * 0.04) { PQ[t][i] = PQ[t][--PQN[t]]; carried = 1; break; } }
    if (!carried) push(t, on, 1, note, r, v, lock, legato && reps == 1);
    push(t, on + gl, 0, note, r, 0, 0, tie && reps == 1 ? 2 : 0);   /* 2: a tied note's end, the next can carry it */
  }
  VZ.row_hits[t][r]++;
}

static void sched(double h)
{
  for (int t = 0; t < NT; t++) {
    int c = cur_clip[t];
    if (c < 0) continue;
    const clip_t *cl = &SONG.clip[t][c];
    int any_solo = 0;
    for (int r = 0; r < NROW; r++) if (R_SOLO(cl->row[r])) any_solo = 1;
    for (int r = 0; r < NROW; r++) {
      int guard = 64;
      while (RP[t][r].next - LOOK <= h && guard--) row_step(t, r, cl, RP[t][r].next, any_solo);
    }
  }
}

static void scene_set(int s)
{
  scene_cur = s; VZ.scene = s;
  uint32_t f = SONG.scene_follow[s]; scene_f = f & 0xFFFF;
  scene_bars = (f & 0xFF) ? (int)(f >> 8 & 0xFF) : 0; VZ.sc_left = scene_bars;
}
/* the clips of a scene are next; one that stops the tracks it has no clip for stops them */
static uint8_t by_hand[NT];               /* clips started or stopped one by one: the song playing itself leaves them, until a scene is played */
static void scene_next(int s)
{
  int stop = SONG.scene_follow[s] >> 16 & 1;
  for (int t = 0; t < NT; t++) if (by_hand[t]) continue; else if (SONG.clip[t][s].used) next_clip[t] = s; else if (stop) next_clip[t] = -1;
  scene_set(s);
}
void seq_moved(const int *map)
{
  for (int t = 0; t < NT; t++) {
    if (cur_clip[t] >= 0) cur_clip[t] = map[cur_clip[t]]; if (next_clip[t] >= 0) next_clip[t] = map[next_clip[t]];
    if (VZ.cur_clip[t] >= 0) VZ.cur_clip[t] = map[VZ.cur_clip[t]]; }
  if (scene_cur >= 0) { scene_cur = map[scene_cur]; VZ.scene = scene_cur; }
}
static int pass_by(int s)                  /* the song plays itself: an empty scene on the way is passed by */
{
  for (int k = 0; k < NCLIP && scene_blank(s); k++) { int n = (int)(SONG.scene_follow[s] & 0xFF) - 1; if (n < 0 || n >= NCLIP) break; s = n; }
  return s;
}
/* not playing: what was picked waits as the clips to start with */
static void clips_settle(void)
{
  for (int t = 0; t < NT; t++) if (next_clip[t] != -2) { cur_clip[t] = next_clip[t]; next_clip[t] = -2; }
  scene_wait = 0;
}
/* every clip starts from its beginning, and so does the scene; with nothing chosen: the scene it was on, or the first */
static void start_clips(double t0)
{
  int picked = scene_wait; clips_settle(); scene_t0 = t0;
  int any = 0;
  for (int t = 0; t < NT; t++) if (cur_clip[t] >= 0) { if (SONG.clip[t][cur_clip[t]].used) any = 1; else cur_clip[t] = -1; }      /* (a clip emptied since does not start) */
  if (!any) { for (int t = 0; t < NT; t++) by_hand[t] = 0; int s = scene_cur >= 0 ? scene_cur : 0;
    if (!picked) { s = pass_by(s); for (int k = 0; k < NCLIP && scene_blank(s); k++) s = (s + 1) % NCLIP; }      /* PLAY on an empty scene: the first that has something */
    for (int t = 0; t < NT; t++) if (SONG.clip[t][s].used) cur_clip[t] = s; scene_cur = s; }
  if (scene_cur >= 0) scene_set(scene_cur);
  for (int t = 0; t < NT; t++) { int c = cur_clip[t]; cur_clip[t] = -1; if (c >= 0) clip_start(t, c, t0); }
}

void seq_all_off(void)
{
  for (int t = 0; t < NT; t++) {
    int k = 0;
    for (int i = 0; i < PQN[t]; i++) if (!PQ[t][i].on) { PQ[t][k] = PQ[t][i]; PQ[t][k].t = tick; k++; }
    PQN[t] = k;
  }
}

/* another song came: the places the old one played in are forgotten. One opened while it plays goes on where it has clips */
static void fresh_song(int opened)
{
  int any = 0;
  for (int t = 0; t < NT; t++) { by_hand[t] = 0; next_clip[t] = -2;
    if (cur_clip[t] >= 0 && !(opened && SONG.clip[t][cur_clip[t]].used)) cur_clip[t] = -1;
    VZ.cur_clip[t] = cur_clip[t]; any |= cur_clip[t] >= 0; }
  scene_wait = 0; seq_all_off();
  if (any) return;
  scene_cur = -1; VZ.scene = -1; scene_bars = 0; VZ.sc_left = 0;
  if (opened && playing) for (int s = 0; s < NCLIP; s++) if (!scene_blank(s)) { scene_next(s); scene_wait = 1; break; }
}

void seq_block(int n)
{
  const vibe_transport_info *tp = vibe_transport();
  float bpm = (tp->has && tp->bpm > 0) ? tp->bpm : SONG.bpm;
  bpm = clampf(bpm, 40.0f, 300.0f);
  double tps = (double)bpm * PPQ / 60.0 / (double)SR;       /* ticks per sample */
  SEQ.bpm = bpm; SEQ.tps = tps;
  SEQ.step_sec = 15.0f / bpm;
  for (int t = 0; t < NT; t++) BEVN[t] = 0;
  SEQ.started = 0;

  /* clip and scene requests: before play / stop, so a scene picked together with PLAY is the one that starts */
  static uint32_t fresh_seen; uint32_t fr = REQ.fresh;
  if (fr != fresh_seen) { fresh_seen = fr; fresh_song((fr & 255) == 2); }
  for (int t = 0; t < NT; t++) {
    uint32_t q = REQ.clip_req[t];
    if (q != clip_seen[t]) { clip_seen[t] = q; int c = (int)(q & 0xFF);
      by_hand[t] = 1; next_clip[t] = c == CLIP_STAY ? -2 : c - 1; }
  }
  uint32_t sq = REQ.scene_req;
  if (sq != scene_seen) {
    scene_seen = sq;
    int s = (int)(sq & 0xFF) - 1;
    if (s >= 0 && s < NCLIP) { for (int t = 0; t < NT; t++) by_hand[t] = 0; scene_next(s); scene_wait = 1; }
  }

  /* play / stop: the host's transport leads when it has one */
  uint32_t pr = REQ.play;
  if (tp->has && tp->playing) {
    double ht = tp->beat * PPQ;
    if (!playing) {
      playing = 1; tick = ht; horizon = ht; SEQ.started = 1;
      start_clips((double)((long)(ht / BAR)) * BAR);
      scene_bar_next = ((long)(ht / BAR) + 1) * BAR;
    } else if (ht < tick - 2 || ht > tick + 48) {           /* the host jumped: put every row where it would be */
      tick = ht; horizon = ht;
      for (int t = 0; t < NT; t++) if (cur_clip[t] >= 0) clip_start(t, cur_clip[t], (double)((long)(ht / BAR)) * BAR);
      sched(ht);
      for (int t = 0; t < NT; t++) PQN[t] = 0;
    } else tick = ht;
  } else if (tp->has && !tp->playing && playing && tp->bpm > 0 && pr == play_seen) {
    playing = 0; seq_all_off();
  } else if (pr != play_seen) {
    play_seen = pr;
    if ((pr & 1) && !playing) {
      playing = 1; tick = 0; horizon = 0; SEQ.started = 1; scene_bar_next = BAR;
      start_clips(0);
    } else if (!(pr & 1) && playing) { playing = 0; seq_all_off(); }
  }

  if (!playing) clips_settle();

  /* live keys and auditions: now */
  uint32_t w = LQ_w;
  VIBE_ACQUIRE();
  for (uint32_t k = LQ_r; k != w; k++) {
    live_note *q = &LQ[k % QN];
    int t = q->track & 7;
    if (BEVN[t] >= NBEV) continue;
    bev *b = &BEV[t][BEVN[t]++];
    int note = q->note, row = 0;
    if (SONG.trk[t].engine == E_DRUM) { row = note % 12 < 8 ? note % 12 : (note % 12) - 4; note = 60; }
    b->frame = 0; b->on = q->on; b->note = (uint8_t)note; b->row = (uint8_t)row; b->vel = (float)q->vel / 127.0f;
    b->lock = 0; b->legato = 0;
    /* down and up within one block: the up at its end, or the sort below would put it first and the note would hang */
    if (!q->on) for (int j = 0; j < BEVN[t] - 1; j++) if (BEV[t][j].on && BEV[t][j].note == b->note && BEV[t][j].row == b->row) { b->frame = n - 1; break; }
    if (q->on) { VZ.hits[t]++; VZ.last_note[t] = q->note; if (SONG.trk[t].engine == E_DRUM) VZ.row_hits[t][row & 7]++; }
  }
  VIBE_RELEASE();
  LQ_r = w;

  if (!playing) {                          /* stopped: let held notes end */
    for (int t = 0; t < NT; t++) AUT_S[t][0] = AUT_S[t][1] = -1;
    for (int t = 0; t < NT; t++) {
      for (int i = 0; i < PQN[t] && BEVN[t] < NBEV; i++) if (!PQ[t][i].on) {
        bev *b = &BEV[t][BEVN[t]++]; b->frame = 0; b->on = 0; b->note = PQ[t][i].note; b->row = PQ[t][i].row; b->vel = 0; b->lock = 0; b->legato = 0;
      }
      PQN[t] = 0;
    }
    VZ.playing = 0;
    for (int t = 0; t < NT; t++) VZ.cur_clip[t] = cur_clip[t];
    SEQ.playing = 0;
    return;
  }

  double t1 = tick + tps * n;
  /* bar boundaries: clip switches and the scene's follow action */
  double nb = ((long)((horizon + LOOK) / BAR) + 1) * BAR;
  if (nb - LOOK <= t1 + LOOK) {
    if (scene_wait) { scene_wait = 0; scene_bar_next = nb + BAR; scene_t0 = nb; }        /* the picked scene's first bar */
    else if (nb >= scene_bar_next) {
      scene_bar_next = nb + BAR;
      uint32_t f = scene_cur >= 0 ? SONG.scene_follow[scene_cur] & 0xFFFF : 0;
      if (f != scene_f) {                    /* its length was changed while it plays: counted anew from where the scene began */
        int len = f & 0xFF ? (int)(f >> 8) : 0, e = (int)((nb - scene_t0) / BAR + 0.5); if (e < 1) e = 1;
        scene_f = f; scene_bars = len ? len - (e - 1) % len : 0; }
      int over = scene_bars > 0 && --scene_bars == 0;
      if (over && REQ.hold) scene_bars = (int)(SONG.scene_follow[scene_cur >= 0 ? scene_cur : 0] >> 8 & 0xFF);      /* held: its bars again; let go, the song goes on at their end */
      else if (over) {
        int s = (int)(SONG.scene_follow[scene_cur >= 0 ? scene_cur : 0] & 0xFF) - 1;
        if (s >= 0 && s < NCLIP) s = pass_by(s);
        int own = 0; for (int t = 0; t < NT; t++) own += by_hand[t];
        if (s >= 0 && s < NCLIP && own < NT) { scene_next(s); scene_t0 = nb; }            /* (every track picked by hand: no scene to go on from) */
      }
      VZ.sc_left = scene_bars;
    }
    for (int t = 0; t < NT; t++) if (next_clip[t] != -2) {
      /* the old clip may already have steps scheduled at or after the bar: drop those note-ons */
      int k = 0;
      for (int i = 0; i < PQN[t]; i++) if (!(PQ[t][i].on && PQ[t][i].t >= nb - 0.001)) {
        pend q = PQ[t][i];              /* its notes end at the bar too; a tied one just after, so the new clip can carry it */
        if (!q.on && q.t > nb) q.t = q.legato == 2 ? nb + 0.5 : nb - 0.5;
        PQ[t][k++] = q;
      }
      PQN[t] = k;
      int c = next_clip[t]; next_clip[t] = -2;
      int keep = cur_clip[t] >= 0;
      cur_clip[t] = -1;
      (void)keep;
      if (c >= 0) clip_start(t, c, nb);
    }
  }
  /* a silent track whose clip in this scene gets its first steps, or one that is recorded into: in at once, in step */
  for (int t = 0; t < NT; t++) {
    uint32_t q = REQ.join_req[t]; int c = -1;
    if (q != join_seen[t]) { join_seen[t] = q; c = (int)(q & 0xFF) - 1; }
    if (c < 0 && scene_cur >= 0 && !by_hand[t] && SONG.clip[t][scene_cur].used) c = scene_cur;
    if (c >= 0 && c < NCLIP && cur_clip[t] < 0 && next_clip[t] == -2) clip_join(t, c);
  }
  sched(t1 + LOOK);
  horizon = t1 + LOOK;

  /* this block's notes */
  for (int t = 0; t < NT; t++) {
    int k = 0;
    for (int i = 0; i < PQN[t]; i++) {
      pend *p = &PQ[t][i];
      if (p->t < t1) {
        if (BEVN[t] < NBEV) {
          bev *b = &BEV[t][BEVN[t]++];
          int f = (int)((p->t - tick) / tps); b->frame = clampi(f, 0, n - 1);
          b->on = p->on; b->note = p->note; b->row = p->row; b->vel = p->vel; b->lock = p->lock; b->legato = p->legato;
          if (p->on) { VZ.hits[t]++; VZ.last_note[t] = p->note; }
        }
      } else PQ[t][k++] = *p;
    }
    PQN[t] = k;
    /* in time order (insertion sort: the lists are short) */
    for (int i = 1; i < BEVN[t]; i++) {
      bev x = BEV[t][i]; int j = i - 1;
      while (j >= 0 && (BEV[t][j].frame > x.frame || (BEV[t][j].frame == x.frame && BEV[t][j].on && !x.on))) { BEV[t][j + 1] = BEV[t][j]; j--; }
      BEV[t][j + 1] = x;
    }
  }
  SEQ.tick0 = tick;
  uint32_t trick = 0;
  /* the clips' automation: the lane's value at this sixteenth */
  for (int t = 0; t < NT; t++) {
    AUT_S[t][0] = AUT_S[t][1] = -1;
    int c = cur_clip[t]; if (c < 0) continue;
    const clip_t *cl = &SONG.clip[t][c];
    int len = (int)cl->length; if (len < 1) len = 1;
    long pos = (long)((tick - clip_t0[t]) / (PPQ / 4)); if (pos < 0) pos = 0;
    int i = (int)(pos % len);
    uint32_t hold = AUT_HOLD[t] >> 8 == (AUT_LAUNCH[t] & 0xFFFFFF) ? AUT_HOLD[t] & 3u : 0u;   /* lanes a hand took over, until the clip starts again */
    for (int k = 0; k < 2; k++) if (cl->aut_slot[k] && cl->aut[k][i] && !(hold >> k & 1)) {
      int sl = (int)cl->aut_slot[k] - 1, q = cl->aut[k][i] - 1;
      if (sl == AUT_TRICKS) {
        if (q >= 1 && q <= TR_COUNT) trick |= 1u << (q - 1);
        int b = q == TR_COUNT + 1; if (b && !build_prev[t]) { SEQ_BUILD_AT = clip_t0[t] + (double)pos * (PPQ / 4); SEQ_BUILDN++; build_from[t] = c + 1; } build_prev[t] = b;
        continue;
      }
      AUT_S[t][k] = sl; AUT_V[t][k] = (float)q / 254.0f;
    }
  }
  SEQ_TRICK = trick;
  tick = t1;
  SEQ.playing = 1;
  VZ.playing = 1;
  VZ.tick = tick; VZ.tickf = (float)tick;
  VZ.bar = (int)(tick / BAR);
  VZ.beat16 = (int)((tick - (double)VZ.bar * BAR) / (PPQ / 4));
  MIND_NOW = mind_step_at(tick);
  for (int t = 0; t < NT; t++) VZ.cur_clip[t] = cur_clip[t];
}

double seq_tick_now(void) { return tick; }
double seq_bar_ticks(void) { return BAR; }

/* ---- parameter locks ---------------------------------------------------------------------------------------------- */
#define XL_KEY(r, s) ((uint32_t)(r) << 29 | (uint32_t)(s) << 22)
int step_locks(int t, uint32_t ref, int *slot, float *val)
{
  if (!(ref & 0x80000000u)) return 0;
  int c = (int)(ref >> 16 & 7), r = (int)(ref >> 8 & 7), s = (int)(ref & 0x7F), n = 0;
  const clip_t *cl = &SONG.clip[t][c];
  step_t st = cl->st[r][s];
  if (S_LOCKP(st)) { slot[n] = S_LOCKP(st) - 1; val[n] = S_LOCKV(st); n++; }
  uint32_t key = XL_KEY(r, s);
  for (int i = 0; i < NXL && n < NLK; i++) { uint32_t x = cl->xl[i]; if (x && (x & 0xFFC00000u) == key) { slot[n] = (int)(x >> 15 & 0x7F); val[n] = (float)((int)(x & 0x7FFF) - 1) / 32766.0f; n++; } }
  return n;
}
int lock_find(int t, int c, int r, int s, int slot, float *v)
{
  int sl[NLK]; float vl[NLK]; int n = step_locks(t, LOCK_REF(c, r, s), sl, vl);
  for (int i = 0; i < n; i++) if (sl[i] == slot) { if (v) *v = vl[i]; return 1; }
  return 0;
}
int lock_set(int t, int c, int r, int s, int slot, float v)
{
  clip_t *cl = &SONG.clip[t][c]; step_t *st = &cl->st[r][s];
  v = clampf(v, 0, 1);
  if (!S_LOCKP(*st) || S_LOCKP(*st) == slot + 1) { st->c = (uint32_t)(slot + 1) | (uint32_t)(v * 65535.0f) << 16; return 1; }
  uint32_t key = XL_KEY(r, s), have = 1; int free_ = -1;
  for (int i = 0; i < NXL; i++) { uint32_t x = cl->xl[i];
    if (!x) { if (free_ < 0) free_ = i; continue; }
    if ((x & 0xFFC00000u) == key) { if ((int)(x >> 15 & 0x7F) == slot) { cl->xl[i] = key | (uint32_t)slot << 15 | ((uint32_t)(v * 32766.0f) + 1); return 1; } have++; } }
  if (have >= NLK || free_ < 0) return 0;
  cl->xl[free_] = key | (uint32_t)slot << 15 | ((uint32_t)(v * 32766.0f) + 1);   /* never 0: 0 is a free entry */
  return 1;
}
void lock_clear(int t, int c, int r, int s)
{
  clip_t *cl = &SONG.clip[t][c]; cl->st[r][s].c = 0;
  uint32_t key = XL_KEY(r, s);
  for (int i = 0; i < NXL; i++) if (cl->xl[i] && (cl->xl[i] & 0xFFC00000u) == key) cl->xl[i] = 0;
}
