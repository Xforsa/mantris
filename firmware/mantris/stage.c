/* MANTRIS - the stage (832 x 468, laid out on a 960 x 540 grid): four views.
   CANVAS: eight lanes, each its track's sound drawn as it goes by, the steps on top, sparks where notes land; you play
           a lane by touching it (left to right: up the scale, top to bottom: loud to soft), drag to glide through notes.
   PERFORM: the visual, with a side panel: clips (click to launch), four macros (drag), the trick pads (hold).
   SHOW: the visual alone, for a projector.
   The title bar switches views. The visual and its colours: tap the arrows on PERFORM and SHOW (or the wheel, SHIFT + wheel). MIT License. */
#include "mantris.h"
#include "synth.h"
#include "ui.h"
#include "viz.h"
#include "io.h"
#include "tables.h"
#include "drum.h"

/* The Web Player shows a stage of more than 400,000 pixels only every third picture (10 a second), a smaller one every
   second (15 a second). So the picture is 832 x 468. Everything here is placed on a grid of 960 x 540 (SW x SH) and the
   g_ calls below put it on the picture; fonts keep their size. What moves goes by the sound's time, never by pictures */
#define SW 960
#define SH 540
#define RW 832
#define RH 468
static uint16_t STAGE[RW * RH];
#define GK ((float)RW / (float)SW)
static inline int gx(int v) { return v < 0 ? -((-v * RW + SW / 2) / SW) : (v * RW + SW / 2) / SW; }
static const int FONT_H[VG_FONT_COUNT] = { 14, 16, 18, 26, 34, 34 };
static void g_rect(int x, int y, int w, int h, uint32_t c) { if (w <= 0 || h <= 0) return; int a = gx(x), b = gx(y), e = gx(x + w), f = gx(y + h); vg_rect(a, b, e > a ? e - a : 1, f > b ? f - b : 1, c); }
static void g_rect_a(int x, int y, int w, int h, uint32_t c, float al) { int a = gx(x), b = gx(y); vg_rect_a(a, b, gx(x + w) - a, gx(y + h) - b, c, al); }
static void g_frame(int x, int y, int w, int h, int th, uint32_t c) { int a = gx(x), b = gx(y); vg_frame(a, b, gx(x + w) - a, gx(y + h) - b, th, c); }
static void g_line(float x0, float y0, float x1, float y1, float w, uint32_t c) { vg_line(x0 * GK, y0 * GK, x1 * GK, y1 * GK, w * GK < 1 ? 1 : w * GK, c); }
static void g_circle(float x, float y, float rr, uint32_t c) { vg_circle(x * GK, y * GK, rr * GK, c); }
static void g_text(const char *s, int x, int y, int f, uint32_t c, int al) { vg_text(s, gx(x), gx(y + FONT_H[f] / 2) - FONT_H[f] / 2, f, c, al); }
static int g_text_width(const char *s, int f) { return vg_text_width(s, f) * SW / RW; }
static void g_text_fit(const char *s, int x, int y, int f, uint32_t c, int w)    /* in its box: a smaller font, then whole words, then letters */
{
  char b[24]; int i = 0; for (; s[i] && i < 23; i++) b[i] = s[i]; b[i] = 0;
  if (f == VG_BOLD && g_text_width(b, f) > w) f = VG_SMALL;
  if (g_text_width(b, f) > w) for (int k = i - 1; k > 2; k--) if (b[k] == ' ') { b[k] = 0; i = k; break; }
  while (i > 1 && g_text_width(b, f) > w) b[--i] = 0;
  g_text(b, x, y, f, c, 0);
}
static const uint32_t SCOL[NT] = { 0xFF2E88, 0xFFB020, 0xB8FF3C, 0x38E8FF, 0xA070FF, 0xFF6040, 0x40FFB0, 0xF0F0F0 };
enum { SV_VISION, SV_CANVAS, SV_DRAW, SV_PICTURE, SV_COUNT };
static const char *const SV_NAMES[SV_COUNT] = { "PERFORM", "PLAY", "DRAW", "SHOW" };
static int sview = SV_VISION;                        /* the stage opens on PERFORM */
static const char *const TRK_SHORT[16] = { "FREEZE", "FRZ ALL", "DIVE", "STUTTER", "OCT ALT", "OCT UP", "TALK", "OCT DN", "G1", "G2", "G3", "G4", "LOW P", "HIGH P", "REVERSE", "TAPE" };

static const char *trk_short(int k) { return k >= TR_GATE1 && k < TR_GATE1 + 4 ? gate_name(k - TR_GATE1) : TRK_SHORT[k]; }
static int tab_at(int x);
static int streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
void stage_init(void) { vibe_stage(STAGE, RW, RH, 0x0B0A10, 0); }

/* ---- the lanes' history: each track's loudness, 30 columns a second of sound --------------------------------------- */
#define HN 400
#define TICK 1600u                                    /* frames of sound per column */
static float HIS[NT][HN]; static uint8_t HHIT[NT][HN]; static int hw;
static uint32_t hits_at[NT]; static uint8_t hit_wait[NT]; static uint32_t tick_at; static int tick_ok;
static void note_burst(int t);
static uint64_t shown_at; static int shown;            /* when the stage was drawn last */
void stage_tick(void)                                 /* with every picture of the display too, so no note is missed between two of the stage */
{
  uint32_t now = (uint32_t)(vibe_frames() / TICK);
  if (!tick_ok) { tick_ok = 1; tick_at = now; for (int t = 0; t < NT; t++) hits_at[t] = VZ.hits[t]; }
  for (int t = 0; t < NT; t++) if (VZ.hits[t] != hits_at[t]) { hits_at[t] = VZ.hits[t]; hit_wait[t] = 1; note_burst(t); }
  if (shown && vibe_frames() - shown_at < 24000u) viz_run();      /* the visual moves with every picture of the display, not only with the stage's fewer ones */
  uint32_t n = now - tick_at; if (n == 0) return; tick_at = now; if (n > 30) n = 30;
  for (uint32_t i = 0; i < n; i++) {
    for (int t = 0; t < NT; t++) { float e = clampf(VZ.env[t] * 2.0f, 0, 1); int pv = (hw + HN - 1) % HN; HIS[t][hw] = i + 1 < n ? HIS[t][pv] + (e - HIS[t][pv]) * 0.5f : e; HHIT[t][hw] = i == 0 && hit_wait[t]; }
    hw = (hw + 1) % HN; }
  for (int t = 0; t < NT; t++) hit_wait[t] = 0;
}

