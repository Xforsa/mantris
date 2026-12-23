/* MANTRIS - the clip's tools (control flow): undo, pages, rows, recording, and the generators and transformations.
   Every tool keeps an undo snapshot first, so trying one is free: RETURN takes it back, SHIFT + RETURN undoes what was kept. MIT License. */
#include "mantris.h"
#include "tools.h"
#include "seq.h"
#include "io.h"
#include "tables.h"
static void clip_wipe(int t, int c);

/* ---- undo: the last 40 changes, from any page: of a clip, of tracks (sound, inserts, mix) and of the song's own values
   (tempo, key, chords, master, gates ...). ui_event looks before and after each thing you do (undo_look, undo_seen), so
   whatever it changed can be taken back; what is one change for you (a knob turned, a stroke, a take) is one here, by its tag.
   A change of a whole scene is nine of them in one group, taken back together. Each has a number: the page remembers
   the number when you came to it */
#define NUNDO 40
typedef struct { int from, to; uint32_t follow[NCLIP]; uint8_t scn[NCLIP]; } order_t;      /* kind 2: the scenes' order, names and what follows */
typedef struct { float bpm, swing; uint32_t key, scale, follow[NCLIP]; float master[16]; uint8_t gate[NGATE][GATE_N]; uint32_t gate_sel[4], spare[60]; } rest_t;
typedef struct { row_t row[NT][NCLIP][NROW]; uint32_t len[NT][NCLIP]; } rows_t;            /* a new key or meter moves the rows of every clip */
typedef struct { uint32_t mask; track_t trk[NT]; rest_t rest; rows_t rows; } set_t;        /* kind 1: the tracks in the mask; bit 8: the song's own values; bit 9: the rows */
typedef struct { int t, c, kind, tag, grp; uint32_t seq, at; union { clip_t cl; set_t set; order_t od; } u; } snap;
static snap UNDO[NUNDO];
static int und_n, und_w, grp_now, grp_id;
static uint32_t did_clip, did_set;             /* something kept what it is about to change by itself: undo_seen leaves that part */
static void scene_move(int from, int to);
uint32_t UNDO_SEQ;
int UNDO_T, UNDO_C; const char *UNDO_WHAT = "";
static snap *und_top(int back) { return und_n > back ? &UNDO[(und_w + NUNDO * 2 - 1 - back) % NUNDO] : 0; }
static snap *und_new(int t, int c, int kind, int tag, int grp, uint32_t now)
{
  snap *s = &UNDO[und_w]; s->t = t; s->c = c; s->kind = kind; s->tag = tag; s->grp = grp; s->at = now; s->seq = ++UNDO_SEQ;
  und_w = (und_w + 1) % NUNDO; if (und_n < NUNDO) und_n++;
  return s;
}
void undo_clear(void) { und_n = 0; did_clip++; did_set++; }           /* another song is here: nothing of the old one comes back into it */
void undo_push(int t, int c) { did_clip++; und_new(t, c, 0, 0, grp_now, 0)->u.cl = SONG.clip[t][c]; }
/* the sound of track t, before a change. The same thing (tag) turned again within two seconds is one change */
void undo_track(int t, int tag, uint32_t now)
{
  did_set++;
  snap *l = und_top(0); if (l && l->kind == 1 && l->t == t && l->tag == tag && now - l->at < 120) { l->at = now; return; }
  l = und_new(t, 0, 1, tag, 0, now); l->u.set.mask = 1u << t; l->u.set.trk[t] = SONG.trk[t];
}
uint32_t undo_top(void) { snap *s = und_top(0); return s ? s->seq : 0; }

/* the song's own values, without what is not a change of the music: its name, slot and whether it is saved */
static int meta(int i) { return (i >= 36 && i <= 38) || (i >= 54 && i <= 56); }
static void rest_get(rest_t *r)
{
  r->bpm = SONG.bpm; r->swing = SONG.swing; r->key = SONG.key; r->scale = SONG.scale;
  for (int i = 0; i < NCLIP; i++) r->follow[i] = SONG.scene_follow[i];
  for (int i = 0; i < 16; i++) r->master[i] = SONG.master[i];
  for (int k = 0; k < NGATE; k++) for (int i = 0; i < GATE_N; i++) r->gate[k][i] = SONG.gate[k][i];
  for (int i = 0; i < 4; i++) r->gate_sel[i] = SONG.gate_sel[i];
  for (int i = 0; i < 60; i++) r->spare[i] = SONG.spare[i];
}
static void rows_get(rows_t *w) { for (int t = 0; t < NT; t++) for (int c = 0; c < NCLIP; c++) { for (int r = 0; r < NROW; r++) w->row[t][c][r] = SONG.clip[t][c].row[r]; w->len[t][c] = SONG.clip[t][c].length; } }
static void rows_put(const rows_t *w) { for (int t = 0; t < NT; t++) for (int c = 0; c < NCLIP; c++) { for (int r = 0; r < NROW; r++) SONG.clip[t][c].row[r] = w->row[t][c][r]; SONG.clip[t][c].length = w->len[t][c]; } }
static int differs(const void *a, const void *b, int n) { const uint32_t *x = a, *y = b; for (n /= 4; n--;) if (*x++ != *y++) return 1; return 0; }
static const char *rest_diff(const rest_t *r)            /* what is different, 0: nothing */
{
  if (r->bpm != SONG.bpm) return "TEMPO";
  if (r->swing != SONG.swing) return "SWING";
  if (r->spare[50] != SONG_METER) return "METER";
  if (r->key != SONG.key || r->scale != SONG.scale) return "KEY AND SCALE";
  if (r->spare[8] != SONG_TUNE || r->spare[9] != SONG_CENTS) return "TUNING";
  if (differs(&r->spare[10], &SONG.spare[10], 36)) return "CHORDS";
  if (differs(r->master, SONG.master, sizeof SONG.master)) return "MASTER";
  if (differs(r->gate, SONG.gate, sizeof SONG.gate) || differs(r->gate_sel, SONG.gate_sel, sizeof SONG.gate_sel)) return "GATES";
  if (differs(r->follow, SONG.scene_follow, sizeof SONG.scene_follow) || r->spare[51] != SONG.spare[51] || r->spare[52] != SONG.spare[52]) return "SCENE";
  if (differs(r->spare, SONG.spare, 32)) return "DRAWN WAVE";
  if (differs(&r->spare[20], &SONG.spare[20], 64)) return "LAB";
  for (int i = 0; i < 60; i++) if (!meta(i) && r->spare[i] != SONG.spare[i]) return "SONG";
  return 0;
}
static void rest_put(const rest_t *r)
{
  if (differs(r->spare, SONG.spare, 32)) WAVE_DIRTY = 1;
  if (differs(&r->spare[20], &SONG.spare[20], 64)) LAB_DIRTY = (1 << NLAB) - 1;
  SONG.bpm = r->bpm; SONG.swing = r->swing; SONG.key = r->key; SONG.scale = r->scale;
  for (int i = 0; i < NCLIP; i++) SONG.scene_follow[i] = r->follow[i];
  for (int i = 0; i < 16; i++) SONG.master[i] = r->master[i];
  for (int k = 0; k < NGATE; k++) for (int i = 0; i < GATE_N; i++) SONG.gate[k][i] = r->gate[k][i];
  for (int i = 0; i < 4; i++) SONG.gate_sel[i] = r->gate_sel[i];
  for (int i = 0; i < 60; i++) if (!meta(i)) SONG.spare[i] = r->spare[i];
}
/* a track: MUTE and SOLO are played, not edited, so they stay as they are */
static const char *trk_diff(const track_t *o, int t)
{
  track_t *n = &SONG.trk[t];
  if (o->engine != n->engine || differs(o->p, n->p, sizeof n->p) || differs(o->lfo_draw, n->lfo_draw, sizeof n->lfo_draw)) return "SOUND";
  if (differs(o->fx, n->fx, sizeof n->fx)) return "INSERTS";
  if (o->level != n->level || o->pan != n->pan || o->send_dly != n->send_dly || o->send_rev != n->send_rev) return "MIX";
  if (differs(o->name, n->name, sizeof n->name)) return "NAME";
  return differs(o->spare, n->spare, sizeof n->spare) ? "SOUND" : 0;
}
static void trk_put(const track_t *o, int t) { uint32_t m = SONG.trk[t].mute, s = SONG.trk[t].solo; track_t n = *o; n.mute = m; n.solo = s; SONG.trk[t] = n; }

/* what you do, looked at from outside: the state before it ... */
static struct { set_t set; clip_t cl; int t, c; uint32_t dc, ds; } EYE;
void undo_look(int t, int c) { for (int i = 0; i < NT; i++) EYE.set.trk[i] = SONG.trk[i]; rest_get(&EYE.set.rest); rows_get(&EYE.set.rows); EYE.cl = SONG.clip[t][c]; EYE.t = t; EYE.c = c; EYE.dc = did_clip; EYE.ds = did_set; }
/* ... and after: what is different goes into the list as it was. tag: the same one again (hold: whenever, else within two
   seconds) goes on with the change before. take: recording, the clip is kept once a take (or again when that was taken back) */
