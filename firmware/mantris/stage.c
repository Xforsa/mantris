/* MANTRIS - the stage (960 x 540): three views.
   CANVAS: eight lanes, each its track's sound drawn as it goes by, the steps on top, sparks where notes land; you play
           a lane by touching it (left to right: up the scale, top to bottom: loud to soft), drag to glide through notes.
   VISION: the picture, with a side panel: clips (click to launch), four macros (drag), the trick pads (hold).
   PICTURE: the picture alone.
   The title bar switches views; the wheel picks the picture, SHIFT + wheel the colours. MIT License. */
#include "mantris.h"
#include "synth.h"
#include "ui.h"
#include "viz.h"
#include "tables.h"
#include "drum.h"

#define SW 960
#define SH 540
static uint16_t STAGE[SW * SH];
static const uint32_t SCOL[NT] = { 0xFF2E88, 0xFFB020, 0xB8FF3C, 0x38E8FF, 0xA070FF, 0xFF6040, 0x40FFB0, 0xF0F0F0 };
enum { SV_CANVAS, SV_VISION, SV_DRAW, SV_PICTURE, SV_COUNT };
static const char *const SV_NAMES[SV_COUNT] = { "CANVAS", "VISION", "DRAW", "PICTURE" };
static int sview = SV_CANVAS;
static const char *const TRK_SHORT[16] = { "FRZ", "ALL", "DIVE", "STUT", "ALT", "UP", "TALK", "DOWN", "G1", "G2", "G3", "G4", "LP", "HP", "REV", "TAPE" };

static int streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
void stage_init(void) { vibe_stage(STAGE, SW, SH, 0x0B0A10, 0); }

/* ---- the lanes' history: each track's loudness, one column per frame ------------------------------------------------ */
#define HN 420
static float HIS[NT][HN]; static uint8_t HHIT[NT][HN]; static int hw;
static void history(void)
{
  for (int t = 0; t < NT; t++) { HIS[t][hw] = SIG.env[t]; HHIT[t][hw] = SIG.hit[t] > 0.95f; }
  hw = (hw + 1) % HN;
}