/* ---- sparks ---------------------------------------------------------------------------------------------------- */
#define NSP 300
typedef struct { float x, y, vx, vy, life, ox, oy; uint32_t c; } spark;
static spark SP[NSP]; static int spw;
static uint32_t sr = 0xC0FFEEu;
static float srnd(void) { sr ^= sr << 13; sr ^= sr >> 17; sr ^= sr << 5; return (float)(sr & 0xFFFF) / 65535.0f; }
static void burst(float x, float y, uint32_t c, int n, float pow)
{
  for (int i = 0; i < n; i++) { spark *s = &SP[spw]; spw = (spw + 1) % NSP; float a = srnd(); s->x = s->ox = x; s->y = s->oy = y;
    s->vx = vd_sin(a + 0.25f) * pow * (0.3f + srnd()); s->vy = vd_sin(a) * pow * (0.3f + srnd()); s->life = 1; s->c = c; }
}
static float STEPS;                                   /* sixtieths of a second since the last picture of the stage */
static void sparks(void)                              /* each one a streak from where it was: at 15 pictures a second a dot would jump */
{
  int n = (int)(STEPS + 0.5f);
  for (int i = 0; i < NSP; i++) { spark *s = &SP[i]; if (s->life <= 0) continue;
    for (int k = 0; k < n && s->life > 0; k++) { s->x += s->vx; s->y += s->vy; s->vx *= 0.95f; s->vy *= 0.95f; s->life -= 0.025f; }
    if (s->life > 0) { float r = 1.0f + s->life * 2.5f; uint32_t c = vg_mix(0x0B0A10, s->c, s->life); g_line(s->ox, s->oy, s->x, s->y, r * 1.6f, vg_mix(0x0B0A10, c, 0.6f)); g_circle(s->x, s->y, r, c); }
    s->ox = s->x; s->oy = s->y; }
}