void undo_seen(int tag, uint32_t now, int hold, int take)
{
  static uint32_t take_seq; static int take_key = -1;
  uint32_t m = 0; int cl = 0;
  if (did_set == EYE.ds) { for (int t = 0; t < NT; t++) if (trk_diff(&EYE.set.trk[t], t)) m |= 1u << t; if (rest_diff(&EYE.set.rest)) m |= 256;
    if (m & 256 && (EYE.set.rest.key != SONG.key || EYE.set.rest.scale != SONG.scale || EYE.set.rest.spare[50] != SONG_METER)) m |= 512; }
  if (did_clip == EYE.dc) cl = differs(&EYE.cl, &SONG.clip[EYE.t][EYE.c], sizeof EYE.cl);
  if (cl && take) {
    int k = take << 6 | EYE.t << 3 | EYE.c, have = 0;
    if (k == take_key) for (int i = 0; i < und_n && !have; i++) have = und_top(i)->seq == take_seq;
    if (!have) { und_new(EYE.t, EYE.c, 0, 0, 0, now)->u.cl = EYE.cl; take_key = k; take_seq = UNDO_SEQ; }
    cl = 0; }
  if (!m && !cl) return;
  for (int k = 0; tag && k < 2; k++) {
    snap *s = und_top(k); if (!s || s->tag != tag || (!hold && now - s->at >= 120)) break;
    s->at = now;
    if (s->kind == 0 && s->t == EYE.t && s->c == EYE.c) cl = 0;
    if (s->kind == 1) { uint32_t more = m & ~s->u.set.mask; for (int t = 0; t < NT; t++) if (more >> t & 1) s->u.set.trk[t] = EYE.set.trk[t];
      if (more & 256) s->u.set.rest = EYE.set.rest; if (more & 512) s->u.set.rows = EYE.set.rows; s->u.set.mask |= more; m = 0; } }
  int g = m && cl ? ++grp_id : 0;
  if (cl) und_new(EYE.t, EYE.c, 0, tag, g, now)->u.cl = EYE.cl;
  if (m) { snap *s = und_new(EYE.t, 0, 1, tag, g, now); s->u.set = EYE.set; s->u.set.mask = m; }
}
static int und_same(const snap *s)             /* nothing to take back: it is that already (a preset turned there and back) */
{
  if (s->kind == 0) return !differs(&s->u.cl, &SONG.clip[s->t][s->c], sizeof s->u.cl);
  if (s->kind != 1) return 0;
  for (int t = 0; t < NT; t++) if (s->u.set.mask >> t & 1 && trk_diff(&s->u.set.trk[t], t)) return 0;
  return !(s->u.set.mask & 256 && rest_diff(&s->u.set.rest));
}
/* the last one back. 0: nothing; 1: a clip; 2: a track's sound or the song's values; 3: a scene. UNDO_T, UNDO_C, UNDO_WHAT: which */
int undo_pop(void)
{
  if (!und_n) return 0;
  int g = und_top(0)->grp, r = 0;
  did_clip++; did_set++; UNDO_WHAT = "";
  for (;;) {
    snap *s = und_top(0); und_w = (und_w + NUNDO - 1) % NUNDO; und_n--;
    if (s->kind == 1) {
      UNDO_T = -1;
      for (int t = 0; t < NT; t++) if (s->u.set.mask >> t & 1) { const char *w = trk_diff(&s->u.set.trk[t], t); if (w && !UNDO_WHAT[0]) { UNDO_WHAT = w; UNDO_T = t; } trk_put(&s->u.set.trk[t], t); }
      if (s->u.set.mask & 256) { const char *w = rest_diff(&s->u.set.rest); if (w) { UNDO_WHAT = w; UNDO_T = -1; } rest_put(&s->u.set.rest); }
      if (s->u.set.mask & 512) rows_put(&s->u.set.rows);
      r = 2; }
    else if (s->kind == 2) {
      if (s->u.od.from != s->u.od.to) scene_move(s->u.od.to, s->u.od.from);
      for (int i = 0; i < NCLIP; i++) { SONG.scene_follow[i] = s->u.od.follow[i]; SONG_SCN[i] = s->u.od.scn[i]; }
      r = 3; }
    else { SONG.clip[s->t][s->c] = s->u.cl; if (r != 2) { r = 1; UNDO_T = s->t; UNDO_C = s->c; } }
    if (!g || !und_n || und_top(0)->grp != g) return r;
  }
}
int undo_back(void) { while (und_n && !und_top(0)->grp && und_same(und_top(0))) { und_w = (und_w + NUNDO - 1) % NUNDO; und_n--; } return undo_pop(); }

static uint32_t rs = 0xC0FFEEu;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static float frnd(void) { return (float)(rnd() & 0xFFFF) / 65535.0f; }
static void st_clear(step_t *s) { s->a = s->b = s->c = 0; }
static void st_set(step_t *s, int vel, int len16) { s->a = s_pack_a(vel, len16, 0, 1, 0); s->b = s_pack_b(0, 100, C_ALWAYS, 0); s->c = 0; }
static void fix_len(clip_t *cl)
{
  uint32_t mx = 1; for (int r = 0; r < NROW; r++) if ((uint32_t)R_LEN(cl->row[r]) > mx) mx = (uint32_t)R_LEN(cl->row[r]);
  cl->length = mx;
  int any = 0; for (int r = 0; r < NROW; r++) for (int i = 0; i < R_LEN(cl->row[r]); i++) if (S_VEL(cl->st[r][i])) any = 1;
  cl->used = (uint32_t)any;
}
static void row_len_set(clip_t *cl, int r, int len) { row_t *w = &cl->row[r]; w->a = r_pack_a(clampi(len, 1, NSTEP), R_RATE(*w), R_DIR(*w), R_SWING(*w)); }
static void step_put(step_t *s, int vel, int len, int off, int rep, int ramp, int pitch, int ch, int cond, int dev)
{ s->a = s_pack_a(clampi(vel, 0, 127), clampi(len, 0, 255), clampi(off, -64, 64), clampi(rep, 1, 16), clampi(ramp, -8, 7)); s->b = s_pack_b(pitch, clampi(ch, 0, 100), cond, clampi(dev, 0, 100)); }
#define SA(s) S_VEL(s), S_LEN(s), S_OFF(s), S_REP(s), S_RAMP(s), S_PITCH(s), S_CHANCE(s), S_COND(s), S_DEV(s)

/* ---- pages and rows ------------------------------------------------------------------------------------------- */
static step_t PAGE[NROW][16]; static int page_full;
void page_copy(int t, int c, int pg) { for (int r = 0; r < NROW; r++) for (int i = 0; i < 16; i++) PAGE[r][i] = SONG.clip[t][c].st[r][pg * 16 + i]; page_full = 1; }
int page_paste(int t, int c, int pg)
{
  if (!page_full) return 0;
  undo_push(t, c);
  clip_t *cl = &SONG.clip[t][c];
  for (int r = 0; r < NROW; r++) { for (int i = 0; i < 16; i++) cl->st[r][pg * 16 + i] = PAGE[r][i]; if (R_LEN(cl->row[r]) < pg * 16 + 16) row_len_set(cl, r, pg * 16 + 16); }
  fix_len(cl); return 1;
}
int clip_double(int t, int c)                 /* Double Loop: the clip twice as long, the second half a copy */
{
  clip_t *cl = &SONG.clip[t][c];
  int ok = 0;
  undo_push(t, c);
  for (int r = 0; r < NROW; r++) {
    int len = R_LEN(cl->row[r]); if (len * 2 > NSTEP) continue;
    for (int i = 0; i < len; i++) cl->st[r][len + i] = cl->st[r][i];
    row_len_set(cl, r, len * 2); ok = 1;
  }
  fix_len(cl); return ok;
}
void row_clear(int t, int c, int r) { undo_push(t, c); clip_t *cl = &SONG.clip[t][c]; for (int i = 0; i < NSTEP; i++) st_clear(&cl->st[r][i]); fix_len(cl); }
int row_duplicate(int t, int c, int r)        /* into the next empty row */
{
  clip_t *cl = &SONG.clip[t][c];
  for (int k = 1; k < NROW; k++) {
    int d = (r + k) % NROW, empty = 1;
    for (int i = 0; i < NSTEP; i++) if (S_VEL(cl->st[d][i])) { empty = 0; break; }
    if (!empty) continue;
    undo_push(t, c);
    for (int i = 0; i < NSTEP; i++) cl->st[d][i] = cl->st[r][i];
    cl->row[d] = cl->row[r];
    if (SONG.trk[t].engine != E_DRUM) cl->row[d].b = r_pack_b(R_NOTE(cl->row[r]) + 12 <= 127 ? R_NOTE(cl->row[r]) + 12 : R_NOTE(cl->row[r]), 0, 0, R_GROUP(cl->row[r]));
    return d;
  }
  return -1;
}
void row_solo(int t, int c, int r)
{
  row_t *w = &SONG.clip[t][c].row[r];
  w->b = r_pack_b(R_NOTE(*w), R_MUTE(*w), !R_SOLO(*w), R_GROUP(*w));
}
static clip_t CLIPB; static int clipb_full;
int clip_copy(int t, int c) { if (!SONG.clip[t][c].used) return 0; CLIPB = SONG.clip[t][c]; clipb_full = 1; return 1; }
int clip_paste(int t, int c) { if (!clipb_full) return 0; undo_push(t, c); SONG.clip[t][c] = CLIPB; return 1; }
static void clip_wipe(int t, int c)                  /* as new: no steps, every row a bar of sixteenths. The rows keep their notes */
{
  clip_t *cl = &SONG.clip[t][c]; int len = clampi(bar16(), 1, NSTEP);
  for (int r = 0; r < NROW; r++) { for (int i = 0; i < NSTEP; i++) st_clear(&cl->st[r][i]); cl->row[r].a = r_pack_a(len, RT_16, DIR_FWD, 0); cl->row[r].b = r_pack_b(R_NOTE(cl->row[r]), 0, 0, 0); }
  cl->aut_slot[0] = cl->aut_slot[1] = 0; for (int i = 0; i < NXL; i++) cl->xl[i] = 0;
  fix_len(cl);
}
/* has it anything left? The last step taken out makes the clip, and maybe its scene, empty again */
void clip_count(int t, int c)
{
  clip_t *cl = &SONG.clip[t][c]; uint32_t any = cl->aut_slot[0] | cl->aut_slot[1];
  for (int r = 0; r < NROW && !any; r++) for (int i = 0; i < R_LEN(cl->row[r]); i++) if (S_VEL(cl->st[r][i])) { any = 1; break; }
  cl->used = any != 0;
}
void clip_clear(int t, int c) { undo_push(t, c); clip_wipe(t, c); }