/* ---- sparks ---------------------------------------------------------------------------------------------------- */
#define NSP 300
typedef struct { float x, y, vx, vy, life; uint32_t c; } spark;
static spark SP[NSP]; static int spw;
static uint32_t sr = 0xC0FFEEu;
static float srnd(void) { sr ^= sr << 13; sr ^= sr >> 17; sr ^= sr << 5; return (float)(sr & 0xFFFF) / 65535.0f; }
static void burst(float x, float y, uint32_t c, int n, float pow)
{
  for (int i = 0; i < n; i++) { spark *s = &SP[spw]; spw = (spw + 1) % NSP; float a = srnd(); s->x = x; s->y = y;
    s->vx = vd_sin(a + 0.25f) * pow * (0.3f + srnd()); s->vy = vd_sin(a) * pow * (0.3f + srnd()); s->life = 1; s->c = c; }
}
static void sparks(void)
{
  for (int i = 0; i < NSP; i++) { spark *s = &SP[i]; if (s->life <= 0) continue;
    s->x += s->vx; s->y += s->vy; s->vx *= 0.95f; s->vy *= 0.95f; s->life -= 0.025f;
    float r = 1.0f + s->life * 2.5f; vg_circle(s->x, s->y, r, vg_mix(0x0B0A10, s->c, s->life)); }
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
static void panel_touch(int x, int y, int down)
{
  if (down == 0) {
    if (t_trick >= 0) ui_trick(t_trick, 0);
    t_trick = -1; t_mac = -1; return;
  }
  if (down == 2) {                                   /* a drag: the macro under the finger */
    if (t_mac >= 0) { float d = (t_my - (float)y) / 150.0f; t_my = (float)y;
      track_t *tr = &SONG.trk[UI.track]; float v = clampf(tr->p[SL_MAC0 + t_mac] + d, 0, 1);
      tr->p[SL_MAC0 + t_mac] = v; vibe_param_set(P_MAC0 + UI.track * 4 + t_mac, v); viz_touch(VT_OTHER, v, d * 20.0f); }
    return;
  }
  if (y >= 80 && y < 80 + 4 * 26 && x >= PX + 8) {   /* clips: 8 columns x 4 rows (scenes 1-4) */
    int t = (x - PX - 8) / 36, c = (y - 80) / 26; if (t < NT && c < NCLIP) {
      if (t == NT - 1 && x > PX + 8 + 36 * 8) return;
      REQ.clip_req[t] = ((REQ.clip_req[t] >> 8) + 1) << 8 | (uint32_t)(c + 1); ui_track(t); }
    return;
  }
  if (y >= 210 && y < 290) { int m = (x - PX - 8) / 76; if (m >= 0 && m < 4) { t_mac = m; t_my = (float)y; } return; }
  if (y >= 372 && y < 372 + 4 * 34) { int c = (x - PX - 8) / 74, r = (y - 372) / 34; if (c >= 0 && c < 4) { t_trick = r * 4 + c; ui_trick(t_trick, 1); } return; }
}
/* DRAW: the wave table (32 points) on the left, the two LFO shapes (16 points) of the track on the right */
#define DW_X 16
#define DW_Y 70
#define DW_W 560
#define DW_H 230
#define DC_Y 400
#define DC_H 100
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
static void draw_point(int panel, int x, int y)
{
  if (panel == 3) {                                  /* the curve over the 16 steps of the page: a lock on each step that plays */
    int i = clampi((x - DW_X) * 16 / DW_W, 0, 15), st = UI.step_page * 16 + i; float v = clampf(1.0f - (float)(y - DC_Y) / (float)DC_H, 0, 1);
    if (S_VEL(SONG.clip[UI.track][UI.sel_clip].st[UI.row][st])) { const char *nm; lock_set(UI.track, UI.sel_clip, UI.row, st, curve_slot(&nm), v); }
    UI.dirty = 1; return;
  }
  if (panel == 0) {
    int i = (x - DW_X) * 32 / DW_W; i = clampi(i, 0, 31); float v = clampf(1.0f - (float)(y - DW_Y) / (float)DW_H * 2.0f, -1, 1);
    SONG_WAVE[i] = (uint8_t)clampi((int)((v + 1.0f) * 127.5f), 1, 255); WAVE_DIRTY = 1;
    /* a drawn wave is only heard on the DRAWN table: the track takes it */
    track_t *tr = &SONG.trk[UI.track]; if (tr->engine != E_DRUM && tr->engine != E_OBJ) tr->p[SL_A_TAB] = choice_v(T_DRAWN, NTAB);
  } else {
    int k = panel - 1, y0 = DW_Y + k * (DL_H + 40);
    int i = clampi((x - DL_X) * 16 / DL_W, 0, 15); float v = clampf(1.0f - (float)(y - y0) / (float)DL_H, 0, 1);
    track_t *tr = &SONG.trk[UI.track]; tr->lfo_draw[k][i] = v;
    if (tr->engine != E_DRUM && tr->engine != E_OBJ) tr->p[k ? SL_L2SHAPE : SL_L1SHAPE] = 1.0f;   /* DRAWN is the last shape */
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
  if (down == 1) { dr_panel = draw_panel_at(x, y); dr_lx = x; dr_ly = (float)y; }
  if (dr_panel < 0) return;
  int a = dr_lx < x ? dr_lx : x, b = dr_lx < x ? x : dr_lx;           /* a fast stroke leaves no gaps */
  for (int xx = a; xx <= b; xx += 4) { float f = b > a ? (float)(xx - dr_lx) / (float)(x - dr_lx) : 1; draw_point(dr_panel, xx, (int)(dr_ly + ((float)y - dr_ly) * f)); }
  draw_point(dr_panel, x, y);
  dr_lx = x; dr_ly = (float)y;
}

void stage_event(const vibe_event *e)
{
  if (e->midi[0] != 0) return;                       /* one finger is enough */
  int x = VIBE_STAGE_X(e), y = VIBE_STAGE_Y(e);
  if (e->id == VIBE_STAGE_WHEEL) {
    if (e->midi[1] & VIBE_STAGE_MOD_SHIFT) viz_pal = (viz_pal + (e->value > 0 ? 1 : NPAL - 1)) % NPAL;
    else if (sview == SV_PICTURE) show_wheel(e->value);
    else { viz_auto = 0; viz_mode = (viz_mode + (e->value > 0 ? 1 : NVIZ - 1)) % NVIZ; }
    return;
  }
  int down = e->id == VIBE_STAGE_DOWN ? 1 : e->id == VIBE_STAGE_MOVE ? 2 : e->id == VIBE_STAGE_UP ? 0 : -1;
  if (down < 0) return;
  if (down == 1 && y < 46) { sview = (sview + 1) % SV_COUNT; return; }
  t_down = down != 0;
  if (sview == SV_CANVAS) lane_touch(x, y, down);
  else if (sview == SV_VISION && (x >= PX || down != 1)) panel_touch(x, y, down);
  else if (sview == SV_DRAW) draw_touch(x, y, down);
  else if (sview == SV_PICTURE && down == 1) show_click();
}

/* ---- drawing ------------------------------------------------------------------------------------------------------ */
static void title(void)
{
  char b[48], n[12];
  cat_draw(30, 24, 17, 1);
  vg_text("MANTRIS", 58, 8, VG_BIG, 0xFF2E88, 0);
  { int mx = cat_mantis_x(); if (mx > 0) mantis_draw((float)mx * 2.0f, 42.0f, 1.3f, VZ.beat16); }
  b[0] = 0; { const char *s = "SCENE "; int i = 0; while (s[i]) { b[i] = s[i]; i++; } b[i] = 0; }
  { char *d = b; while (*d) d++; const char *s = vg_itoa(VZ.scene + 1, n); while (*s) *d++ = *s++; *d = 0; }
  vg_text(b, 190, 14, VG_MED, 0xC8C0D8, 0);
  if (sview == SV_PICTURE) { char sb[64]; show_title(sb, 64); vg_text(sb, 300, 14, VG_MED, 0x8A80A0, 0); }
  else { vg_text(SV_NAMES[sview], 340, 14, VG_MED, 0x6A6080, 0); vg_text(VIZ_NAMES[viz_mode], 460, 14, VG_MED, 0x6A6080, 0); }
  { char *d = b; const char *s = KEY_NAMES[SONG.key % 12]; while (*s) *d++ = *s++; *d++ = ' '; s = SCALE_NAMES[SONG.scale % NSCALE]; while (*s) *d++ = *s++; *d = 0; }
  vg_text(b, 760, 14, VG_MED, 0xA098B0, 2);
  vg_text(vg_itoa((int)(SONG.bpm + 0.5f), n), 944, 6, VG_BIG, 0x38E8FF, 2);
  if (VZ.build_on) { vg_rect(0, 44, (int)(960 * VZ.build), 3, 0xB8FF3C); }
}

static void canvas(void)
{
  viz_blit(STAGE, SW, 0, 0, SW, SH, 0.22f, 0x0B0A10);
  title();
  int px = SW - 16;                                    /* the newest column is at the right, the past scrolls left */
  for (int t = 0; t < NT; t++) {
    int y0 = LANE_Y0 + t * LANE_H, cy = y0 + LANE_H / 2; uint32_t c = SCOL[t]; track_t *tr = &SONG.trk[t];
    int muted = tr->mute != 0;
    vg_rect(8, y0 + 2, 80, LANE_H - 4, vg_mix(0x0B0A10, c, t == UI.track ? 0.55f : 0.25f));
    vg_text(tr->name[0] ? tr->name : ENGINE_NAMES[tr->engine], 14, y0 + 6, VG_BOLD, muted ? 0x605870 : c, 0);
    if (tr->name[0] && !streq(tr->name, ENGINE_NAMES[tr->engine])) vg_text(ENGINE_NAMES[tr->engine], 14, y0 + 26, VG_SMALL, vg_mix(c, 0x0B0A10, 0.4f), 0);
    else { char n[4]; vg_text(vg_itoa(t + 1, n), 14, y0 + 26, VG_SMALL, vg_mix(c, 0x0B0A10, 0.4f), 0); }
    vg_rect_a(LANE_X0, y0 + 2, SW - LANE_X0 - 8, LANE_H - 4, 0x14121C, 0.55f);
    /* the sound so far: a mirrored band, its thickness the loudness, a drum's hits as spikes */
    int drum = tr->engine == E_DRUM;
    for (int i = 0; i < HN; i++) {
      int k = (hw - 1 - i + HN) % HN; float x = (float)(px - i * 2); if (x < LANE_X0 + 2) break;
      float v = HIS[t][k], h = v * (LANE_H * 0.45f);
      float fade = 1.0f - (float)i / (float)HN * 0.75f;
      uint32_t col = vg_mix(0x0B0A10, c, (muted ? 0.25f : 0.85f) * fade);
      if (drum) { if (HHIT[t][k]) vg_line(x, (float)cy - LANE_H * 0.42f, x, (float)cy + LANE_H * 0.42f, 2, col); else if (h > 1) vg_rect((int)x, cy - (int)h / 3, 2, (int)h * 2 / 3 + 1, vg_mix(0x0B0A10, c, 0.4f * fade)); }
      else if (h > 0.5f) vg_rect((int)x, cy - (int)h, 2, (int)h * 2 + 1, col);
      if (HHIT[t][k] && !drum) vg_circle(x, (float)cy - h - 3, 2, 0xFFFFFF);
    }
    /* the playing clip's steps of the first rows as marks over the lane, the playhead on them */
    int ci = VZ.cur_clip[t];
    if (ci >= 0) {
      clip_t *cl = &SONG.clip[t][ci]; int len = R_LEN(cl->row[0]); if (len > 64) len = 64;
      float w = (float)(SW - LANE_X0 - 24) / (float)len;
      for (int s = 0; s < len; s++) { int on = 0; for (int r = 0; r < NROW; r++) if (S_VEL(cl->st[r][s])) { on = 1; break; }
        if (on) vg_rect(LANE_X0 + 6 + (int)((float)s * w), y0 + 4, (int)w - 2 > 2 ? (int)w - 2 : 2, 3, vg_mix(0x0B0A10, c, VZ.row_pos[t][0] == s ? 1.0f : 0.5f)); }
      int pp = VZ.row_pos[t][0]; if (pp >= 0 && pp < len) vg_rect(LANE_X0 + 6 + (int)((float)pp * w), y0 + 2, 2, LANE_H - 4, 0xFFFFFF);
    }
    if (SIG.hit[t] > 0.95f) burst((float)px, (float)cy, c, drum ? 6 : 12, drum ? 3.0f : 5.0f);
    if (t_track == t && t_note >= 0) vg_frame(LANE_X0, y0 + 2, SW - LANE_X0 - 8, LANE_H - 4, 2, c);
  }
  sparks();
  /* below: what is held, the level */
  int y = LANE_Y0 + NT * LANE_H + 6;
  uint32_t tr_ = REQ.trick; char b[64]; b[0] = 0; int bi = 0;
  for (int k = 0; k < TR_COUNT; k++) if (tr_ >> k & 1) { const char *s = TRK_SHORT[k]; while (*s && bi < 60) b[bi++] = *s++; b[bi++] = ' '; }
  b[bi] = 0;
  vg_text(bi ? b : "TOUCH A LANE TO PLAY IT", 16, y, VG_MED, bi ? 0xB8FF3C : 0x4A4058, 0);
  vg_rect(700, y + 6, 240, 8, 0x1E1A28); vg_rect(700, y + 6, (int)(240 * clampf(SIG.level * 1.4f, 0, 1)), 8, SIG.level > 0.7f ? 0xFF6040 : 0x40FFB0);
}

static void arc(float cx, float cy, float r, float v, uint32_t c)
{
  for (int i = 0; i < 40; i++) { float a0 = 0.625f - (float)i / 40.0f * 0.75f, a1 = 0.625f - (float)(i + 1) / 40.0f * 0.75f;
    uint32_t col = (float)i / 40.0f < v ? c : 0x2A2436;
    vg_line(cx + vd_sin(a0 + 0.25f) * r, cy - vd_sin(a0) * r, cx + vd_sin(a1 + 0.25f) * r, cy - vd_sin(a1) * r, 5, col); }
  float a = 0.625f - v * 0.75f; vg_circle(cx + vd_sin(a + 0.25f) * r, cy - vd_sin(a) * r, 5, 0xFFFFFF);
}
static void vision(int panel)
{
  if (!panel) { show_draw(STAGE, SW, SH); vg_rect_a(0, 0, SW, 46, 0x000000, 0.45f); title(); return; }
  viz_blit(STAGE, SW, 0, 0, PX, SH - 40, 1.0f, 0x000000);
  vg_rect(PX, 0, SW - PX, SH, 0x0E0C14); vg_rect(PX, 0, 1, SH, 0x2A2436);
  vg_rect(0, SH - 40, PX, 40, 0x0B0A10);
  cat_draw(30, 24, 17, 1);
  vg_text("MANTRIS", 58, 8, VG_BIG, 0xFF2E88, 0);
  { int nb = bar16(), w = 288 / nb; for (int i = 0; i < nb; i++) vg_rect(190 + i * w, 20, w - 5, 4, i == VZ.beat16 ? 0xFFFFFF : 0x4A4060); }
  char n[12];
  vg_text("SCENE", PX + 12, 12, VG_MED, 0xC8C0D8, 0); vg_text(vg_itoa(VZ.scene + 1, n), PX + 92, 12, VG_MED, 0xC8C0D8, 0);
  vg_text(vg_itoa((int)(SONG.bpm + 0.5f), n), SW - 14, 6, VG_BIG, 0x38E8FF, 2);
  vg_text("CLIPS", PX + 12, 58, VG_SMALL, 0x6A6080, 0);
  for (int t = 0; t < NT; t++) for (int c = 0; c < 4; c++) {
    int x = PX + 10 + t * 36, y = 80 + c * 26; clip_t *cl = &SONG.clip[t][c]; int pl = VZ.cur_clip[t] == c;
    vg_rect(x, y, 32, 22, cl->used ? vg_mix(0x1E1A28, SCOL[t], pl ? 1.0f : 0.35f) : 0x16131E);
    if (pl && cl->used) vg_tri((float)x + 11, (float)y + 5, (float)x + 11, (float)y + 17, (float)x + 22, (float)y + 11, 0x0B0A10);
  }
  for (int t = 0; t < NT; t++) { char s[3] = { 0 }; const char *nm = SONG.trk[t].name[0] ? SONG.trk[t].name : ENGINE_NAMES[SONG.trk[t].engine]; s[0] = nm[0]; s[1] = nm[1];
    vg_text(s, PX + 26 + t * 36, 186, VG_SMALL, SCOL[t], 1); }
  vg_text("MACROS", PX + 12, 204, VG_SMALL, 0x6A6080, 0);
  static const uint32_t MC[4] = { 0xFF2E88, 0x38E8FF, 0xB8FF3C, 0xFFB020 };
  static const char *const MN[4] = { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4" };
  for (int m = 0; m < 4; m++) { float cx = (float)(PX + 46 + m * 76); arc(cx, 254, 26, SONG.trk[UI.track].p[SL_MAC0 + m], MC[m]); vg_text(MN[m], (int)cx, 288, VG_SMALL, MC[m], 1); }
  /* what is happening, big */
  vg_rect(PX + 10, 312, SW - PX - 20, 46, 0x163A44);
  char b[48]; int bi = 0; uint32_t tr_ = REQ.trick;
  for (int k = 0; k < TR_COUNT && bi < 30; k++) if (tr_ >> k & 1) { const char *s = TRK_SHORT[k]; while (*s) b[bi++] = *s++; b[bi++] = ' '; }
  if (!bi) { const char *s = VZ.build_on ? "BUILD" : VZ.playing ? VIZ_NAMES[viz_mode] : "STOPPED"; while (*s) b[bi++] = *s++; }
  b[bi] = 0; vg_text(b, PX + 22, 320, VG_BIG, 0xE8E0F0, 0);
  vg_text("PADS", PX + 12, 362, VG_SMALL, 0x6A6080, 0);
  static const uint32_t PC[4] = { 0x38E8FF, 0xFF2E88, 0xB8FF3C, 0xFFB020 };
  for (int k = 0; k < 16; k++) { int x = PX + 10 + (k % 4) * 74, y = 376 + (k / 4) * 34; int on = (tr_ >> k & 1) != 0; uint32_t c = PC[k / 4];
    vg_rect(x, y, 68, 28, on ? c : vg_mix(0x0E0C14, c, 0.18f)); vg_frame(x, y, 68, 28, 1, vg_mix(0x0E0C14, c, 0.6f));
    vg_text(TRK_SHORT[k], x + 34, y + 6, VG_BOLD, on ? 0x0B0A10 : c, 1); }
  for (int t = 0; t < NT; t++) { int x = 12 + t * 78; vg_text(SONG.trk[t].name[0] ? SONG.trk[t].name : ENGINE_NAMES[SONG.trk[t].engine], x, SH - 34, VG_SMALL, SCOL[t], 0);
    vg_rect(x, SH - 14, 66, 4, 0x2A2436); vg_rect(x, SH - 14, (int)(66 * SIG.env[t]), 4, SCOL[t]); }
}

static void drawview(void)
{
  viz_blit(STAGE, SW, 0, 0, SW, SH, 0.18f, 0x0B0A10);
  title();
  track_t *tr = &SONG.trk[UI.track]; uint32_t c = SCOL[UI.track];
  /* the wave */
  vg_rect_a(DW_X, DW_Y, DW_W, DW_H, 0x14121C, 0.8f); vg_frame(DW_X, DW_Y, DW_W, DW_H, 1, 0x3A3448);
  vg_rect(DW_X, DW_Y + DW_H / 2, DW_W, 1, 0x3A3448);
  vg_text("WAVE: DRAW IT, THE TRACK PLAYS IT (TABLE DRAWN)", DW_X, DW_Y - 22, VG_SMALL, 0xA098B0, 0);
  float px = 0, py = 0;
  for (int i = 0; i < 32; i++) { float v = SONG_WAVE[i] ? (float)SONG_WAVE[i] / 127.5f - 1.0f : vd_sin((float)i / 32.0f) * 0.8f + vd_sin((float)i * 3.0f / 32.0f) * 0.2f;
    float x = (float)DW_X + ((float)i + 0.5f) * DW_W / 32.0f, y = (float)DW_Y + (1.0f - v) * DW_H * 0.5f;
    vg_rect((int)x - DW_W / 64 + 2, v > 0 ? (int)y : DW_Y + DW_H / 2, DW_W / 32 - 4, (int)(v > 0 ? (float)(DW_Y + DW_H / 2) - y : y - (float)(DW_Y + DW_H / 2)) + 1, vg_mix(0x14121C, c, 0.35f));
    if (i) vg_line(px, py, x, y, 3, c); px = x; py = y; }
  /* what the table sounds like across its frames: the morph, small, under it */
  for (int f = 0; f < NF; f += 2) { float ox = (float)DW_X + (float)f * DW_W / (float)NF, w = (float)DW_W / (float)NF * 1.8f, lx = 0, ly = 0;
    for (int i = 0; i < 32; i++) { float v = WT[T_DRAWN][f][0][i * TL / 32]; float x = ox + (float)i * w / 32.0f, y = (float)(DW_Y + DW_H + 40) - v * 18.0f;
      if (i) vg_line(lx, ly, x, y, 1, vg_mix(0x0B0A10, c, 0.4f + 0.6f * (float)f / NF)); lx = x; ly = y; } }
  /* the curve over the steps: the last sound knob turned, one lock per playing step */
  {
    vg_rect_a(DW_X, DC_Y, DW_W, DC_H, 0x14121C, 0.8f); vg_frame(DW_X, DC_Y, DW_W, DC_H, 1, 0x3A3448);
    char h[64]; int hi = 0; const char *q = "CURVE OVER STEPS: "; while (*q) h[hi++] = *q++; const char *cn; int cs = curve_slot(&cn); q = cn; while (*q && hi < 60) h[hi++] = *q++; h[hi] = 0;
    vg_text(h, DW_X, DC_Y - 22, VG_SMALL, 0xA098B0, 0);
    const clip_t *cl = &SONG.clip[UI.track][UI.sel_clip]; int pos = VZ.cur_clip[UI.track] == UI.sel_clip ? VZ.row_pos[UI.track][UI.row] : -1;
    for (int i = 0; i < 16; i++) {
      int st = UI.step_page * 16 + i; float x = (float)DW_X + (float)i * DW_W / 16.0f, w = (float)DW_W / 16.0f;
      int on = S_VEL(cl->st[UI.row][st]) != 0; float v;
      int lk = lock_find(UI.track, UI.sel_clip, UI.row, st, cs, &v); if (!lk) v = tr->p[cs];
      uint32_t col = !on ? 0x1E1A28 : lk ? c : vg_mix(0x1E1A28, c, 0.35f); if (st == pos) col = vg_mix(col, 0xFFFFFF, 0.5f);
      vg_rect((int)x + 3, DC_Y + (int)((1.0f - v) * DC_H), (int)w - 6, (int)(v * DC_H), col);
    }
  }
  /* the LFOs */
  for (int k = 0; k < 2; k++) {
    int y0 = DW_Y + k * (DL_H + 40);
    vg_rect_a(DL_X, y0, DL_W, DL_H, 0x14121C, 0.8f); vg_frame(DL_X, y0, DL_W, DL_H, 1, 0x3A3448);
    vg_text(k ? "LFO 2 (SHAPE DRAWN)" : "LFO 1 (SHAPE DRAWN)", DL_X, y0 - 22, VG_SMALL, 0xA098B0, 0);
    float lx = 0, ly = 0;
    for (int i = 0; i <= 16; i++) { float v = tr->lfo_draw[k][i & 15]; float x = (float)DL_X + (float)i * DL_W / 16.0f, y = (float)y0 + (1.0f - v) * DL_H;
      if (i) vg_line(lx, ly, x, ly, 3, c), vg_line(x, ly, x, y, 1, vg_mix(0x14121C, c, 0.5f)); lx = x; ly = y; }
    float lv = LFOV[UI.track][k] * 0.5f + 0.5f; vg_circle((float)(DL_X + DL_W + 10), (float)y0 + (1.0f - lv) * DL_H, 6, 0xFFFFFF);
  }
  char b[40]; int bi = 0; const char *s1 = "TRACK "; while (*s1) b[bi++] = *s1++; { char n[4]; const char *s2 = vg_itoa(UI.track + 1, n); while (*s2) b[bi++] = *s2++; } b[bi++] = ' ';
  { const char *s3 = tr->name[0] ? tr->name : ENGINE_NAMES[tr->engine]; while (*s3 && bi < 38) b[bi++] = *s3++; } b[bi] = 0;
  vg_text(b, DL_X, SH - 40, VG_MED, c, 0);
}

void vibe_on_stage(uint16_t *fb, int w, int h)
{
  (void)fb;
  line_area(w, h);
  viz_run();
  history();
  if (sview == SV_CANVAS) canvas(); else if (sview == SV_DRAW) drawview(); else vision(sview == SV_VISION);
  line_area(VIBE_SCREEN_W, VIBE_SCREEN_H);
}