/* ---- touch ------------------------------------------------------------------------------------------------------- */
static int t_down, t_track = -1, t_note = -1, t_mac = -1, t_trick = -1; static float t_my;
#define LANE_Y0 56
#define LANE_H 50
#define LANE_X0 92
static int lane_note(int t, int x, int *vel, int y)
{
  int deg = (x - LANE_X0) * 22 / (SW - LANE_X0 - 16); if (deg < 0) deg = 0; if (deg > 21) deg = 21;
  int ly = y - (LANE_Y0 + t * LANE_H); *vel = clampi(127 - ly * 90 / LANE_H, 30, 127);
  int base = SONG.trk[t].engine == E_DRUM ? 36 : (t < 2 ? 36 : 48);
  if (SONG.trk[t].engine == E_DRUM) return 36 + deg % 8;
  return scale_note((int)SONG.scale, (int)SONG.key, deg, base);
}
static void lane_touch(int x, int y, int down)
{
  int t = (y - LANE_Y0) / LANE_H;
  if (down == 1) {
    if (t < 0 || t >= NT) return;
    if (x < LANE_X0) { ui_track(t); return; }
    t_track = t;
  }
  if (t_track < 0) return;
  if (down == 0) { if (t_note >= 0) ui_play(t_track, t_note, 0, 0); t_note = -1; t_track = -1; return; }
  int vel, n = lane_note(t_track, x, &vel, y);
  if (n != t_note) {
    if (t_note >= 0) ui_play(t_track, t_note, 0, 0);
    ui_play(t_track, n, vel, 1); t_note = n;
    burst((float)x, (float)y, SCOL[t_track], 10, 4.0f);
  }
}
/* VISION panel geometry */
#define PX 648
static int has_macros(int t) { return SONG.trk[t].engine != E_DRUM && SONG.trk[t].engine != E_OBJ; }
static int mac_track(void) { for (int i = 0; i < NT; i++) { int t = (UI.track + i) % NT; if (has_macros(t)) return t; } return -1; }   /* the macros' track: yours, or the next synth if yours is drums; -1: none at all */
#define GRID_Y 58
#define GRID_H 55
static void panel_touch(int x, int y, int down)
{
  if (down == 1 && x < PX && y < SH - 40) {          /* LIGHT SHOW off: the clips in the picture's place, one tap on or off */
    int t = (x - 8) / 79, c = (y - GRID_Y) / GRID_H; if (x >= 8 && t < NT && y >= GRID_Y && c < NCLIP) ui_clip(t, c); return; }
  if (down == 0) {
    if (t_trick >= 0) ui_trick(t_trick, 0);
    t_trick = -1; t_mac = -1; return;
  }
  if (down == 2) {                                   /* a drag: the macro under the finger */
    int mt = mac_track(); if (t_mac >= 0 && mt >= 0) { float d = (t_my - (float)y) / 150.0f; t_my = (float)y;
      track_t *tr = &SONG.trk[mt]; float v = clampf(tr->p[SL_MAC0 + t_mac] + d, 0, 1); ui_take_knob(mt, SL_MAC0 + t_mac);
      tr->p[SL_MAC0 + t_mac] = v; vibe_param_set(P_MAC0 + mt * 4 + t_mac, v); mac_route(tr, t_mac); viz_touch(VT_OTHER, v, d * 20.0f); }
    return;
  }
  if (x < PX) { int t = (x - 8) / 79; if (t >= 0 && t < NT) ui_track(t); return; }   /* the names along the bottom: that track */
  if (y >= 78 && y < 78 + 4 * 28 && x >= PX + 10) {  /* the scenes: 2 columns x 4 rows */
    int c = (y - 78) / 28 * 2 + ((x - PX - 10) >= 146); if (c >= 0 && c < NCLIP) ui_scene(c);
    return;
  }
  if (y >= 196 && y < 214) {                         /* the track the macros play: tap for the next synth track */
    int m0 = mac_track(); for (int go = 0; go < 2 && m0 >= 0; go++)      /* one that sounds now, if any other does */
      for (int i = 1; i < NT; i++) { int t = (m0 + i) % NT; if (has_macros(t) && (go || !ui_silent(t))) { ui_track(t); return; } }
    return; }
  if (y >= 214 && y < 300) { int m = (x - PX - 8) / 76; if (m >= 0 && m < 4) { t_mac = m; t_my = (float)y; } return; }
  if (y >= 312 && y < 358) {                          /* the visual: arrows round it, the middle changes the colours */
    if (x < PX + 70) viz_step(-1); else if (x > SW - 70 || CALM) viz_step(1); else viz_pal_step(1);
    return; }
  if (y >= 372 && y < 372 + 4 * 34) { int c = (x - PX - 8) / 74, r = (y - 372) / 34; if (c >= 0 && c < 4) { t_trick = r * 4 + c; ui_trick(t_trick, 1); } return; }
}
/* DRAW: the wave table (32 points) on the left, the two LFO shapes (16 points) of the track on the right */
#define DW_X 16
#define DW_Y 70
#define DW_W 560
#define DW_H 230
#define DC_Y 400
#define DC_H 88
#define DL_X 600
#define DL_W 344
#define DL_H 170
static int curve_slot(const char **nm)               /* the knob last turned on this track, else the obvious one */
{
  if (UI_CURVE_TRACK == UI.track && UI_CURVE_SLOT >= 0) { *nm = UI_CURVE_NAME; return UI_CURVE_SLOT; }
  if (SONG.trk[UI.track].engine == E_DRUM) { *nm = "TUNE"; return UI.row * DSLOTS + DK_TUNE; }
  *nm = "CUTOFF"; return SL_CUT;
}
static int dr_panel = -1, dr_lx = -1; static float dr_ly;
static int draw_clip(void);
static int curve_page(void)                          /* the page of 16 steps the curve shows: where the playhead is, while it plays */
{
  int cc = draw_clip(); if (VZ.playing && VZ.cur_clip[UI.track] == cc) { int pos = VZ.row_pos[UI.track][UI.row]; if (pos >= 0) return pos / 16; }
  return UI.step_page;
}
static int draw_clip(void) { int c = VZ.cur_clip[UI.track]; return VZ.playing && c >= 0 ? c : UI.sel_clip; }   /* the curve: in the clip you hear */
static void st_cpy(char *d, const char *s) { while ((*d++ = *s++)) {} }
static void st_cat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)) {} }
static int no_wave(void) { int e = (int)SONG.trk[UI.track].engine; return e == E_DRUM || e == E_OBJ; }
static int wave_track(void) { if (SONG.trk[UI.track].engine == E_WAVE) return UI.track; for (int t = 0; t < NT; t++) if (SONG.trk[t].engine == E_WAVE) return t; return -1; }
static int lfo_dest(const track_t *tr, int k)            /* where the LFO goes in the matrix: the first slot it moves, 0 if none */
{
  for (int m = 0; m < 8; m++) { int so = choice(tr->p[SL_MSRC0 + m], NMSRC), de = choice(tr->p[SL_MDST0 + m], NMDST);
    float a = tr->p[SL_MAMT0 + m] * 2.0f - 1.0f; if (so == 2 + k && de && (a > 0.02f || a < -0.02f)) return de; }
  return 0;
}
static void lfo_route(track_t *tr, int k)                /* a drawn LFO that goes nowhere is heard on the cutoff */
{
  if (lfo_dest(tr, k)) return;
  for (int m = 0; m < 8; m++) if (!choice(tr->p[SL_MSRC0 + m], NMSRC) || !choice(tr->p[SL_MDST0 + m], NMDST)) {
    tr->p[SL_MSRC0 + m] = choice_v(2 + k, NMSRC); tr->p[SL_MDST0 + m] = choice_v(D_CUT, NMDST); tr->p[SL_MAMT0 + m] = 0.8f; return; }
}
static int step_any(const clip_t *cl, int st) { for (int r = 0; r < NROW; r++) if (S_VEL(cl->st[r][st])) return r + 1; return 0; }
#define DT_Y 500                                     /* the tracks, at the bottom: tap one to draw on it */
static void draw_point(int panel, int x, int y)
{
  if (panel == 3) {                                  /* the curve over the 16 steps of the page: a lock on each step that plays */
    int i = clampi((x - DW_X) * 16 / DW_W, 0, 15), st = curve_page() * 16 + i; float v = clampf(1.0f - (float)(y - DC_Y) / (float)DC_H, 0, 1);
    int cc = draw_clip(); const char *nm; int cs = curve_slot(&nm);
    if (SONG.trk[UI.track].engine == E_DRUM) { if (S_VEL(SONG.clip[UI.track][cc].st[UI.row][st])) lock_set(UI.track, cc, UI.row, st, cs, v); }   /* drums: the sound's own row */
    else for (int r = 0; r < NROW; r++) if (S_VEL(SONG.clip[UI.track][cc].st[r][st])) lock_set(UI.track, cc, r, st, cs, v);              /* every note on that step */
    UI.dirty = 1; return;
  }
  if (panel != 3 && no_wave()) return;              /* drums and objects have no wave and no LFO to draw */
  if (panel == 0) {
    int i = (x - DW_X) * 32 / DW_W; i = clampi(i, 0, 31); float v = clampf(1.0f - (float)(y - DW_Y) / (float)DW_H * 2.0f, -1, 1);
    SONG_WAVE[i] = (uint8_t)clampi((int)((v + 1.0f) * 127.5f), 1, 255); WAVE_DIRTY = 1;
    /* a drawn wave is heard on the DRAWN table of a WAVE track: osc A takes it */
    track_t *tr = &SONG.trk[UI.track]; if (tr->engine == E_WAVE) tr->p[SL_A_TAB] = choice_v(T_DRAWN, NTAB);
  } else {
    int k = panel - 1, y0 = DW_Y + k * (DL_H + 40);
    int i = clampi((x - DL_X) * 16 / DL_W, 0, 15); float v = clampf(1.0f - (float)(y - y0) / (float)DL_H, 0, 1);
    track_t *tr = &SONG.trk[UI.track]; tr->lfo_draw[k][i] = v;
    if (tr->engine != E_DRUM && tr->engine != E_OBJ) { tr->p[k ? SL_L2SHAPE : SL_L1SHAPE] = 1.0f; lfo_route(tr, k); }   /* DRAWN is the last shape */
  }
  UI.dirty = 1;
}
static int draw_panel_at(int x, int y)
{
  if (x >= DW_X && x < DW_X + DW_W && y >= DC_Y && y < DC_Y + DC_H) return 3;
  if (x >= DW_X && x < DW_X + DW_W && y >= DW_Y && y < DW_Y + DW_H) return 0;
  for (int k = 0; k < 2; k++) { int y0 = DW_Y + k * (DL_H + 40); if (x >= DL_X && x < DL_X + DL_W && y >= y0 && y < y0 + DL_H) return 1 + k; }
  return -1;
}
static void draw_touch(int x, int y, int down)
{
  if (down == 0) { dr_panel = -1; return; }
  if (down == 1 && y >= DT_Y) { int t = x * NT / SW; if (t >= 0 && t < NT) ui_track(t); dr_panel = -1; return; }
  if (down == 1) { dr_panel = draw_panel_at(x, y); dr_lx = x; dr_ly = (float)y;
    if (dr_panel == 0 && SONG.trk[UI.track].engine != E_WAVE) { int w = wave_track(); if (w >= 0) ui_track(w); dr_panel = -1; return; } }   /* only a WAVE track plays the drawing: a tap goes to one */
  if (dr_panel < 0) return;
  int a = dr_lx < x ? dr_lx : x, b = dr_lx < x ? x : dr_lx;           /* a fast stroke leaves no gaps */
  for (int xx = a; xx <= b; xx += 4) { float f = b > a ? (float)(xx - dr_lx) / (float)(x - dr_lx) : 1; draw_point(dr_panel, xx, (int)(dr_ly + ((float)y - dr_ly) * f)); }
  draw_point(dr_panel, x, y);
  dr_lx = x; dr_ly = (float)y;
}