/* ---- whole scenes: a scene is a row of eight clips, its name and what follows it ------------------------------------- */
static struct { clip_t cl[NT]; uint32_t follow; int name, full; } SCB;
static int scn_id(int s) { int k = SONG_SCN[s]; return k > 0 && k <= NSCN ? k : s + 1; }                /* its name: 1 + an index into SCENE_NAMES */
static void scn_set(int s, int id) { SONG_SCN[s] = (uint8_t)(id == s + 1 ? 0 : id); }
int scene_blank(int s) { for (int t = 0; t < NT; t++) if (SONG.clip[t][s].used) return 0; return 1; }
/* row from goes to row to, the ones between close up; names, what follows and what plays go with their scenes */
static void scene_move(int from, int to)
{
  static clip_t tmp; int map[NCLIP], id[NCLIP], d = from < to ? 1 : -1; uint32_t f[NCLIP];
  if (from == to) return;
  for (int i = 0; i < NCLIP; i++) { map[i] = i; id[i] = scn_id(i); f[i] = SONG.scene_follow[i]; }
  for (int i = from; i != to; i += d) map[i + d] = i;
  map[from] = to;
  for (int t = 0; t < NT; t++) { tmp = SONG.clip[t][from]; for (int i = from; i != to; i += d) SONG.clip[t][i] = SONG.clip[t][i + d]; SONG.clip[t][to] = tmp; }
  for (int i = 0; i < NCLIP; i++) { uint32_t n = f[i] & 0xFF; if (n > 0 && n <= NCLIP) f[i] = (f[i] & ~0xFFu) | (uint32_t)(map[n - 1] + 1);
    SONG.scene_follow[map[i]] = f[i]; scn_set(map[i], id[i]); }
  seq_moved(map); ui_moved(map);
}
static void scene_snap(int from, int to, int s)     /* before a change: the order, and (after the move) the eight clips of row s */
{
  did_set++; grp_now = ++grp_id; snap *u = und_new(0, 0, 2, 0, grp_now, 0);
  u->u.od.from = from; u->u.od.to = to; for (int i = 0; i < NCLIP; i++) { u->u.od.follow[i] = SONG.scene_follow[i]; u->u.od.scn[i] = SONG_SCN[i]; }
  scene_move(from, to);
  for (int t = 0; t < NT; t++) undo_push(t, s);
  grp_now = 0;
}
static int same(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
/* row s gets this name; a scene with clips has it already: the next of its kind (DROP, DROP 2, DROP 3), or s keeps its own */
static void scn_take(int s, int id)
{
  char b[16]; int n = 0; const char *q = SCENE_NAMES[id - 1]; while (q[n] && n < 12) { b[n] = q[n]; n++; }
  int k = 1; if (n > 2 && b[n - 2] == ' ') { k = b[n - 1] - '0'; n -= 2; }
  for (; k < 5; k++) {
    if (k > 1) { b[n] = ' '; b[n + 1] = (char)('0' + k); b[n + 2] = 0; } else b[n] = 0;
    int want = 0; for (int i = 0; i < NSCN; i++) if (same(SCENE_NAMES[i], b)) want = i + 1;
    if (!want) continue;
    int at = -1; for (int i = 0; i < NCLIP; i++) if (i != s && scn_id(i) == want) at = i;
    if (at >= 0 && !scene_blank(at)) continue;
    if (at >= 0) scn_set(at, scn_id(s));                 /* an empty one had it: they swap */
    scn_set(s, want); return;
  }
}
int scene_copy(int s) { if (scene_blank(s)) return 0; for (int t = 0; t < NT; t++) SCB.cl[t] = SONG.clip[t][s]; SCB.follow = SONG.scene_follow[s]; SCB.name = scn_id(s); SCB.full = 1; return 1; }
int scene_clear(int s) { if (scene_blank(s)) return 0; scene_snap(0, 0, s); for (int t = 0; t < NT; t++) clip_wipe(t, s); return 1; }
int scene_paste(int s)                        /* over a scene: its clips; into an empty one: its name and length too */
{
  if (!SCB.full) return 0;
  int blank = scene_blank(s); scene_snap(0, 0, s);
  if (blank) { scn_take(s, SCB.name); SONG.scene_follow[s] = (SONG.scene_follow[s] & 0xFF) | (SCB.follow & ~0xFFu); }
  for (int t = 0; t < NT; t++) SONG.clip[t][s] = SCB.cl[t];
  return 1;
}
static int scene_free(int s)                  /* empty, and not the silence a song ends in */
{
  if (!scene_blank(s)) return 0;
  uint32_t f = SONG.scene_follow[s]; if (f & 0xFF || !(f >> 16 & 1)) return 1;
  for (int i = 0; i < NCLIP; i++) if (i != s && (int)(SONG.scene_follow[i] & 0xFF) == s + 1) return 0;
  return 1;
}
/* an empty scene right after s, the nearest free one moved there; a song that plays itself goes through it once it has clips. Its row, or -1 */
int scene_new(int s, int clone)
{
  if (!clone && scene_free(s)) return s;
  int e = -1; for (int i = s + 1; i < NCLIP && e < 0; i++) if (scene_free(i)) e = i;
  for (int i = s - 1; i >= 0 && e < 0; i--) if (scene_free(i)) e = i;
  if (e < 0) return -1;
  int to = e > s ? s + 1 : s, src = e > s ? s : s - 1;
  scene_snap(e, to, to);
  uint32_t out = SONG.scene_follow[to] & 0xFF, f;
  for (int i = 0; i < NCLIP; i++) if (i != to && (int)(SONG.scene_follow[i] & 0xFF) == to + 1) SONG.scene_follow[i] = (SONG.scene_follow[i] & ~0xFFu) | (out == (uint32_t)to + 1 ? 0 : out);
  f = SONG.scene_follow[src]; SONG.scene_follow[to] = f;
  if (f & 0xFF) SONG.scene_follow[src] = (f & ~0xFFu) | (uint32_t)(to + 1);
  for (int t = 0; t < NT; t++) if (clone) SONG.clip[t][to] = SONG.clip[t][src]; else clip_wipe(t, to);
  if (clone) scn_take(to, scn_id(src));
  return to;
}

/* ---- recording: a note from the keys into the clip, at the step the row is on now ------------------------------ */
int rec_note(int t, int note, int vel, int fold, int scale, int key)
{
  int c = VZ.cur_clip[t]; if (c < 0) return -1;
  clip_t *cl = &SONG.clip[t][c];
  int r = -1;
  if (SONG.trk[t].engine == E_DRUM) r = note % 12 < 8 ? note % 12 : note % 12 - 4;
  else {
    if (fold) note = scale_fold(scale, key, note);
    for (int k = 0; k < NROW; k++) if (R_NOTE(cl->row[k]) == note) { r = k; break; }
    if (r < 0) for (int k = 0; k < NROW; k++) {       /* a row with nothing on it takes the new pitch */
      int empty = 1; for (int i = 0; i < R_LEN(cl->row[k]); i++) if (S_VEL(cl->st[k][i])) { empty = 0; break; }
      if (empty) { r = k; cl->row[k].b = r_pack_b(note, 0, 0, 0); break; }
    }
    if (r < 0) return -1;
  }
  /* REC SNAP and REC GRID: where the note was played, pulled towards the nearest place of the grid (with its swing), as far as SNAP says;
     what is left goes into the step's own offset. At FULL it is the step itself */
  int rate = RATE_TICKS[R_RATE(cl->row[r])], len = R_LEN(cl->row[r]), sw = R_SWING(cl->row[r]) ? R_SWING(cl->row[r]) : (int)(SONG.swing * 100.0f);
  float x = (VZ.tickf - VZ.clip_start[t]) / (float)rate; if (x < 0) x = 0;
  int gs = IO[IO_GRID] ? (PPQ / (IO[IO_GRID] == 1 ? 2 : 1) + rate / 2) / rate : 1; if (gs < 1) gs = 1;
#define SWUNG(k) ((float)(k) + (((k) % len) & 1 ? (float)sw * 0.005f : 0.0f))
  int k = (int)(x / (float)gs) * gs; if (vd_absf(x - SWUNG(k + gs)) < vd_absf(x - SWUNG(k))) k += gs;
  float y = x + (SWUNG(k) - x) * REC_SNAP; int off = 0;
  if (REC_SNAP < 0.99f) { int j = (int)y; if (vd_absf(y - SWUNG(j + 1)) < vd_absf(y - SWUNG(j))) j++; k = j; off = clampi((int)((y - SWUNG(k)) * 64.0f + (y > SWUNG(k) ? 0.5f : -0.5f)), -40, 40); }
#undef SWUNG
  int pos = k % len;
  if ((float)k + (float)off / 64.0f > x - 0.02f) { REC_SKIP[t][r] = VZ.clip_start[t] + (float)k * (float)rate; VIBE_RELEASE(); REC_SKIPN[t][r]++; }      /* played a little early: you have heard it, its step does not play it again this time */
  cl->st[r][pos].a = s_pack_a(vel, 0, off, 1, 0); cl->st[r][pos].b = s_pack_b(0, 100, C_ALWAYS, 0); cl->st[r][pos].c = 0;
  cl->used = 1;
  return pos;
}
/* automation: a knob turned while recording writes the lane of that slot at the sixteenth now */
int rec_auto(int t, int slot, float v)
{
  int c = VZ.cur_clip[t]; if (c < 0) return 0;
  clip_t *cl = &SONG.clip[t][c];
  int k = cl->aut_slot[0] == (uint32_t)slot + 1 ? 0 : cl->aut_slot[1] == (uint32_t)slot + 1 ? 1 : !cl->aut_slot[0] ? 0 : !cl->aut_slot[1] ? 1 : -1;
  if (k < 0) return 0;
  cl->aut_slot[k] = (uint32_t)slot + 1;
  int len = (int)cl->length; if (len < 1) len = 1;
  int i = (int)((VZ.tickf - VZ.clip_start[t]) / (PPQ / 4)); if (i < 0) i = 0; i %= len;
  uint8_t q = (uint8_t)(1 + (int)(clampf(v, 0, 1) * 254.0f + 0.5f));
  for (int j = 0; j < 2; j++) cl->aut[k][(i + j) % len] = q;   /* two sixteenths: a slow knob leaves no holes */
  return 1;
}
/* the tricks' lane: code 1 none, 2..17 trick, 18 BUILD, written at the sixteenth now */
int rec_trick(int t, int code)
{
  int c = VZ.cur_clip[t]; if (c < 0) return 0;
  clip_t *cl = &SONG.clip[t][c];
  uint32_t sl = AUT_TRICKS + 1;
  int k = cl->aut_slot[0] == sl ? 0 : cl->aut_slot[1] == sl ? 1 : !cl->aut_slot[1] ? 1 : !cl->aut_slot[0] ? 0 : -1;
  if (k < 0) return 0;
  if (cl->aut_slot[k] != sl) for (int i = 0; i < NSTEP; i++) cl->aut[k][i] = 0;
  cl->aut_slot[k] = sl;
  int len = (int)cl->length; if (len < 1) len = 1;
  int i = (int)((VZ.tickf - VZ.clip_start[t]) / (PPQ / 4)); if (i < 0) i = 0; i %= len;
  cl->aut[k][i] = (uint8_t)(1 + code);
  return 1;
}
void auto_clear(int t, int c) { undo_push(t, c); clip_t *cl = &SONG.clip[t][c]; cl->aut_slot[0] = cl->aut_slot[1] = 0; for (int k = 0; k < 2; k++) for (int i = 0; i < NSTEP; i++) cl->aut[k][i] = 0; }

/* ================================================================================================================ */
/* generators and transformations                                                                                    */
/* ================================================================================================================ */
const tool_def TOOLS[NTOOL] = {
  /* generators */
  { "RHYTHM", 1, { "DENSITY", "STEPS", "SEED", "ACCENTS" }, { 0.45f, 0.5f, 0.0f, 0.5f } },
  { "SEED", 1, { "DENSITY", "RANGE", "SEED", "LENGTHS" }, { 0.5f, 0.6f, 0.0f, 0.3f } },
  { "SHAPE", 1, { "SHAPE", "RANGE", "DENSITY", "CYCLES" }, { 0.0f, 0.8f, 0.7f, 0.25f } },
  { "STACKS", 1, { "CHORD", "PROGRESS", "RHYTHM", "VOICING" }, { 0.0f, 0.0f, 0.0f, 0.0f } },
  { "EUCLID", 1, { "HITS", "STEPS", "ROTATE", "ACCENT" }, { 0.3f, 0.5f, 0.0f, 0.5f } },
  /* transformations */
  { "ARPEGGIATE", 0, { "STYLE", "SPEED", "GATE", "" }, { 0.0f, 0.5f, 0.6f, 0 } },
  { "CHOP", 0, { "PARTS", "VELOCITY", "", "" }, { 0.2f, 0.5f, 0, 0 } },
  { "CONNECT", 0, { "AMOUNT", "MIN GAP", "", "" }, { 1.0f, 0.0f, 0, 0 } },
  { "GLISSANDO", 0, { "AMOUNT", "VELOCITY", "", "" }, { 1.0f, 0.5f, 0, 0 } },
  { "LFO", 0, { "TARGET", "RATE", "DEPTH", "SHAPE" }, { 0.0f, 0.3f, 0.6f, 0.0f } },
  { "ORNAMENT", 0, { "KIND", "AMOUNT", "", "" }, { 0.0f, 0.5f, 0, 0 } },
  { "QUANTIZE", 0, { "AMOUNT", "LENGTHS", "", "" }, { 1.0f, 0.0f, 0, 0 } },
  { "RECOMBINE", 0, { "MODE", "SEED", "", "" }, { 0.0f, 0.0f, 0, 0 } },
  { "SPAN", 0, { "LENGTH", "", "", "" }, { 0.5f, 0, 0, 0 } },
  { "STRUM", 0, { "TIME", "DIRECTION", "TENSION", "" }, { 0.4f, 0.0f, 0.5f, 0 } },
  { "TIME WARP", 0, { "AMOUNT", "CURVE", "", "" }, { 0.6f, 0.0f, 0, 0 } },
  { "VELOCITY", 0, { "SHAPE", "LOW", "HIGH", "" }, { 0.0f, 0.3f, 1.0f, 0 } },
  /* the clip itself */
  { "FOLD SCALE", 0, { "", "", "", "" }, { 0 } },
  { "REVERSE", 0, { "", "", "", "" }, { 0 } },
  { "HUMANIZE", 0, { "TIMING", "VELOCITY", "", "" }, { 0.3f, 0.3f, 0, 0 } },
  /* more */
  { "ROLLER", 1, { "PATTERN", "MOVES", "SEED", "LAST BAR" }, { 0.0f, 0.25f, 0.0f, 0.5f } },
  { "ACID", 1, { "DENSITY", "RANGE", "SEED", "SLIDES" }, { 0.75f, 0.5f, 0.0f, 0.3f } },
  { "ECHO", 0, { "TIMES", "SPACING", "DECAY", "" }, { 0.33f, 0.67f, 0.5f, 0 } },
  { "OCTAVES", 0, { "AMOUNT", "DIRECTION", "SEED", "" }, { 0.3f, 0.0f, 0.0f, 0 } },
  { "FILL", 0, { "BEATS", "KIND", "", "" }, { 0.0f, 0.0f, 0, 0 } },
  { "KOTEKAN", 0, { "STYLE", "PARTNER", "DENSITY", "" }, { 0.0f, 0.0f, 0.85f, 0 } },
};
const char *const TOOL_CHOICES[NTOOL][4][8] = {
  [3] = { { "TRIAD", "SEVENTH", "SUS", "POWER", "NINTH", "STACK 4", 0 }, { "I V VI IV", "I VI III VII", "I IV V I", "I VII VI VII", "II V I", "ONE CHORD", 0 }, { "WHOLE", "HALVES", "OFFBEAT", "STABS", "PUMPED", 0 }, { "CLOSE", "OPEN", "DROP 2", "UP", 0 } },
  [2] = { { "SINE", "RISE", "FALL", "TRIANGLE", "WALK", "BOUNCE", 0 } },
  [5] = { { "UP", "DOWN", "UP DOWN", "RANDOM", "OUTSIDE IN", 0 } },
  [9] = { { "VELOCITY", "CHANCE", "NUDGE", "PITCH", 0 }, { 0 }, { 0 }, { "SINE", "SAW", "SQUARE", "RANDOM", 0 } },
  [10] = { { "FLAM", "GRACE", "TRILL", "ROLL", 0 } },
  [12] = { { "SHUFFLE", "SWAP HALVES", "MIRROR", "INVERT", "ROTATE ROWS", 0 } },
  [14] = { { 0 }, { "UP", "DOWN", "ALTERNATE", 0 } },
  [15] = { { 0 }, { "FASTER", "SLOWER", "SWAY", 0 } },
  [16] = { { "RISE", "FALL", "ARCH", "DOWNBEATS", "WAVE", 0 } },
  [20] = { { "ROLL", "GALLOP", "OFFBEAT", "DRIVE", 0 } },
  [22] = { { "1", "2", "3", "4", 0 }, { "1/16", "1/8", "3/16", "1/4", 0 } },
  [23] = { { 0 }, { "UP", "DOWN", "BOTH", 0 } },
  [24] = { { "1 BEAT", "2 BEATS", "1 BAR", 0 }, { "ROLL", "RISE", "STUTTER", "GAP", 0 } },
  [25] = { { "FILL GAPS", "ALTERNATE", "SHIMMER", 0 }, { "2ND UP", "3RD UP", "4TH UP", "2ND DOWN", 0 } },
};
int tool_nchoice(int k, int p) { int n = 0; while (n < 8 && TOOL_CHOICES[k][p][n]) n++; return n; }

/* every note of the clip, for the tools that think in notes */
typedef struct { int r, i; } nref;
static int notes_at(const clip_t *cl, int i, nref *out)
{
  int n = 0;
  for (int r = 0; r < NROW; r++) if (i < R_LEN(cl->row[r]) && S_VEL(cl->st[r][i])) { out[n].r = r; out[n].i = i; n++; }
  return n;
}
static int row_pitch(const clip_t *cl, int r) { return R_NOTE(cl->row[r]); }
static void sort_rows_by_pitch(const clip_t *cl, nref *a, int n, int down)
{
  for (int x = 1; x < n; x++) { nref v = a[x]; int y = x - 1; while (y >= 0 && ((row_pitch(cl, a[y].r) > row_pitch(cl, v.r)) ^ down)) { a[y + 1] = a[y]; y--; } a[y + 1] = v; }
}

static float shape_f(int sh, float x, uint32_t *walk)
{
  switch (sh) {
  case 0: return 0.5f + 0.5f * vd_sin(x);
  case 1: return x - (float)(int)x;
  case 2: return 1.0f - (x - (float)(int)x);
  case 3: { float f = x - (float)(int)x; return f < 0.5f ? f * 2 : 2 - f * 2; }
  case 4: { *walk = *walk * 1664525u + 1013904223u; return (float)(*walk >> 16 & 0xFFFF) / 65535.0f; }
  default: { float f = x - (float)(int)x; return 1.0f - 4.0f * (f - 0.5f) * (f - 0.5f); }
  }
}

/* the chords: semitones over the root, and the progressions in scale degrees */
static const int CHORD[6][5] = { { 0, 2, 4, -1, -1 }, { 0, 2, 4, 6, -1 }, { 0, 3, 4, -1, -1 }, { 0, 4, 7, -1, -1 }, { 0, 2, 4, 6, 8 }, { 0, 3, 6, 9, -1 } };
static const int PROG[6][4] = { { 0, 4, 5, 3 }, { 0, 5, 2, 6 }, { 0, 3, 4, 0 }, { 0, 6, 5, 6 }, { 1, 4, 0, 0 }, { 0, 0, 0, 0 } };

/* a chord tone: degrees folded into one octave over the root (close), or spread by the voicing */
static int chord_note(int sc, int key, int base, int ch, int root, int j, int vo, int q)
{
  if (ch == 3) return scale_note(sc, key, root % 7, base) + (j == 0 ? 0 : j == 1 ? 7 : 12);
  int deg = (root + CHORD[ch][j]) % 7;
  int nt = scale_note(sc, key, deg, base);
  if (vo == 1 && j == 2) nt += 12;
  if (vo == 2 && j == 1) nt -= 12;
  if (vo == 3 && (q & 1) && j == 0) nt += 12;
  return nt;
}
int tool_apply(int t, int c, int row, int k, const float *pv)
{
  clip_t *cl = &SONG.clip[t][c];
  int drum = SONG.trk[t].engine == E_DRUM;
  int sc = (int)SONG.scale, key = (int)SONG.key;
  undo_push(t, c);
  int len = R_LEN(cl->row[row]);
  float a = pv[0], b = pv[1], cc = pv[2], d = pv[3];
  rs = 0xC0FFEEu ^ (uint32_t)(cc * 1000.0f) * 2654435761u ^ (uint32_t)(t * 31 + row);
  switch (k) {
  case 0: {                                    /* RHYTHM: weighted to the beat, accents on the strong steps */
    int n = 4 + (int)(b * 60.0f); n = (n / 4) * 4; if (n < 4) n = 4;
    rs = 0xA5A5u + (uint32_t)(cc * 255.0f) * 7919u + (uint32_t)row * 131u;
    for (int i = 0; i < NSTEP; i++) st_clear(&cl->st[row][i]);
    for (int i = 0; i < n; i++) {
      float w = (i % 16 == 0) ? 1.0f : (i % 4 == 0) ? 0.8f : (i % 2 == 0) ? 0.5f : 0.3f;
      if (frnd() < a * w * 1.6f) { int acc = frnd() < d * w; st_set(&cl->st[row][i], acc ? 124 : 80 + (int)(frnd() * 20), 0); }
    }
    row_len_set(cl, row, n); break; }
  case 1: {                                    /* SEED: notes in the scale over the rows */
    if (drum) return 0;
    rs = 0x5EEDu + (uint32_t)(cc * 255.0f) * 104729u;
    int rows = 2 + (int)(b * 6.0f), base = R_NOTE(cl->row[0]) ? R_NOTE(cl->row[0]) : 48;
    base = scale_fold(sc, key, base);
    for (int r = 0; r < NROW; r++) { for (int i = 0; i < NSTEP; i++) st_clear(&cl->st[r][i]); cl->row[r].b = r_pack_b(scale_note(sc, key, r, base), 0, 0, 0); row_len_set(cl, r, len); }
    for (int i = 0; i < len; i++) if (frnd() < a) { int r = (int)(frnd() * (float)rows) % rows; st_set(&cl->st[r][i], 70 + (int)(frnd() * 50), frnd() < d ? 16 + (int)(frnd() * 32) : 0); }
    break; }
  case 2: {                                    /* SHAPE: a contour over the steps, in the rows */
    if (drum) return 0;
    int sh = (int)(a * 5.0f + 0.5f), rows = 2 + (int)(b * 6.0f); float cyc = 1.0f + d * 7.0f; uint32_t walk = 0x777u;
    for (int r = 0; r < NROW; r++) for (int i = 0; i < NSTEP; i++) st_clear(&cl->st[r][i]);
    float lastv = 0.5f;
    for (int i = 0; i < len; i++) {
      if (i && ((i * 7919) % 100) / 100.0f > cc) continue;
      float v = sh == 4 ? clampf(lastv + (shape_f(4, 0, &walk) - 0.5f) * 0.5f, 0, 1) : shape_f(sh, (float)i / (float)len * cyc, &walk);
      lastv = v;
      int r = clampi((int)(v * (float)(rows - 1) + 0.5f), 0, NROW - 1);
      st_set(&cl->st[r][i], 96, 0);
    }
    /* the rows ascend in the scale from the lowest */
    int base = scale_fold(sc, key, R_NOTE(cl->row[0]) ? R_NOTE(cl->row[0]) : 48);
    for (int r = 0; r < NROW; r++) cl->row[r].b = r_pack_b(scale_note(sc, key, r, base), 0, 0, 0);
    break; }
  case 3: {                                    /* STACKS: chords on a progression */
    if (drum) return 0;
    int ch = (int)(a * 5.0f + 0.5f), pr = (int)(b * 5.0f + 0.5f), rh = (int)(cc * 4.0f + 0.5f), vo = (int)(d * 3.0f + 0.5f);
    int base = scale_fold(sc, key, 48);
    /* the pitches the four chords need, sorted: one row each. Too many for eight rows: the close voicing */
    int pit[24], np = 0;
    for (int pass = 0; pass < 2; pass++) {
      if (pass) vo = 0;
      np = 0;
      for (int q = 0; q < 4; q++) for (int j = 0; j < 5 && CHORD[ch][j] >= 0; j++) {
        int nt = chord_note(sc, key, base, ch, PROG[pr][q], j, vo, q);
        int dup = 0; for (int z = 0; z < np; z++) if (pit[z] == nt) dup = 1;
        if (!dup && np < 24) pit[np++] = nt;
      }
      if (np <= NROW) break;
    }
    for (int x = 1; x < np; x++) { int v = pit[x], y = x - 1; while (y >= 0 && pit[y] > v) { pit[y + 1] = pit[y]; y--; } pit[y + 1] = v; }
    if (np > NROW) np = NROW;
    for (int r = 0; r < NROW; r++) { for (int i = 0; i < NSTEP; i++) st_clear(&cl->st[r][i]); cl->row[r].b = r_pack_b(r < np ? pit[r] : 0, r >= np, 0, 0); cl->row[r].a = r_pack_a(64, RT_16, DIR_FWD, 0); }
    for (int q = 0; q < 4; q++) for (int j = 0; j < 5 && CHORD[ch][j] >= 0; j++) {
      int nt = chord_note(sc, key, base, ch, PROG[pr][q], j, vo, q);
      int r = -1; for (int z = 0; z < np; z++) if (pit[z] == nt) r = z;
      if (r < 0) continue;
      int s0 = q * 16;
      switch (rh) {
      case 0: st_set(&cl->st[r][s0], 96, 255); cl->st[r][s0].a = s_pack_a(96, 255, 0, 1, 0); break;
      case 1: st_set(&cl->st[r][s0], 100, 120); st_set(&cl->st[r][s0 + 8], 84, 120); break;
      case 2: for (int z = 2; z < 16; z += 4) st_set(&cl->st[r][s0 + z], 100, 24); break;
      case 3: st_set(&cl->st[r][s0], 110, 8); st_set(&cl->st[r][s0 + 3], 90, 8); st_set(&cl->st[r][s0 + 6], 100, 8); st_set(&cl->st[r][s0 + 10], 90, 8); break;
      default: for (int z = 0; z < 16; z += 2) st_set(&cl->st[r][s0 + z], z % 4 ? 70 : 110, 12); break;
      }
    }
    break; }
  case 4: {                                    /* EUCLID */
    int n = 2 + (int)(b * 30.0f); if (n > NSTEP) n = NSTEP;
    int h = clampi((int)(a * (float)n + 0.5f), 0, n), rot = (int)(cc * (float)n);
    for (int i = 0; i < NSTEP; i++) st_clear(&cl->st[row][i]);
    for (int i = 0; i < n; i++) {
      int j = (i + rot) % n;
      if (h && ((i * h) % n) < h) st_set(&cl->st[row][j], (i == 0 && d > 0.3f) ? 124 : 90, 0);
    }
    row_len_set(cl, row, n); break; }
  case 5: {                                    /* ARPEGGIATE: each chord's notes one after another inside its length */
    int style = (int)(a * 4.0f + 0.5f); int gap = 8 + (int)((1.0f - b) * 24.0f);   /* 1/64 step units */
    int maxl = 0; for (int r = 0; r < NROW; r++) if (R_LEN(cl->row[r]) > maxl) maxl = R_LEN(cl->row[r]);
    for (int i = 0; i < maxl; i++) {
      nref nr[NROW]; int n = notes_at(cl, i, nr); if (n < 2) continue;
      sort_rows_by_pitch(cl, nr, n, style == 1);
      if (style == 3) for (int z = n - 1; z > 0; z--) { int y = (int)(rnd() % (uint32_t)(z + 1)); nref tmp = nr[z]; nr[z] = nr[y]; nr[y] = tmp; }
      if (style == 4) { nref o[NROW]; int lo = 0, hi = n - 1, z = 0; while (lo <= hi) { o[z++] = nr[lo++]; if (lo <= hi) o[z++] = nr[hi--]; } for (z = 0; z < n; z++) nr[z] = o[z]; }
      int total = S_LEN(cl->st[nr[0].r][i]) ? S_LEN(cl->st[nr[0].r][i]) : 16;   /* in 1/16 step */
      int span = total * 4;                                                         /* in 1/64 step */
      int cnt = span / gap; if (cnt < n) cnt = n; if (cnt > 16) cnt = 16;
      if (style == 2) { /* up then down */ }
      for (int z = 0; z < n; z++) {
        step_t *s = &cl->st[nr[z].r][i];
        int off = (z * gap); while (off > 64) off -= 64;
        int L = (int)((float)gap / 4.0f * (0.2f + pv[2] * 0.8f)); if (L < 1) L = 1;
        step_put(s, S_VEL(*s), L, clampi(off, 0, 63), 1, 0, S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
      }
    }
    break; }
  case 6: {                                    /* CHOP: long notes into repeats */
    int parts = 2 + (int)(a * 6.0f);
    for (int r = 0; r < NROW; r++) for (int i = 0; i < R_LEN(cl->row[r]); i++) {
      step_t *s = &cl->st[r][i]; if (!S_VEL(*s)) continue;
      int L = S_LEN(*s) ? S_LEN(*s) : 16, steps = (L + 15) / 16;
      for (int z = 0; z < steps && i + z < R_LEN(cl->row[r]); z++) {
        step_t *q = &cl->st[r][i + z];
        step_put(q, z ? (int)((float)S_VEL(*s) * (0.6f + b * 0.4f)) : S_VEL(*s), 0, 0, parts, b < 0.5f ? -3 : 0, S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
      }
    }
    break; }
  case 7: case 13: {                           /* CONNECT: each note to the next one on its row; SPAN: a set share of the gap */
    for (int r = 0; r < NROW; r++) {
      int L = R_LEN(cl->row[r]);
      for (int i = 0; i < L; i++) {
        step_t *s = &cl->st[r][i]; if (!S_VEL(*s)) continue;
        int j = 1; while (j < L && !S_VEL(cl->st[r][(i + j) % L]) && (drum || !notes_at(cl, (i + j) % L, (nref[NROW]){ 0 }))) j++;
        if (k == 7 && j < 2 + (int)(b * 4.0f)) continue;
        float share = k == 7 ? a : 0.1f + a * 0.95f;
        int len16 = clampi((int)((float)j * 16.0f * share), 1, 255);
        if (k == 7 && len16 <= (S_LEN(*s) ? S_LEN(*s) : 16)) continue;
        step_put(s, S_VEL(*s), len16, S_OFF(*s), S_REP(*s), S_RAMP(*s), S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
      }
    }
    break; }
  case 8: {                                    /* GLISSANDO: passing notes through the rows between two notes */
    if (drum) return 0;
    int maxl = (int)cl->length;
    int prev_i = -1, prev_r = -1;
    for (int i = 0; i < maxl; i++) {
      nref nr[NROW]; int n = notes_at(cl, i, nr); if (!n) continue;
      sort_rows_by_pitch(cl, nr, n, 0);
      int r = nr[n - 1].r;
      if (prev_i >= 0 && i - prev_i >= 2) {
        int gap = i - prev_i, p0 = row_pitch(cl, prev_r), p1 = row_pitch(cl, r);
        /* rows between the two pitches, in order */
        int mid[NROW], nm = 0;
        for (int z = 0; z < NROW; z++) { int pz = row_pitch(cl, z); if ((pz > p0 && pz < p1) || (pz < p0 && pz > p1)) mid[nm++] = z; }
        for (int x = 1; x < nm; x++) { int v = mid[x], y = x - 1; while (y >= 0 && ((row_pitch(cl, mid[y]) > row_pitch(cl, v)) ^ (p1 < p0))) { mid[y + 1] = mid[y]; y--; } mid[y + 1] = v; }
        int use = (int)((float)nm * a + 0.5f); if (use > gap - 1) use = gap - 1;
        for (int z = 0; z < use; z++) { int si = prev_i + 1 + z * (gap - 1) / (use ? use : 1); if (!S_VEL(cl->st[mid[z]][si])) st_set(&cl->st[mid[z]][si], 50 + (int)(b * 60.0f), 8); }
      }
      prev_i = i; prev_r = r;
    }
    break; }
  case 9: {                                    /* LFO: a wave written into a tab over the steps */
    int tgt = (int)(a * 3.0f + 0.5f), sh = (int)(d * 3.0f + 0.5f); float cyc = 0.5f + b * 7.5f, dep = cc;
    uint32_t walk = 0x99u;
    for (int r = 0; r < NROW; r++) for (int i = 0; i < R_LEN(cl->row[r]); i++) {
      step_t *s = &cl->st[r][i]; if (!S_VEL(*s)) continue;
      float x = (float)i / (float)len * cyc, w;
      if (sh == 0) w = vd_sin(x); else if (sh == 1) w = (x - (float)(int)x) * 2 - 1; else if (sh == 2) w = (x - (float)(int)x) < 0.5f ? 1 : -1; else w = shape_f(4, 0, &walk) * 2 - 1;
      int vel = S_VEL(*s), ch = S_CHANCE(*s), off = S_OFF(*s), pi = S_PITCH(*s);
      if (tgt == 0) vel = clampi((int)(96.0f + w * dep * 40.0f), 1, 127);
      else if (tgt == 1) ch = clampi((int)(70.0f + w * dep * 30.0f), 5, 100);
      else if (tgt == 2) off = clampi((int)(w * dep * 24.0f), -32, 32);
      else pi = clampi((int)(w * dep * 7.0f), -12, 12);
      step_put(s, vel, S_LEN(*s), off, S_REP(*s), S_RAMP(*s), pi, ch, S_COND(*s), S_DEV(*s));
    }
    break; }
  case 10: {                                   /* ORNAMENT: flams, graces, trills, rolls on some of the notes */
    int kind = (int)(a * 3.0f + 0.5f);
    for (int r = 0; r < NROW; r++) for (int i = 0; i < R_LEN(cl->row[r]); i++) {
      step_t *s = &cl->st[r][i]; if (!S_VEL(*s) || frnd() > b) continue;
      if (kind == 0) step_put(s, S_VEL(*s), S_LEN(*s), S_OFF(*s) - 3 < -64 ? -64 : S_OFF(*s) - 3, 2, 4, S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
      else if (kind == 1) { int pi = i > 0 ? i - 1 : R_LEN(cl->row[r]) - 1; int rr = r + 1 < NROW ? r + 1 : r - 1;
        if (!drum && rr >= 0 && !S_VEL(cl->st[rr][pi])) step_put(&cl->st[rr][pi], S_VEL(*s) * 2 / 3, 4, 48, 1, 0, 0, 100, C_ALWAYS, 0); }
      else if (kind == 2) { if (!drum) step_put(s, S_VEL(*s), S_LEN(*s), S_OFF(*s), 4, 0, S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
        int rr = r + 1 < NROW ? r + 1 : r; if (!drum && rr != r) for (int z = 1; z < 3; z++) { int si = (i + z) % R_LEN(cl->row[r]); if (!S_VEL(cl->st[rr][si]) && !S_VEL(cl->st[r][si])) step_put(&cl->st[z & 1 ? rr : r][si], S_VEL(*s) * 3 / 4, 0, 0, 2, 0, 0, 100, C_ALWAYS, 0); } }
      else step_put(s, S_VEL(*s), S_LEN(*s), S_OFF(*s), 6, 6, S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
    }
    break; }
  case 11: {                                   /* QUANTIZE */
    for (int r = 0; r < NROW; r++) for (int i = 0; i < NSTEP; i++) {
      step_t *s = &cl->st[r][i]; if (!S_VEL(*s)) continue;
      int L = S_LEN(*s); if (b > 0.5f && L) L = ((L + 8) / 16) * 16; if (L == 16) L = 0;
      step_put(s, S_VEL(*s), L, (int)((float)S_OFF(*s) * (1.0f - a)), S_REP(*s), S_RAMP(*s), S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
    }
    break; }
  case 12: {                                   /* RECOMBINE */
    int mode = (int)(a * 4.0f + 0.5f);
    rs = 0xBEEFu + (uint32_t)(b * 255.0f) * 7919u;
    if (mode == 3 && !drum) {                  /* invert: the rows' pitches mirrored around the middle */
      int lo = 127, hi = 0; for (int r = 0; r < NROW; r++) { int p = R_NOTE(cl->row[r]); if (p < lo) lo = p; if (p > hi) hi = p; }
      for (int r = 0; r < NROW; r++) { row_t *w = &cl->row[r]; w->b = r_pack_b(scale_fold(sc, key, lo + hi - R_NOTE(*w)), R_MUTE(*w), R_SOLO(*w), R_GROUP(*w)); }
      break;
    }
    if (mode == 4) { row_t r0 = cl->row[0]; step_t s0[NSTEP]; for (int i = 0; i < NSTEP; i++) s0[i] = cl->st[0][i];
      for (int r = 0; r < NROW - 1; r++) { uint32_t nb = cl->row[r].b; cl->row[r] = cl->row[r + 1]; cl->row[r].b = nb; for (int i = 0; i < NSTEP; i++) cl->st[r][i] = cl->st[r + 1][i]; }
      uint32_t nb = cl->row[NROW - 1].b; cl->row[NROW - 1] = r0; cl->row[NROW - 1].b = nb; for (int i = 0; i < NSTEP; i++) cl->st[NROW - 1][i] = s0[i]; break; }
    /* the clip's steps in groups of four, moved as columns (all rows together) */
    int L = (int)cl->length, ng = L / 4; if (ng < 2) break;
    int ord[32]; for (int g = 0; g < ng && g < 32; g++) ord[g] = g;
    if (mode == 0) for (int g = ng - 1; g > 0; g--) { int y = (int)(rnd() % (uint32_t)(g + 1)); int tmp = ord[g]; ord[g] = ord[y]; ord[y] = tmp; }
    else if (mode == 1) for (int g = 0; g < ng; g++) ord[g] = (g + ng / 2) % ng;
    else for (int g = 0; g < ng; g++) ord[g] = ng - 1 - g;
    static step_t tmp[NROW][NSTEP];
    for (int r = 0; r < NROW; r++) for (int i = 0; i < NSTEP; i++) tmp[r][i] = cl->st[r][i];
    for (int r = 0; r < NROW; r++) for (int g = 0; g < ng; g++) for (int z = 0; z < 4; z++) cl->st[r][g * 4 + z] = tmp[r][ord[g] * 4 + (mode == 2 ? 3 - z : z)];
    break; }
  case 14: {                                   /* STRUM: the chord's notes a little apart, low to high or back */
    int dir = (int)(b * 2.0f + 0.5f), maxl = (int)cl->length;
    for (int i = 0; i < maxl; i++) {
      nref nr[NROW]; int n = notes_at(cl, i, nr); if (n < 2) continue;
      sort_rows_by_pitch(cl, nr, n, dir == 1 || (dir == 2 && (i / 4) % 2));
      for (int z = 0; z < n; z++) {
        float x = (float)z / (float)(n - 1);
        float cur = vd_pow(x, 0.4f + cc * 1.6f);
        step_t *s = &cl->st[nr[z].r][i];
        step_put(s, S_VEL(*s), S_LEN(*s), clampi((int)(cur * a * 48.0f), 0, 63), S_REP(*s), S_RAMP(*s), S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
      }
    }
    break; }
  case 15: {                                   /* TIME WARP: the steps pushed early or late along a curve */
    int cv = (int)(b * 2.0f + 0.5f);
    for (int r = 0; r < NROW; r++) for (int i = 0; i < R_LEN(cl->row[r]); i++) {
      step_t *s = &cl->st[r][i]; if (!S_VEL(*s)) continue;
      float x = (float)(i % 16) / 16.0f, w;
      if (cv == 0) w = -x * (1 - x) * 4.0f; else if (cv == 1) w = x * (1 - x) * 4.0f; else w = vd_sin(x);
      step_put(s, S_VEL(*s), S_LEN(*s), clampi(S_OFF(*s) + (int)(w * a * 40.0f), -64, 64), S_REP(*s), S_RAMP(*s), S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
    }
    break; }
  case 16: {                                   /* VELOCITY shaper */
    int sh = (int)(a * 4.0f + 0.5f); float lo = b, hi = cc;
    for (int r = 0; r < NROW; r++) { int L = R_LEN(cl->row[r]); for (int i = 0; i < L; i++) {
      step_t *s = &cl->st[r][i]; if (!S_VEL(*s)) continue;
      float x = (float)i / (float)(L > 1 ? L - 1 : 1), w;
      switch (sh) { case 0: w = x; break; case 1: w = 1 - x; break; case 2: w = 1 - 4 * (x - 0.5f) * (x - 0.5f); break; case 3: w = (i % 4 == 0) ? 1.0f : 0.3f; break; default: w = 0.5f + 0.5f * vd_sin(x * 2.0f); }
      step_put(s, clampi((int)((lo + (hi - lo) * w) * 127.0f), 1, 127), S_LEN(*s), S_OFF(*s), S_REP(*s), S_RAMP(*s), S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
    } }
    break; }
  case 17: {                                   /* FOLD SCALE: every row's pitch into the key */
    if (drum) return 0;
    for (int r = 0; r < NROW; r++) { row_t *w = &cl->row[r]; w->b = r_pack_b(scale_fold(sc, key, R_NOTE(*w)), R_MUTE(*w), R_SOLO(*w), R_GROUP(*w)); }
    break; }
  case 18: {                                   /* REVERSE the row (drums) or the clip */
    for (int r = 0; r < NROW; r++) { if (drum && r != row) continue; int L = R_LEN(cl->row[r]);
      for (int i = 0; i < L / 2; i++) { step_t x = cl->st[r][i]; cl->st[r][i] = cl->st[r][L - 1 - i]; cl->st[r][L - 1 - i] = x; } }
    break; }
  case 19: {                                   /* HUMANIZE */
    for (int r = 0; r < NROW; r++) for (int i = 0; i < R_LEN(cl->row[r]); i++) {
      step_t *s = &cl->st[r][i]; if (!S_VEL(*s)) continue;
      step_put(s, clampi(S_VEL(*s) + (int)((frnd() - 0.5f) * b * 50.0f), 1, 127), S_LEN(*s), clampi(S_OFF(*s) + (int)((frnd() - 0.5f) * a * 16.0f), -64, 64), S_REP(*s), S_RAMP(*s), S_PITCH(*s), S_CHANCE(*s), S_COND(*s), S_DEV(*s));
    }
    break; }
  case 20: {                                   /* ROLLER: the bass between the kicks, root with its octave, fifth and second */
    if (drum) return 0;
    static const uint8_t PAT[4][4] = { { 0, 1, 1, 1 }, { 0, 0, 1, 1 }, { 0, 0, 1, 0 }, { 1, 1, 1, 1 } };
    int pat = (int)(a * 3.0f + 0.5f), n = len < 16 ? 16 : len;
    int base = scale_fold(sc, key, R_NOTE(cl->row[0]) ? R_NOTE(cl->row[0]) : 36);
    int deg[4] = { 0, 7, 4, 1 };                /* root, the octave (7 degrees up), the fifth, the second */
    for (int r = 0; r < NROW; r++) { for (int i = 0; i < NSTEP; i++) st_clear(&cl->st[r][i]); row_len_set(cl, r, n); if (r < 4) cl->row[r].b = r_pack_b(scale_note(sc, key, deg[r], base), 0, 0, 0); }
    for (int i = 0; i < n; i++) {
      if (!PAT[pat][i & 3]) continue;
      int last = i >= n - 16 && n > 16 ? 1 : n == 16 && i >= 12;
      int r = 0;
      if (last && frnd() < d) r = 1 + (i & 3) % 3;                       /* the last bar climbs */
      else if (frnd() < b) r = 1 + (int)(frnd() * 3.0f) % 3;
      int first = (i & 3) == 0 || ((i & 3) == 1 && !PAT[pat][0]);
      st_set(&cl->st[r][i], first ? 118 : 92 + (int)(frnd() * 12), 12);
    }
    break; }
  case 21: {                                   /* ACID: a line over two octaves, accents and slides */
    if (drum) return 0;
    int rows = 3 + (int)(b * 5.0f), n = len < 16 ? 16 : len;
    int base = scale_fold(sc, key, R_NOTE(cl->row[0]) ? R_NOTE(cl->row[0]) : 36);
    static const int ADEG[8] = { 0, 7, 2, 4, 1, 6, 9, 3 };
    for (int r = 0; r < NROW; r++) { for (int i = 0; i < NSTEP; i++) st_clear(&cl->st[r][i]); row_len_set(cl, r, n); cl->row[r].b = r_pack_b(scale_note(sc, key, r < rows ? ADEG[r] : r, base), 0, 0, 0); }
    for (int i = 0; i < n; i++) {
      if (frnd() > a * ((i & 3) == 0 ? 1.3f : 1.0f)) continue;
      int r = frnd() < 0.45f ? 0 : (int)(frnd() * (float)rows) % rows;
      int slide = frnd() < d, acc = frnd() < 0.3f;
      st_set(&cl->st[r][i], acc ? 124 : 84, slide ? 26 : 10);
    }
    break; }
  case 22: {                                   /* ECHO: each note repeats later, quieter, where the row is free */
    int times = 1 + (int)(a * 3.0f + 0.5f), sp = 1 + (int)(b * 3.0f + 0.5f); float dec = 0.3f + cc * 0.6f;
    for (int r = 0; r < NROW; r++) {
      int L = R_LEN(cl->row[r]); step_t src[NSTEP]; for (int i = 0; i < L; i++) src[i] = cl->st[r][i];
      for (int i = 0; i < L; i++) if (S_VEL(src[i])) { float v = (float)S_VEL(src[i]);
        for (int k2 = 1; k2 <= times; k2++) { int j = (i + k2 * sp) % L; v *= dec; if (S_VEL(cl->st[r][j]) || S_VEL(src[j]) || v < 8) continue;
          step_put(&cl->st[r][j], (int)v, S_LEN(src[i]), 0, 1, 0, S_PITCH(src[i]), 100, C_ALWAYS, 0); } }
    }
    break; }
  case 23: {                                   /* OCTAVES: some notes an octave up or down */
    if (drum) return 0;
    int dir = (int)(b * 2.0f + 0.5f);
    for (int r = 0; r < NROW; r++) for (int i = 0; i < R_LEN(cl->row[r]); i++) { step_t *s = &cl->st[r][i];
      if (!S_VEL(*s) || frnd() > a) continue;
      int up = dir == 0 ? 1 : dir == 1 ? 0 : (rnd() & 1);
      step_put(s, S_VEL(*s), S_LEN(*s), S_OFF(*s), S_REP(*s), S_RAMP(*s), clampi(S_PITCH(*s) + (up ? 12 : -12), -48, 48), S_CHANCE(*s), S_COND(*s), S_DEV(*s)); }
    break; }
  case 24: {                                   /* FILL: the end of the clip rolls, rises, stutters or drops out */
    int beats = (int)(a * 2.0f + 0.5f), kind = (int)(b * 3.0f + 0.5f), w = beats == 0 ? 4 : beats == 1 ? 8 : 16;
    int rr = drum ? row : -1;
    for (int r = 0; r < NROW; r++) {
      if (rr >= 0 && r != rr) continue;
      int L = R_LEN(cl->row[r]), from = L - w; if (from < 0) from = 0;
      int has = 0; for (int i = 0; i < L; i++) if (S_VEL(cl->st[r][i])) has = 1;
      if (!has && kind != 3) continue;
      if (!drum && kind != 3 && r != row) continue;
      step_t first = cl->st[r][from];
      for (int i = from; i < L; i++) { step_t *s = &cl->st[r][i]; float x = (float)(i - from + 1) / (float)(L - from);
        if (kind == 0) step_put(s, 50 + (int)(x * 74.0f), 0, 0, i >= L - 4 ? 4 : 2, 2, 0, 100, C_ALWAYS, 0);
        else if (kind == 1) step_put(s, 60 + (int)(x * 64.0f), 0, 0, 1, 0, drum ? 0 : (int)(x * 12.0f), 100, C_ALWAYS, 0);
        else if (kind == 2) { if (S_VEL(first)) { *s = first; step_put(s, S_VEL(first), 8, 0, (i & 1) ? 2 : 1, 0, S_PITCH(first), 100, C_ALWAYS, 0); } }
        else st_clear(s); }
    }
    break; }
  case 25: {                                   /* KOTEKAN: a second part that locks into the gaps of the first */
    int style = (int)(a * 2.0f + 0.5f), pk = (int)(b * 3.0f + 0.5f);
    if (drum) {                                /* drums: the row plays where no other row does */
      for (int i = 0; i < len; i++) { int busy = 0; for (int r = 0; r < NROW; r++) if (r != row && i < R_LEN(cl->row[r]) && S_VEL(cl->st[r][i])) busy = 1;
        if (busy) st_clear(&cl->st[row][i]); else if (frnd() < cc) st_set(&cl->st[row][i], (i & 1) ? 76 : 96, 0); }
      break;
    }
    int L = 0; for (int r = 0; r < NROW; r++) if (R_LEN(cl->row[r]) > L) L = R_LEN(cl->row[r]);
    /* the first part: one note per step (the lowest), as pitch and the row it sits on */
    int mp[NSTEP], mr[NSTEP];
    for (int i = 0; i < L; i++) { mp[i] = -1; mr[i] = -1; nref nr[NROW]; int m = notes_at(cl, i, nr);
      for (int x = 0; x < m; x++) { int pp = row_pitch(cl, nr[x].r) + S_PITCH(cl->st[nr[x].r][i]); if (mp[i] < 0 || pp < mp[i]) { mp[i] = pp; mr[i] = nr[x].r; } } }
    int first = -1; for (int i = 0; i < L; i++) if (mp[i] >= 0) { first = i; break; }
    if (first < 0) return 0;
    static const int UP[4] = { 1, 2, 3, -1 };
    int cur = mp[first], crow = mr[first], since = 0;
    for (int q = 0; q < L; q++) {
      int i = (first + q) % L;
      if (mp[i] >= 0 && !(style == 1 && (i & 1))) { cur = mp[i]; crow = mr[i]; since = 0; continue; }
      since++;
      /* the partner: the scale step(s) above (or below) the last note of the first part */
      int steps = UP[pk], tg = cur;
      if (style == 2 && !(since & 1)) tg = cur;          /* shimmer: the note and its neighbour, turn about */
      else for (int z = 0; z < (steps < 0 ? -steps : steps); z++) { int nn = tg + (steps < 0 ? -1 : 1); while (scale_fold(sc, key, nn) != nn) nn += steps < 0 ? -1 : 1; tg = nn; }
      if (frnd() > cc) continue;
      if (style == 1 && (i & 1)) for (int r = 0; r < NROW; r++) st_clear(&cl->st[r][i]);   /* alternate: the odd steps go to the partner */
      int off = clampi(tg - row_pitch(cl, crow), -48, 48);
      step_put(&cl->st[crow][i], style == 2 && !(since & 1) ? 84 : 92, 8, 0, 1, 0, off, 100, C_ALWAYS, 0);
    }
    break; }
  }
  fix_len(cl);
  return 1;
}