void stage_event(const vibe_event *e)
{
  if (e->midi[0] != 0) return;                       /* one finger is enough */
  int x = VIBE_STAGE_X(e) * SW / RW, y = VIBE_STAGE_Y(e) * SH / RH;      /* on the grid */
  if (e->id == VIBE_STAGE_WHEEL) {
    if (e->midi[1] & VIBE_STAGE_MOD_SHIFT) viz_pal_step(e->value > 0 ? 1 : -1);
    else if (sview == SV_PICTURE) show_wheel(e->value);
    else viz_step(e->value > 0 ? 1 : -1);
    return;
  }
  int down = e->id == VIBE_STAGE_DOWN ? 1 : e->id == VIBE_STAGE_MOVE ? 2 : e->id == VIBE_STAGE_UP ? 0 : -1;
  if (down < 0) return;
  if (down == 1) ui_wake();
  if (down == 1 && y < 46) { int k = tab_at(x); if (k >= 0) sview = k; return; }   /* the tabs: tap the view you want */
  t_down = down != 0;
  if (sview == SV_CANVAS) lane_touch(x, y, down);
  else if (sview == SV_VISION && (x >= PX || down != 1 || y >= SH - 40 || CALM)) panel_touch(x, y, down);
  else if (sview == SV_DRAW) draw_touch(x, y, down);
  else if (sview == SV_PICTURE && down == 1) {
    if (y >= SH - 40) { int k = (x - 12) / 236; if (k == 0) show_wheel(x < 124 ? -1 : 1); else if (k == 1) show_click(); else if (k == 2) viz_pal_step(1); else show_auto_on(); }
    else show_click(); }
}

/* ---- drawing ------------------------------------------------------------------------------------------------------ */
#define TAB_X 190
#define TAB_W 96
static int tab_at(int x) { int k = (x - TAB_X) / TAB_W; return x >= TAB_X && k >= 0 && k < SV_COUNT ? k : -1; }
static void tabs(void)
{
  for (int k = 0; k < SV_COUNT; k++) { int x = TAB_X + k * TAB_W, on = k == sview;
    g_rect(x + 2, 8, TAB_W - 4, 30, on ? 0x2A2238 : 0x14121C); if (on) g_rect(x + 2, 35, TAB_W - 4, 3, 0xFF2E88);
    g_text(SV_NAMES[k], x + TAB_W / 2, 15, VG_SMALL, on ? 0xFFFFFF : 0x8A80A0, 1); }
}
static void title(void)
{
  char b[48], n[12];
  cat_draw((int)(30 * GK), (int)(24 * GK), 15, 1);
  g_text("MANTRIS", 58, 8, VG_BIG, 0xFF2E88, 0);
  (void)n; g_text(scene_name(VZ.scene), 592, 14, VG_MED, REQ.hold ? 0xFFB020 : 0xC8C0D8, 0); if (REQ.hold) g_text("HOLD", 592, 34, VG_SMALL, 0xFFB020, 0);
  tabs();
  { int mx = cat_mantis_x(); if (mx > 0) mantis_draw((float)mx * 2.0f * GK, 42.0f * GK, 1.15f, VZ.beat16); }   /* the mantis runs over the tabs, drawn last */
  { char *d = b; const char *s = KEY_NAMES[SONG.key % 12]; while (*s) *d++ = *s++; *d++ = ' '; s = SCALE_NAMES[SONG.scale % NSCALE]; while (*s) *d++ = *s++; *d = 0; }
  g_text(b, 880, 18, VG_SMALL, 0xA098B0, 2);
  g_text(vg_itoa((int)(SONG.bpm + 0.5f), n), 944, 6, VG_BIG, 0x38E8FF, 2);
  if (VZ.build_on) { g_rect(0, 44, (int)(960 * VZ.build), 3, 0xB8FF3C); }
}

static void note_burst(int t)
{
  if (CALM || !shown || sview != SV_CANVAS || vibe_frames() - shown_at > 24000u) return;
  int drum = SONG.trk[t].engine == E_DRUM; burst((float)(SW - 16), (float)(LANE_Y0 + t * LANE_H + LANE_H / 2), SCOL[t], drum ? 6 : 12, drum ? 3.0f : 5.0f);
}
static void backdrop(float gain) { if (CALM) vg_rect(0, 0, RW, RH, 0x0B0A10); else viz_blit(STAGE, RW, 0, 0, RW, RH, gain, 0x0B0A10); }
static void canvas(void)
{
  backdrop(0.22f);
  title();
  int px = SW - 16;                                    /* the newest column is at the right, the past scrolls left */
  for (int t = 0; t < NT; t++) {
    int y0 = LANE_Y0 + t * LANE_H, cy = y0 + LANE_H / 2; uint32_t c = SCOL[t]; track_t *tr = &SONG.trk[t];
    int muted = tr->mute != 0;
    g_rect(8, y0 + 2, 80, LANE_H - 4, vg_mix(0x0B0A10, c, t == UI.track ? 0.55f : 0.25f));
    g_text_fit(tr->name[0] ? tr->name : ENGINE_NAMES[tr->engine], 14, y0 + 5, VG_BOLD, muted ? 0x605870 : c, 72);
    if (tr->name[0] && !streq(tr->name, ENGINE_NAMES[tr->engine])) g_text(ENGINE_NAMES[tr->engine], 14, y0 + 26, VG_SMALL, t == UI.track ? 0xF0E8F4 : vg_mix(c, 0x0B0A10, 0.4f), 0);
    else { char n[4]; g_text(vg_itoa(t + 1, n), 14, y0 + 26, VG_SMALL, t == UI.track ? 0xF0E8F4 : vg_mix(c, 0x0B0A10, 0.4f), 0); }
    g_rect_a(LANE_X0, y0 + 2, SW - LANE_X0 - 8, LANE_H - 4, 0x14121C, 0.55f);
    /* the sound so far: a mirrored band, its thickness the loudness, a drum's hits as spikes */
    int drum = tr->engine == E_DRUM;
    { int rx = gx(px), rl = gx(LANE_X0 + 2); float rc = (float)cy * GK, rh = (float)LANE_H * GK;                  /* in the picture's own pixels, two a column: it scrolls without a shimmer */
    for (int i = 0; i < HN; i++) {
      int k = (hw - 1 - i + HN) % HN, x = rx - i * 2; if (x < rl) break;
      float h = HIS[t][k] * rh * 0.45f, fade = 1.0f - (float)i / (float)HN * 0.75f;
      uint32_t col = vg_mix(0x0B0A10, c, (muted ? 0.25f : 0.85f) * fade);
      if (drum) { if (HHIT[t][k]) vg_rect(x, (int)(rc - rh * 0.42f), 2, (int)(rh * 0.84f), col); else if (h > 1) vg_rect(x, (int)(rc - h / 3), 2, (int)(h * 2 / 3) + 1, vg_mix(0x0B0A10, c, 0.4f * fade)); }
      else if (h > 0.5f) vg_rect(x, (int)(rc - h), 2, (int)(h * 2) + 1, col);
      if (HHIT[t][k] && !drum) vg_circle((float)x, rc - h - 3, 2, 0xFFFFFF);
    } }
    /* the playing clip's steps of the first rows as marks over the lane, the playhead on them */
    int ci = VZ.cur_clip[t];
    if (ci >= 0) {
      clip_t *cl = &SONG.clip[t][ci]; int len = R_LEN(cl->row[0]); if (len > 64) len = 64;
      float w = (float)(SW - LANE_X0 - 24) / (float)len;
      for (int s = 0; s < len; s++) { int on = 0; for (int r = 0; r < NROW; r++) if (S_VEL(cl->st[r][s])) { on = 1; break; }
        if (on) g_rect(LANE_X0 + 6 + (int)((float)s * w), y0 + 4, (int)w - 2 > 2 ? (int)w - 2 : 2, 3, vg_mix(0x0B0A10, c, VZ.row_pos[t][0] == s ? 1.0f : 0.5f)); }
      int pp = VZ.row_pos[t][0]; if (pp >= 0 && pp < len) g_rect(LANE_X0 + 6 + (int)((float)pp * w), y0 + 2, 2, LANE_H - 4, 0xFFFFFF);
    }
    if (t_track == t && t_note >= 0) g_frame(LANE_X0, y0 + 2, SW - LANE_X0 - 8, LANE_H - 4, 2, c);
  }
  sparks();
  /* below: what is held, the level */
  int y = LANE_Y0 + NT * LANE_H + 6;
  uint32_t tr_ = REQ.trick; char b[64]; b[0] = 0; int bi = 0;
  for (int k = 0; k < TR_COUNT; k++) if (tr_ >> k & 1) { const char *s = trk_short(k); while (*s && bi < 60) b[bi++] = *s++; b[bi++] = ' '; }
  b[bi] = 0;
  g_text(bi ? b : "TOUCH A LANE TO PLAY IT", 16, y, VG_MED, bi ? 0xB8FF3C : 0x4A4058, 0);
  g_rect(700, y + 6, 240, 8, 0x1E1A28); g_rect(700, y + 6, (int)(240 * clampf(SIG.level * 1.4f, 0, 1)), 8, SIG.level > 0.7f ? 0xFF6040 : 0x40FFB0);
}

static void arc(float cx, float cy, float r, float v, uint32_t c)
{
  for (int i = 0; i < 40; i++) { float a0 = 0.625f - (float)i / 40.0f * 0.75f, a1 = 0.625f - (float)(i + 1) / 40.0f * 0.75f;
    uint32_t col = (float)i / 40.0f < v ? c : 0x2A2436;
    g_line(cx + vd_sin(a0 + 0.25f) * r, cy - vd_sin(a0) * r, cx + vd_sin(a1 + 0.25f) * r, cy - vd_sin(a1) * r, 5, col); }
  float a = 0.625f - v * 0.75f; g_circle(cx + vd_sin(a + 0.25f) * r, cy - vd_sin(a) * r, 5, 0xFFFFFF);
}
static void clip_grid(void)
{
  g_rect(0, 0, PX, SH - 40, 0x0B0A10);
  for (int t = 0; t < NT; t++) for (int c = 0; c < NCLIP; c++) {
    const clip_t *cl = &SONG.clip[t][c]; int x = 8 + t * 79, y = GRID_Y + c * GRID_H, w = 75, h = GRID_H - 5;
    int pl = ui_plays(t) == c, want = ui_want(t), blink = (VZ.beat16 & 2) != 0, mute = SONG.trk[t].mute != 0;
    uint32_t col = !cl->used ? pl ? vg_mix(0x15131D, SCOL[t], 0.25f) : 0x15131D : vg_mix(0x17141F, SCOL[t], pl ? mute ? 0.45f : 0.95f : 0.28f);
    g_rect(x, y, w, h, col);
    if (cl->used) g_text_fit(scene_name(c), x + 6, y + 6, VG_SMALL, pl ? 0x0B0A10 : 0xE8E0F0, w - 10);
    if (pl) { const row_t *rw = &cl->row[t == UI.track ? UI.row : 0]; int len = R_LEN(*rw), pos = VZ.row_pos[t][t == UI.track ? UI.row : 0];      /* how far it is */
      g_rect(x + 6, y + h - 12, w - 12, 5, vg_mix(col, 0x0B0A10, 0.35f)); if (len > 0 && pos >= 0) g_rect(x + 6, y + h - 12, (w - 12) * (pos + 1) / len, 5, 0x0B0A10); }
    if (VZ.playing && blink && (want == c + 1 || (pl && want == 0))) g_frame(x, y, w, h, 3, 0xFFFFFF);                    /* waits for the bar */
    else if (t == UI.track && c == UI.sel_clip) g_frame(x, y, w, h, 2, 0xFFFFFF); }
}
static void vision(int panel)
{
  if (!panel) { show_draw(STAGE, RW, RH, STEPS); g_rect_a(0, 0, SW, 46, 0x000000, 0.45f); title();
    g_rect_a(0, SH - 40, SW, 40, 0x000000, 0.5f);                    /* the show's own buttons, along the bottom */
    static const char *const SB[4] = { "<  SHAPE  >", "LOOK", "COLOURS", "AUTO" };
    for (int k = 0; k < 4; k++) { int x = 12 + k * 236; g_rect(x, SH - 34, 224, 28, 0x1E1A28);
      char t[32]; int i = 0; char pn[24]; viz_pal_label(pn); const char *s = k == 0 ? show_geo_name() : k == 2 ? pn : SB[k];
      if (k == 0) { t[i++] = '<'; t[i++] = ' '; t[i++] = ' '; } while (*s && i < 26) t[i++] = *s++; if (k == 0) { t[i++] = ' '; t[i++] = ' '; t[i++] = '>'; } t[i] = 0;
      g_text(t, x + 112, SH - 28, VG_SMALL, 0xE8E0F0, 1); }
    return; }
  if (CALM) clip_grid(); else viz_blit(STAGE, RW, 0, 0, gx(PX), gx(SH - 40), 1.0f, 0x000000);
  g_rect(PX, 0, SW - PX, SH, 0x0E0C14); g_rect(PX, 0, 1, SH, 0x2A2436);
  g_rect(0, SH - 40, PX, 40, 0x0B0A10);
  cat_draw((int)(30 * GK), (int)(24 * GK), 15, 1);
  g_text("MANTRIS", 58, 8, VG_BIG, 0xFF2E88, 0);
  tabs();
  { int mx = cat_mantis_x(); if (mx > 0) mantis_draw((float)mx * 2.0f * GK, 42.0f * GK, 1.15f, VZ.beat16); }   /* the mantis runs over the tabs, drawn last */
  { int nb = bar16(), w = 384 / nb; for (int i = 0; i < nb; i++) g_rect(190 + i * w, 40, w - 3, 3, i == VZ.beat16 ? 0xFFFFFF : 0x4A4060); }
  char n[12];
  g_text(scene_name(VZ.scene), PX + 12, 12, VG_MED, REQ.hold ? 0xFFB020 : 0xFFFFFF, 0); if (REQ.hold) g_text("HOLD", PX + 12, 34, VG_SMALL, 0xFFB020, 0);
  g_text(vg_itoa((int)(SONG.bpm + 0.5f), n), SW - 14, 6, VG_BIG, 0x38E8FF, 2);
  g_text("SCENES: TAP ONE TO PLAY IT", PX + 12, 58, VG_SMALL, 0x6A6080, 0);
  for (int c = 0; c < NCLIP; c++) {                  /* the eight scenes by name: the one playing lit, the one asked for framed */
    int x = PX + 10 + (c % 2) * 146, y = 78 + (c / 2) * 28, pl = ui_scene_on(c), any = 0;
    for (int t = 0; t < NT; t++) any |= SONG.clip[t][c].used != 0;
    g_rect(x, y, 140, 24, pl ? 0xFF2E88 : any ? 0x2A2238 : 0x16131E);
    int wait = 0; for (int t = 0; t < NT; t++) wait += ui_want(t) == c + 1;
    if (wait > 1 && !pl) g_frame(x, y, 140, 24, 1, 0xFF2E88);
    g_text(scene_name(c), x + 70, y + 5, VG_SMALL, pl ? 0x0B0A10 : any ? 0xE8E0F0 : 0x5A5070, 1); }
  { int mi = mac_track(), none = mi < 0; const track_t *mt = &SONG.trk[none ? UI.track : mi];
    char b[64]; int q = none ? 0 : ui_silent(mi);      /* a track with nothing to play: say so, its macros cannot be heard */
    if (q) { st_cpy(b, mt->name); st_cat(b, q == 1 ? ": MUTED" : ": NO NOTES"); }
    else { st_cpy(b, "MACROS: "); st_cat(b, mt->name); }
    g_text_fit(b, PX + 12, 200, VG_SMALL, q ? 0xFFB020 : 0xC8C0D8, 212);
    g_text(none ? "NO SYNTH TRACK" : "TAP: NEXT", SW - 12, 200, VG_SMALL, none ? 0xFFB020 : 0x6A6080, 2);
    static const uint32_t MC[4] = { 0xFF2E88, 0x38E8FF, 0xB8FF3C, 0xFFB020 };
    static const char *const MN[4] = { "TONE", "DIRT", "MOTION", "SPACE" };
    for (int m = 0; m < 4; m++) { float cx = (float)(PX + 46 + m * 76); arc(cx, 250, 24, mt->p[SL_MAC0 + m], none ? 0x3A3448 : MC[m]);
      g_text(MN[m], (int)cx, 274, VG_SMALL, none ? 0x4A4458 : MC[m], 1); g_text(mac_target(mt, m), (int)cx, 290, VG_SMALL, 0x8A80A0, 1); } }
  /* what is happening, big */
  g_rect(PX + 10, 312, SW - PX - 20, 46, 0x163A44);
  char b[48]; int bi = 0; uint32_t tr_ = REQ.trick;
  for (int k = 0; k < TR_COUNT && bi < 30; k++) if (tr_ >> k & 1) { const char *s = trk_short(k); while (*s && bi < 44) b[bi++] = *s++; b[bi++] = ' '; }
  if (!bi) { const char *s = VZ.build_on ? "BUILD" : CALM ? "LIGHT SHOW OFF" : VZ.playing ? VIZ_NAMES[viz_mode] : "STOPPED"; while (*s) b[bi++] = *s++;
    if (!CALM && VZ.playing && !VZ.build_on && viz_auto) for (s = ", AUTO"; *s; s++) b[bi++] = *s; }
  b[bi] = 0; g_text(b, PX + 154, 314, VG_MED, 0xE8E0F0, 1);
  g_text("<", PX + 26, 318, VG_BIG, 0x38E8FF, 1); g_text(">", SW - 26, 318, VG_BIG, 0x38E8FF, 1);
  { char p[48] = "TAP FOR COLOURS: "; if (CALM) st_cpy(p, "TAP A CLIP: ON / OFF"); else viz_pal_label(p + 17); g_text(p, PX + 154, 337, VG_SMALL, 0x6AB0C0, 1); }
  static const uint32_t PC[4] = { 0x38E8FF, 0xFF2E88, 0xB8FF3C, 0xFFB020 };
  for (int k = 0; k < 16; k++) { int x = PX + 10 + (k % 4) * 74, y = 376 + (k / 4) * 34; int on = (tr_ >> k & 1) != 0; uint32_t c = PC[k / 4];
    g_rect(x, y, 68, 28, on ? c : vg_mix(0x0E0C14, c, 0.18f)); g_frame(x, y, 68, 28, 1, vg_mix(0x0E0C14, c, 0.6f));
    { const char *nm = trk_short(k); g_text(nm, x + 34, y + 6, g_text_width(nm, VG_BOLD) > 62 ? VG_SMALL : VG_BOLD, on ? 0x0B0A10 : c, 1); } }
  for (int t = 0; t < NT; t++) { int x = 12 + t * 79; g_text_fit(SONG.trk[t].name[0] ? SONG.trk[t].name : ENGINE_NAMES[SONG.trk[t].engine], x, SH - 34, VG_SMALL, SCOL[t], 74);
    if (t == UI.track) g_rect(x - 4, SH - 5, 74, 3, 0xE8E0F0);
    g_rect(x, SH - 14, 66, 4, 0x2A2436); g_rect(x, SH - 14, (int)(66 * SIG.env[t]), 4, SCOL[t]); }
}

static void drawview(void)
{
  backdrop(0.18f);
  title();
  track_t *tr = &SONG.trk[UI.track]; uint32_t c = SCOL[UI.track], cw = no_wave() ? 0x3A3448 : c;   /* cw: the wave and the LFOs, grey where the track has none */
  /* the wave */
  g_rect_a(DW_X, DW_Y, DW_W, DW_H, 0x14121C, 0.8f); g_frame(DW_X, DW_Y, DW_W, DW_H, 1, 0x3A3448);
  g_rect(DW_X, DW_Y + DW_H / 2, DW_W, 1, 0x3A3448);
  int isw = tr->engine == E_WAVE, wt = wave_track();
  { char h[72]; if (isw) st_cpy(h, "WAVE: DRAW IT, OSC A OF THIS TRACK PLAYS IT");
    else if (wt >= 0) { st_cpy(h, "WAVE: ONLY WAVE TRACKS PLAY IT. TAP HERE FOR "); st_cat(h, SONG.trk[wt].name[0] ? SONG.trk[wt].name : "TRACK"); }
    else st_cpy(h, "WAVE: NO WAVE TRACK. ON SOUND, PICK WAVE FOR ONE");
    g_text(h, DW_X, DW_Y - 22, VG_SMALL, isw ? 0xA098B0 : 0xFFB020, 0); }
  uint32_t cwv = isw ? c : 0x3A3448;
  float px = 0, py = 0;
  for (int i = 0; i < 32; i++) { float v = SONG_WAVE[i] ? (float)SONG_WAVE[i] / 127.5f - 1.0f : vd_sin((float)i / 32.0f) * 0.8f + vd_sin((float)i * 3.0f / 32.0f) * 0.2f;
    float x = (float)DW_X + ((float)i + 0.5f) * DW_W / 32.0f, y = (float)DW_Y + (1.0f - v) * DW_H * 0.5f;
    g_rect((int)x - DW_W / 64 + 2, v > 0 ? (int)y : DW_Y + DW_H / 2, DW_W / 32 - 4, (int)(v > 0 ? (float)(DW_Y + DW_H / 2) - y : y - (float)(DW_Y + DW_H / 2)) + 1, vg_mix(0x14121C, cwv, 0.35f));
    if (i) g_line(px, py, x, y, 3, cwv); px = x; py = y; }
  /* under it: what this track plays now, live, and which table OSC A reads: draw, and the sound changes here */
  { int t = UI.track, ny = DW_Y + DW_H + 14, nw = 300, nh = 50; char h[72];
    g_rect_a(DW_X, ny, nw, nh, 0x0E0C14, 0.85f); g_frame(DW_X, ny, nw, nh, 1, 0x2A2436);
    float cyy = (float)ny + (float)nh * 0.5f;
    if (VZ.env[t] > 0.002f) { int per = sig_period(t), win = per * 2; if (win < 96) win = 96; if (win > 1400) win = 1400;
      uint32_t st = VZ.ring_w - 64u - (uint32_t)win - (uint32_t)per; for (int i = 0; i < per && i < 1000; i++) { if (TRING[t][(st + (uint32_t)i) & (TRN - 1)] <= 0 && TRING[t][(st + (uint32_t)i + 1) & (TRN - 1)] > 0) { st += (uint32_t)i; break; } }
      float pk = 0.02f; for (int i = 0; i < win; i++) { float a = TRING[t][(st + (uint32_t)i) & (TRN - 1)]; a = a < 0 ? -a : a; if (a > pk) pk = a; }
      float lx = 0, ly = 0; for (int i = 0; i <= nw - 8; i += 2) { float v = TRING[t][(st + (uint32_t)(i * win / (nw - 8))) & (TRN - 1)] / pk, x = (float)(DW_X + 4 + i), y = cyy - v * (float)nh * 0.4f; if (i) g_line(lx, ly, x, y, 2, c); lx = x; ly = y; } }
    else g_line((float)DW_X + 4, cyy, (float)(DW_X + nw - 4), cyy, 1, 0x3A3448);
    st_cpy(h, SONG.trk[t].name[0] ? SONG.trk[t].name : "THE TRACK"); st_cat(h, " NOW");
    g_text(h, DW_X + nw + 12, ny + 4, VG_SMALL, 0xC8C0D8, 0);
    if (isw) { int tab = choice(tr->p[SL_A_TAB], NTAB); st_cpy(h, tab == T_DRAWN ? "OSC A PLAYS YOUR WAVE" : "OSC A PLAYS "); if (tab != T_DRAWN) { st_cat(h, TABLE_NAMES[tab]); st_cat(h, ": DRAW TO SWAP"); }
      g_text(h, DW_X + nw + 12, ny + 26, VG_SMALL, tab == T_DRAWN ? c : 0xFFB020, 0); } }
  /* the curve over the steps: the last sound knob turned, one lock per playing step */
  {
    g_rect_a(DW_X, DC_Y, DW_W, DC_H, 0x14121C, 0.8f); g_frame(DW_X, DC_Y, DW_W, DC_H, 1, 0x3A3448);
    int cc = draw_clip(); const clip_t *cl = &SONG.clip[UI.track][cc]; int pos = VZ.cur_clip[UI.track] == cc ? VZ.row_pos[UI.track][UI.row] : -1;
    int cpg = curve_page(); int drum = tr->engine == E_DRUM, any = 0; for (int i = 0; i < 16; i++) any |= drum ? S_VEL(cl->st[UI.row][cpg * 16 + i]) != 0 : step_any(cl, cpg * 16 + i);
    char h[96]; const char *cn; int cs = curve_slot(&cn); st_cpy(h, "STEP CURVE: "); st_cat(h, cn);
    st_cat(h, any ? " ON EACH STEP OF " : ". NO STEPS YET IN "); st_cat(h, scene_name(cc));
    if (any) { char n[8]; st_cat(h, ", STEPS "); st_cat(h, vg_itoa(cpg * 16 + 1, n)); st_cat(h, "-"); st_cat(h, vg_itoa(cpg * 16 + 16, n)); }
    g_text(h, DW_X, DC_Y - 22, VG_SMALL, any ? 0xA098B0 : 0xFFB020, 0);
    for (int i = 0; i < 16; i++) {
      int st = cpg * 16 + i; float x = (float)DW_X + (float)i * DW_W / 16.0f, w = (float)DW_W / 16.0f;
      int rr = drum ? (S_VEL(cl->st[UI.row][st]) ? UI.row + 1 : 0) : step_any(cl, st), on = rr != 0; float v;
      int lk = on && lock_find(UI.track, cc, rr - 1, st, cs, &v); if (!lk) v = tr->p[cs];
      uint32_t col = !on ? 0x1E1A28 : lk ? c : vg_mix(0x1E1A28, c, 0.35f); if (st == pos) col = vg_mix(col, 0xFFFFFF, 0.5f);
      g_rect((int)x + 3, DC_Y + (int)((1.0f - v) * DC_H), (int)w - 6, (int)(v * DC_H), col);
    }
  }
  /* the LFOs */
  for (int k = 0; k < 2; k++) {
    int y0 = DW_Y + k * (DL_H + 40);
    g_rect_a(DL_X, y0, DL_W, DL_H, 0x14121C, 0.8f); g_frame(DL_X, y0, DL_W, DL_H, 1, 0x3A3448);
    { char h[64]; int de = lfo_dest(tr, k); st_cpy(h, k ? "LFO 2: " : "LFO 1: ");
      if (no_wave()) st_cat(h, "NONE ON THIS TRACK");
      else if (de) { st_cat(h, "DRAW IT, IT MOVES "); st_cat(h, de < 9 ? MDST_NAMES[de] : "THE SOUND"); }
      else st_cat(h, "DRAW IT AND IT MOVES CUTOFF");
      g_text(h, DL_X, y0 - 22, VG_SMALL, no_wave() ? 0xFFB020 : 0xA098B0, 0); }
    float lx = 0, ly = 0;
    for (int i = 0; i <= 16; i++) { float v = tr->lfo_draw[k][i & 15]; float x = (float)DL_X + (float)i * DL_W / 16.0f, y = (float)y0 + (1.0f - v) * DL_H;
      if (i) g_line(lx, ly, x, ly, 3, cw), g_line(x, ly, x, y, 1, vg_mix(0x14121C, cw, 0.5f)); lx = x; ly = y; }
    float lv = LFOV[UI.track][k] * 0.5f + 0.5f; g_circle((float)(DL_X + DL_W + 10), (float)y0 + (1.0f - lv) * DL_H, 6, 0xFFFFFF);
  }
  for (int t = 0; t < NT; t++) { int x = t * SW / NT, w = SW / NT; uint32_t tc = SCOL[t]; int on = t == UI.track;
    g_rect(x + 3, DT_Y, w - 6, 32, on ? tc : vg_mix(0x0B0A10, tc, 0.22f));
    g_text(SONG.trk[t].name[0] ? SONG.trk[t].name : ENGINE_NAMES[SONG.trk[t].engine], x + w / 2, DT_Y + 9, VG_SMALL, on ? 0x0B0A10 : tc, 1); }
}

void vibe_on_stage(uint16_t *fb, int w, int h)
{
  draw_target(fb, w, h);
  uint64_t now = vibe_frames(); float s = shown ? (float)(now - shown_at) / 800.0f : 0; STEPS = s > 15 ? 15 : s; shown = 1; shown_at = now;
  viz_show = sview == SV_PICTURE; stage_tick(); viz_run();
  if (sview == SV_CANVAS) canvas(); else if (sview == SV_DRAW) drawview(); else vision(sview == SV_VISION);
  draw_target(0, VIBE_SCREEN_W, VIBE_SCREEN_H);
}
