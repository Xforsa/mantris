/* MANTRIS - default sounds, presets, kits and the demo projects. Control flow only. MIT License. */
#include "mantris.h"
#include "synth.h"
#include "drum.h"
#include "xeng.h"
#include "samp.h"
#include "mind.h"
#include "tables.h"
#include "objects.h"
#include "seq.h"
#include "fx.h"

/* ---- default sounds ---------------------------------------------------------------------------------------------- */
static void synth_defaults(float *p)
{
  for (int i = 0; i < NP; i++) p[i] = 0;
  p[SL_A_TAB] = 0; p[SL_A_POS] = 0.66f; p[SL_A_LVL] = 0.8f; p[SL_A_OCT] = 0.5f;
  p[SL_B_TAB] = 0; p[SL_B_POS] = 0.66f; p[SL_B_LVL] = 0; p[SL_B_SEMI] = 0.5f; p[SL_B_FINE] = 0.5f;
  p[SL_UNI] = 0; p[SL_DETUNE] = 0.3f; p[SL_BLEND] = 0.5f; p[SL_SPREAD] = 0.6f; p[SL_GLIDE] = 0.2f;
  p[SL_FTYPE] = choice_v(1, NFTYPE); p[SL_CUT] = 0.7f; p[SL_RES] = 0.2f; p[SL_FENV] = 0.62f; p[SL_KEYTRK] = 0.3f;
  p[SL_A1] = 0.05f; p[SL_D1] = 0.55f; p[SL_S1] = 0.8f; p[SL_R1] = 0.45f;
  p[SL_A2] = 0.0f; p[SL_D2] = 0.5f; p[SL_S2] = 0.3f; p[SL_R2] = 0.45f;
  p[SL_L1RATE] = 0.4f; p[SL_L2RATE] = 0.25f; p[SL_L2SHAPE] = choice_v(1, NLFO);
  for (int k = 0; k < 8; k++) p[SL_MAMT0 + k] = 0.5f;
  /* the macros: TONE and DIRT go out by the matrix, to the cutoff (tone_way) and the drive. MOTION and SPACE are free:
     unsent, they are a wobble on the beat and the reverb, the same on every engine */
  p[SL_MSRC0 + 0] = choice_v(7, NMSRC); p[SL_MDST0 + 0] = choice_v(D_CUT, NMDST); p[SL_MAMT0 + 0] = 0.8f;
  p[SL_MSRC0 + 1] = choice_v(8, NMSRC); p[SL_MDST0 + 1] = choice_v(D_DRIVE, NMDST); p[SL_MAMT0 + 1] = 1.0f;
  p[SL_VELS] = 0.5f; p[SL_ACCENT] = 0.5f;
}

/* TONE is heard whichever way the sound is: a closed filter opens, an open one has nowhere to go but down */
static void tone_way(float *p, int pluck)
{
  if (choice(p[SL_MSRC0], NMSRC) != 7 || choice(p[SL_MDST0], NMDST) != D_CUT) return;
  int ft = choice(p[SL_FTYPE], NFTYPE);
  if (pluck && (ft == 7 || ft == 8)) { p[SL_MDST0] = choice_v(D_SLOT0 + PL_BRIGHT, NMDST); p[SL_MAMT0] = p[PL_BRIGHT] > 0.5f ? 0.1f : 0.9f; return; }   /* a comb only rings: the string itself */
  float c = p[SL_CUT], a = c < 0.6f ? 0.6f : -(c - 0.4f < 0.3f ? 0.3f : c - 0.4f);
  p[SL_MAMT0] = 0.5f + a * 0.5f;
}

/* a song or a sound from before 0.22: a macro still at zero and never turned by a clip gets what the same macro of a new
   sound does. One in use stays as it was, so the song sounds as it did */
void macros_renew(track_t *tr, const clip_t *cl)
{
  if (tr->engine == E_DRUM || tr->engine == E_OBJ) return;
  static const float OLD[4] = { 0.8f, 0.95f, 0.85f, 0.8f }; float *p = tr->p;
  for (int m = 0; m < 4; m++) {
    int used = p[SL_MAC0 + m] > 0.001f, de = choice(p[SL_MDST0 + m], NMDST);
    for (int c = 0; cl && c < NCLIP; c++) for (int k = 0; k < 2; k++) if (cl[c].aut_slot[k] == (uint32_t)(SL_MAC0 + m + 1)) used = 1;
    if (used || choice(p[SL_MSRC0 + m], NMSRC) != 7 + m || vd_absf(p[SL_MAMT0 + m] - OLD[m]) > 0.004f) continue;
    if (m == 0) tone_way(p, tr->engine == E_PLUCK);
    else if (m == 1 && de == D_DRIVE) p[SL_MAMT0 + 1] = 1.0f;
    else if (m == 2 || (m == 3 && de == D_RES)) { p[SL_MSRC0 + m] = 0; p[SL_MDST0 + m] = 0; p[SL_MAMT0 + m] = 0.5f; }
  }
}

static void drum_voice(float *p, int r, int type, int model, float tune, float dec, float col, float snap, float lvl, float pan)
{
  float *q = p + r * DSLOTS; static const float MV[NDMODEL] = { 0, 0.5f, 1.0f, 0.25f, 0.75f };       /* model: 0-2 the first three, 3 and 4 the later ones */
  q[DK_TYPE] = choice_v(type, NDTYPE); q[DK_MODEL] = MV[model]; q[DK_TUNE] = tune; q[DK_DECAY] = dec;
  q[DK_COLOR] = col; q[DK_SNAP] = snap; q[DK_LEVEL] = lvl; q[DK_PAN] = pan;
}
static void kit_default(float *p)
{
  for (int i = 0; i < NP; i++) p[i] = 0;
  drum_voice(p, 0, DT_KICK, 0, 0.5f, 0.45f, 0.35f, 0.55f, 0.9f, 0.5f);
  drum_voice(p, 1, DT_SNARE, 0, 0.5f, 0.4f, 0.5f, 0.5f, 0.6f, 0.5f);
  drum_voice(p, 2, DT_HAT, 0, 0.5f, 0.35f, 0.45f, 0.5f, 0.45f, 0.42f);
  drum_voice(p, 3, DT_HAT, 1, 0.5f, 0.45f, 0.45f, 0.5f, 0.4f, 0.58f);
  drum_voice(p, 4, DT_CLAP, 0, 0.5f, 0.4f, 0.4f, 0.5f, 0.55f, 0.5f);
  drum_voice(p, 5, DT_TOM, 0, 0.45f, 0.4f, 0.3f, 0.5f, 0.6f, 0.35f);
  drum_voice(p, 6, DT_PERC, 1, 0.5f, 0.3f, 0.5f, 0.5f, 0.45f, 0.65f);
  drum_voice(p, 7, DT_FX, 0, 0.5f, 0.35f, 0.5f, 0.5f, 0.4f, 0.5f);
}

/* the engine's default sound into p (side: the texture an engine needs too) */
static void defaults_into(int t, int e, float *p, int side)
{
  if (e == E_DRUM) { kit_default(p); return; }
  synth_defaults(p);
  switch (e) {
  case E_BASS:
    p[SL_A_POS] = 0; p[SL_FTYPE] = choice_v(6, NFTYPE); p[SL_CUT] = 0.33f; p[SL_RES] = 0.5f; p[SL_FENV] = 0.82f;
    p[SL_A1] = 0; p[SL_D1] = 0.5f; p[SL_S1] = 0.7f; p[SL_R1] = 0.18f; p[SL_D2] = 0.36f; p[SL_S2] = 0; p[SL_R2] = 0.2f;
    p[SL_VMODE] = 1.0f; p[SL_GLIDE] = 0.18f; p[SL_SUB] = 0.25f; p[SL_ACCENT] = 0.7f; p[SL_KEYTRK] = 0.2f; break;
  case E_WAVE:
    p[SL_A_TAB] = choice_v(12, NTAB); p[SL_A_POS] = 0.3f; p[SL_B_TAB] = choice_v(3, NTAB); p[SL_B_LVL] = 0.35f; p[SL_B_SEMI] = choice_v(31, 49);
    p[SL_UNI] = choice_v(2, 7); p[SL_DETUNE] = 0.35f; p[SL_FTYPE] = choice_v(0, NFTYPE); p[SL_CUT] = 0.66f; break;
  case E_SAW7:
    p[SL_A_POS] = 0; p[SL_B_POS] = 0; p[SL_UNI] = 1.0f; p[SL_DETUNE] = 0.45f; p[SL_BLEND] = 0.7f; p[SL_SPREAD] = 0.9f; p[SL_CUT] = 0.72f;
    p[SL_A1] = 0.25f; p[SL_R1] = 0.55f; break;
  case E_FM4:
    p[SL_EA] = 0; p[SL_EB] = 0.2f; p[FM_R1] = 1.0f / 15; p[FM_R2] = 3.0f / 15; p[FM_R3] = 1.0f / 15; p[FM_R4] = 5.0f / 15;
    p[FM_L1] = 0.8f; p[FM_L2] = 0.5f; p[FM_L3] = 0.3f; p[FM_L4] = 0.25f; p[FM_D1] = 0.3f; p[FM_D2] = 0.3f; p[FM_D3] = 0.3f; p[FM_D4] = 0.3f;
    p[SL_FTYPE] = choice_v(0, NFTYPE); p[SL_CUT] = 0.92f; p[SL_RES] = 0.1f; p[SL_FENV] = 0.5f; break;
  case E_VOICE:
    p[V_VOWA] = 0; p[V_VOWB] = 0.75f; p[V_MORPH] = 0.2f; p[V_SHIFT] = 0.4f; p[V_BREATH] = 0.15f; p[V_VIBD] = 0.3f; p[V_VIBR] = 0.5f;
    p[V_TALK] = 0.6f; p[V_SIZE] = 0.3f; p[SL_FTYPE] = choice_v(0, NFTYPE); p[SL_CUT] = 0.85f; p[SL_FENV] = 0.5f;
    p[SL_A1] = 0.25f; p[SL_D1] = 0.5f; p[SL_S1] = 0.6f; p[SL_R1] = 0.4f; p[SL_D2] = 0.45f; p[SL_S2] = 0; break;
  case E_PLUCK:
    p[PL_MODE] = 0; p[PL_BRIGHT] = 0.6f; p[PL_DECAY] = 0.45f; p[PL_POS] = 0.3f; p[PL_EXC] = 0.3f; p[PL_DAMP] = 0;
    p[SL_FTYPE] = choice_v(0, NFTYPE); p[SL_CUT] = 0.9f; p[SL_FENV] = 0.5f; p[SL_S1] = 0.0f; p[SL_D1] = 0.8f; p[SL_R1] = 0.5f; break;
  case E_PAD:
    p[SL_A_POS] = 0.2f; p[SL_B_POS] = 0; p[PD_ENS] = 0.7f; p[PD_ENSR] = 0.3f; p[PD_PWM] = 0.4f; p[SL_B_LVL] = 0.4f; p[SL_B_SEMI] = choice_v(36, 49);
    p[SL_UNI] = choice_v(2, 7); p[SL_DETUNE] = 0.25f; p[SL_A1] = 0.6f; p[SL_D1] = 0.6f; p[SL_S1] = 0.8f; p[SL_R1] = 0.7f;
    p[SL_FTYPE] = choice_v(0, NFTYPE); p[SL_CUT] = 0.55f; p[SL_FENV] = 0.55f; break;
  case E_OBJ:
    for (int i = 0; i < NP; i++) p[i] = 0;
    p[O_MAT] = choice_v(0, NMAT); p[O_SIZE] = 0.5f; p[O_BOUNCE] = 0.6f; p[O_GRAVITY] = 0.35f; p[O_HEIGHT] = 0.6f;
    p[O_SCATTER] = 0.4f; p[O_COUNT] = 0; p[O_DECAY] = 0.4f; p[O_BRIGHT] = 0.6f; p[O_SPREAD] = 0.7f; p[O_TILT] = 0.5f; p[O_SYNC] = choice_v(2, 5);
    p[SL_LEVEL] = 0.45f; break;
  case E_SWARM: case E_ORBIT: case E_RAIN: case E_INSECT: case E_BOW: case E_BLOW: case E_CHAOS: case E_BYTE:
    xeng_defaults(e, p);
    p[SL_FTYPE] = choice_v(0, NFTYPE); p[SL_CUT] = 0.92f; p[SL_RES] = 0.1f; p[SL_FENV] = 0.5f; p[SL_KEYTRK] = 0;
    p[SL_A1] = 0.1f; p[SL_D1] = 0.5f; p[SL_S1] = 1.0f; p[SL_R1] = 0.5f;
    if (e == E_ORBIT || e == E_RAIN) p[SL_R1] = 0.7f;
    if (e == E_BOW || e == E_BLOW) { p[SL_A1] = 0.2f; p[SL_R1] = 0.45f; }
    break;
  case E_KEYS: case E_ORGAN: case E_STRINGS: case E_CHIP: case E_METAL: case E_CHOP: case E_CANVAS: case E_COMPASS:
    xeng2_defaults(e, p);
    p[SL_FTYPE] = choice_v(0, NFTYPE); p[SL_CUT] = 1.0f; p[SL_RES] = 0.05f; p[SL_FENV] = 0.5f; p[SL_KEYTRK] = 0;
    p[SL_A1] = 0.0f; p[SL_D1] = 0.5f; p[SL_S1] = 1.0f; p[SL_R1] = 0.3f;
    if (e == E_STRINGS) { p[SL_A1] = 0.35f; p[SL_R1] = 0.55f; }
    if (e == E_METAL) p[SL_R1] = 0.75f;
    if (e == E_KEYS) p[SL_R1] = 0.35f;
    if (e == E_COMPASS) { p[SL_A1] = 0.05f; p[SL_R1] = 0.45f; p[SL_CUT] = 0.85f; }
    if (e == E_ORGAN || e == E_CHIP) p[SL_R1] = 0.12f;
    if (e == E_CANVAS) { p[SL_A1] = 0.25f; p[SL_R1] = 0.6f; if (side) { canvas_texture(t, 0); } }
    if (e == E_CHOP) { p[SL_R1] = 0.08f; if (side) { chop_texture(t, 0, 0); } }
    break;
  case E_GRAIN:
    p[G_POS] = 0.3f; p[G_SPRAY] = 0.3f; p[G_SIZE] = 0.45f; p[G_DENS] = 0.4f; p[G_PRAND] = 0.1f; p[G_REV] = 0.2f; p[G_SPREAD] = 0.6f;
    p[G_SRC] = 0; p[G_SCAN] = 0.55f; p[G_EMIT] = choice_v(1, 4); p[SL_FTYPE] = choice_v(0, NFTYPE); p[SL_CUT] = 0.8f;
    p[SL_A1] = 0.4f; p[SL_R1] = 0.6f; p[SL_S1] = 0.9f;
    if (side) { grain_texture(t, 0); } break;
  }
  if (e != E_OBJ) tone_way(p, e == E_PLUCK);
}
int slice_of(int t, int note)
{
  const track_t *tr = &SONG.trk[t]; if (tr->engine != E_CHOP || choice(tr->p[XQ_MODE], 3) != 0) return -1;
  int ns = 4 << choice(tr->p[XQ_SLICES], 3); return ((note - 48) % ns + ns + choice(tr->p[XQ_SLICE], 16)) % ns;
}
void track_engine(int t, int e)
{
  track_t *tr = &SONG.trk[t];
  tr->engine = (uint32_t)e;
  defaults_into(t, e, tr->p, 1);
}
void engine_defaults(int t, int e, float *p) { defaults_into(t, e, p, 0); }

/* ---- presets: changes over the engine's default, as (slot, value 0..255) pairs ------------------------------------- */
typedef struct { const char *name; uint8_t engine; uint8_t n; uint8_t kv[40]; } preset_def;
#define V(x) ((uint8_t)((x) * 255.0f + 0.5f))
static const preset_def PRESETS[] = {
  /* BASS */
  { "ROLLER", E_BASS, 0, { 0 } },
  { "RUBBER", E_BASS, 4, { SL_A_POS, V(1), SL_CUT, V(0.25f), SL_RES, V(0.3f), SL_SUB, V(0.6f) } },
  { "SQUELCH", E_BASS, 5, { SL_CUT, V(0.3f), SL_RES, V(0.82f), SL_FENV, V(0.95f), SL_D2, V(0.42f), SL_ACCENT, V(1) } },
  { "DEEP SUB", E_BASS, 5, { SL_A_LVL, V(0.2f), SL_SUB, V(1), SL_CUT, V(0.2f), SL_FENV, V(0.6f), SL_RES, V(0.1f) } },
  { "GROWLER", E_BASS, 6, { SL_B_LVL, V(0.6f), SL_B_FINE, V(0.62f), SL_DRIVE, V(0.6f), SL_CUT, V(0.4f), SL_RES, V(0.6f), SL_L1RATE, V(0.55f) } },
  { "PLASTIC", E_BASS, 5, { SL_A_POS, V(0.5f), SL_FTYPE, V(0.0f), SL_CUT, V(0.35f), SL_RES, V(0.6f), SL_D2, V(0.25f) } },
  /* WAVE */
  { "GLASS RAIN", E_WAVE, 7, { SL_A_TAB, V(8.0f / 28), SL_A_POS, V(0.4f), SL_CUT, V(0.85f), SL_B_LVL, V(0), SL_A1, V(0.1f), SL_D1, V(0.45f), SL_S1, V(0.2f) } },
  { "VOX TABLE", E_WAVE, 6, { SL_A_TAB, V(4.0f / 28), SL_A_POS, V(0.5f), SL_B_TAB, V(5.0f / 28), SL_B_LVL, V(0.5f), SL_UNI, V(3.0f / 6), SL_CUT, V(0.8f) } },
  { "SYNC LEAD", E_WAVE, 6, { SL_A_TAB, V(1.0f / 28), SL_A_WMODE, V(1.0f / 9), SL_A_WARP, V(0.5f), SL_B_LVL, V(0), SL_UNI, V(2.0f / 6), SL_GLIDE, V(0.3f) } },
  { "DIGI SPRAY", E_WAVE, 6, { SL_A_TAB, V(12.0f / 28), SL_A_WMODE, V(8.0f / 9), SL_A_WARP, V(0.4f), SL_L1SHAPE, V(5.0f / 7), SL_L1RATE, V(0.6f), SL_CUT, V(0.75f) } },
  { "FOLDED", E_WAVE, 5, { SL_A_TAB, V(14.0f / 28), SL_A_POS, V(0.5f), SL_B_LVL, V(0.2f), SL_FTYPE, V(1.0f / 10), SL_RES, V(0.4f) } },
  { "HOLLOW KEYS", E_WAVE, 6, { SL_A_TAB, V(16.0f / 28), SL_A_POS, V(0.3f), SL_B_LVL, V(0), SL_D1, V(0.5f), SL_S1, V(0.3f), SL_R1, V(0.5f) } },
  /* SAW7 */
  { "WALL", E_SAW7, 0, { 0 } },
  { "SHIMMER", E_SAW7, 5, { SL_B_LVL, V(0.4f), SL_B_SEMI, V(36.0f / 48), SL_CUT, V(0.85f), SL_A1, V(0.5f), SL_R1, V(0.7f) } },
  { "STAB", E_SAW7, 6, { SL_A1, V(0), SL_D1, V(0.45f), SL_S1, V(0), SL_R1, V(0.3f), SL_CUT, V(0.6f), SL_FENV, V(0.85f) } },
  { "HOOVER", E_SAW7, 6, { SL_A_POS, V(0.6f), SL_DETUNE, V(0.75f), SL_GLIDE, V(0.4f), SL_VMODE, V(1), SL_L1RATE, V(0.5f), SL_SUB, V(0.4f) } },
  /* FM4 */
  { "E PIANO", E_FM4, 0, { 0 } },
  { "BELL TREE", E_FM4, 6, { SL_EA, V(5.0f / 10), FM_R2, V(13.0f / 15), FM_R4, V(9.0f / 15), FM_D1, V(0.7f), SL_S1, V(0), SL_D1, V(0.75f) } },
  { "METAL BASS", E_FM4, 6, { SL_EA, V(0), FM_R2, V(1.0f / 15), FM_L2, V(0.8f), SL_EB, V(0.6f), SL_VMODE, V(1), SL_CUT, V(0.6f) } },
  { "FM PLUCK", E_FM4, 6, { FM_D2, V(0.15f), FM_D3, V(0.15f), FM_L2, V(0.9f), SL_S1, V(0), SL_D1, V(0.45f), SL_R1, V(0.3f) } },
  /* VOICE */
  { "CHANT", E_VOICE, 0, { 0 } },
  { "WHISPER", E_VOICE, 4, { V_BREATH, V(0.9f), V_TALK, V(0.2f), SL_CUT, V(0.7f), V_SIZE, V(0.6f) } },
  { "ROBOT TALK", E_VOICE, 5, { V_VIBD, V(0), V_TALK, V(1), V_VOWA, V(0.5f), V_VOWB, V(1), SL_D2, V(0.3f) } },
  { "DEEP OM", E_VOICE, 5, { V_VOWA, V(0.75f), V_VOWB, V(1), V_SHIFT, V(0.15f), SL_A1, V(0.5f), SL_R1, V(0.6f) } },
  /* PLUCK */
  { "STRING", E_PLUCK, 0, { 0 } },
  { "KALIMBA", E_PLUCK, 3, { PL_MODE, V(2.0f / 6), PL_DECAY, V(0.35f), PL_BRIGHT, V(0.5f) } },
  { "TEMPLE BELL", E_PLUCK, 4, { PL_MODE, V(3.0f / 6), PL_DECAY, V(0.8f), PL_BRIGHT, V(0.6f), SL_R1, V(0.7f) } },
  { "WOODEN", E_PLUCK, 4, { PL_MODE, V(4.0f / 6), PL_DECAY, V(0.4f), PL_EXC, V(0.6f), PL_BRIGHT, V(0.7f) } },
  { "GAMELAN", E_PLUCK, 3, { PL_MODE, V(6.0f / 6), PL_DECAY, V(0.6f), PL_POS, V(0.6f) } },
  /* PAD */
  { "STRINGS", E_PAD, 0, { 0 } },
  { "DARK CLOUD", E_PAD, 4, { SL_CUT, V(0.35f), PD_ENS, V(1), SL_A1, V(0.75f), SL_R1, V(0.8f) } },
  { "GLOW", E_PAD, 4, { SL_A_POS, V(0.8f), PD_PWM, V(0.8f), SL_CUT, V(0.6f), SL_L1RATE, V(0.2f) } },
  /* GRAIN */
  { "CHOIR DUST", E_GRAIN, 0, { 0 } },
  { "BELL CLOUD", E_GRAIN, 4, { G_SRC, V(1.0f / 3), G_SIZE, V(0.3f), G_DENS, V(0.6f), G_SPRAY, V(0.5f) } },
  { "WIND TUNNEL", E_GRAIN, 4, { G_SRC, V(2.0f / 3), G_SIZE, V(0.6f), G_DENS, V(0.5f), G_SCAN, V(0.7f) } },
  { "FROZEN", E_GRAIN, 4, { G_SCAN, V(0.5f), G_SPRAY, V(0.05f), G_SIZE, V(0.7f), G_DENS, V(0.8f) } },
  /* more of each engine */
  { "ACID LINE", E_BASS, 9, { SL_CUT, V(0.22f), SL_RES, V(0.88f), SL_FENV, V(1.0f), SL_D2, V(0.32f), SL_S2, V(0.0f), SL_ACCENT, V(1.0f), SL_FTYPE, V(6.0f / 10), SL_GLIDE, V(0.35f), SL_VMODE, V(2.0f / 2) } },
  { "REESE", E_BASS, 11, { SL_A_TAB, V(18.0f / 28), SL_B_LVL, V(0.8f), SL_B_TAB, V(18.0f / 28), SL_B_FINE, V(0.56f), SL_CUT, V(0.45f), SL_RES, V(0.3f), SL_DRIVE, V(0.4f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(2.0f / 28), SL_MAMT0 + 4, V(0.65f), SL_L1RATE, V(0.25f) } },
  { "FM THUMP", E_BASS, 8, { SL_A_TAB, V(11.0f / 28), SL_A_POS, V(0.6f), SL_FENV, V(0.8f), SL_D2, V(0.2f), SL_S2, V(0.0f), SL_CUT, V(0.3f), SL_D1, V(0.3f), SL_S1, V(0.5f) } },
  { "WOBBLE", E_BASS, 9, { SL_A_TAB, V(1.0f / 28), SL_CUT, V(0.45f), SL_RES, V(0.55f), SL_L1SYNC, V(7.0f / 11), SL_L1SHAPE, V(0.0f / 7), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(2.0f / 28), SL_MAMT0 + 4, V(0.85f), SL_DRIVE, V(0.5f) } },
  { "SUB PULSE", E_BASS, 7, { SL_A_TAB, V(2.0f / 28), SL_A_POS, V(0.2f), SL_SUB, V(0.9f), SL_CUT, V(0.25f), SL_RES, V(0.15f), SL_D1, V(0.35f), SL_S1, V(0.5f) } },
  { "DIRTY SAW", E_BASS, 7, { SL_A_TAB, V(0.0f / 28), SL_A_POS, V(0.0f), SL_DRIVE, V(0.85f), SL_CUT, V(0.5f), SL_RES, V(0.35f), SL_FENV, V(0.75f), SL_UNI, V(1.0f / 6) } },
  { "TALKING", E_BASS, 10, { SL_FTYPE, V(9.0f / 10), SL_CUT, V(0.33f), SL_RES, V(0.15f), SL_L1SYNC, V(6.0f / 11), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(2.0f / 28), SL_MAMT0 + 4, V(0.725f), SL_MSRC0 + 5, V(1.0f / 13), SL_MDST0 + 5, V(2.0f / 28), SL_MAMT0 + 5, V(0.7f) } },
  { "BOUNCER", E_BASS, 10, { SL_CUT, V(0.28f), SL_RES, V(0.7f), SL_FENV, V(0.9f), SL_D2, V(0.18f), SL_S2, V(0.0f), SL_A_POS, V(0.8f), SL_MSRC0 + 4, V(4.0f / 13), SL_MDST0 + 4, V(2.0f / 28), SL_MAMT0 + 4, V(0.7f), SL_ACCENT, V(0.9f) } },
  { "BRASS STAB", E_WAVE, 8, { SL_A_TAB, V(9.0f / 28), SL_A_POS, V(0.5f), SL_A1, V(0.08f), SL_D1, V(0.4f), SL_S1, V(0.4f), SL_FENV, V(0.8f), SL_CUT, V(0.45f), SL_UNI, V(2.0f / 6) } },
  { "ORGAN", E_WAVE, 10, { SL_A_TAB, V(6.0f / 28), SL_A_POS, V(0.6f), SL_A1, V(0.0f), SL_S1, V(1.0f), SL_R1, V(0.2f), SL_CUT, V(0.85f), SL_FENV, V(0.5f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(1.0f / 28), SL_MAMT0 + 4, V(0.76f) } },
  { "CHOIR TABLE", E_WAVE, 10, { SL_A_TAB, V(19.0f / 28), SL_A_POS, V(0.4f), SL_UNI, V(4.0f / 6), SL_DETUNE, V(0.4f), SL_A1, V(0.5f), SL_R1, V(0.7f), SL_L1RATE, V(0.2f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(10.0f / 28), SL_MAMT0 + 4, V(0.675f) } },
  { "SQUEAL LEAD", E_WAVE, 9, { SL_A_TAB, V(15.0f / 28), SL_A_POS, V(0.5f), SL_VMODE, V(2.0f / 2), SL_GLIDE, V(0.45f), SL_DRIVE, V(0.5f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(1.0f / 28), SL_MAMT0 + 4, V(0.765f), SL_L1RATE, V(0.55f) } },
  { "BELL GLASS", E_WAVE, 8, { SL_A_TAB, V(7.0f / 28), SL_A_POS, V(0.7f), SL_B_TAB, V(8.0f / 28), SL_B_LVL, V(0.5f), SL_B_SEMI, V(43.0f / 48), SL_D1, V(0.6f), SL_S1, V(0.0f), SL_R1, V(0.7f) } },
  { "SCANNER", E_WAVE, 8, { SL_A_TAB, V(12.0f / 28), SL_L1SYNC, V(4.0f / 11), SL_L1SHAPE, V(2.0f / 7), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(10.0f / 28), SL_MAMT0 + 4, V(0.95f), SL_CUT, V(0.7f), SL_RES, V(0.3f) } },
  { "METAL FOLD", E_WAVE, 7, { SL_A_TAB, V(20.0f / 28), SL_A_WMODE, V(5.0f / 9), SL_A_WARP, V(0.6f), SL_CUT, V(0.65f), SL_MSRC0 + 4, V(1.0f / 13), SL_MDST0 + 4, V(10.0f / 28), SL_MAMT0 + 4, V(0.85f) } },
  { "FM GROWL", E_WAVE, 9, { SL_A_TAB, V(10.0f / 28), SL_A_WMODE, V(6.0f / 9), SL_A_WARP, V(0.5f), SL_VMODE, V(1.0f / 2), SL_DRIVE, V(0.6f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(16.0f / 28), SL_MAMT0 + 4, V(0.8f), SL_L1SYNC, V(7.0f / 11) } },
  { "BIT CRUSH", E_WAVE, 6, { SL_A_TAB, V(13.0f / 28), SL_A_WMODE, V(8.0f / 9), SL_A_WARP, V(0.7f), SL_CUT, V(0.9f), SL_D1, V(0.3f), SL_S1, V(0.3f) } },
  { "HALO LEAD", E_WAVE, 8, { SL_A_TAB, V(16.0f / 28), SL_UNI, V(5.0f / 6), SL_DETUNE, V(0.25f), SL_B_LVL, V(0.4f), SL_B_SEMI, V(36.0f / 48), SL_A1, V(0.2f), SL_R1, V(0.6f), SL_CUT, V(0.75f) } },
  { "VOX METAL", E_WAVE, 8, { SL_A_TAB, V(25.0f / 28), SL_B_LVL, V(0), SL_UNI, V(3.0f / 6), SL_CUT, V(0.8f), SL_L1RATE, V(0.3f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(10.0f / 28), SL_MAMT0 + 4, V(0.9f) } },
  { "GLASS FOLD", E_WAVE, 8, { SL_A_TAB, V(26.0f / 28), SL_B_LVL, V(0), SL_D1, V(0.5f), SL_S1, V(0.3f), SL_R1, V(0.5f), SL_MSRC0 + 4, V(13.0f / 13), SL_MDST0 + 4, V(10.0f / 28), SL_MAMT0 + 4, V(0.9f) } },
  { "BRASS CHOIR", E_WAVE, 9, { SL_A_TAB, V(27.0f / 28), SL_A_POS, V(0.2f), SL_B_LVL, V(0), SL_UNI, V(4.0f / 6), SL_DETUNE, V(0.3f), SL_A1, V(0.4f), SL_R1, V(0.6f), SL_L1RATE, V(0.15f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(10.0f / 28), SL_MAMT0 + 4, V(0.85f) } },
  { "VOWEL SYNC", E_WAVE, 10, { SL_A_TAB, V(28.0f / 28), SL_A_POS, V(0.3f), SL_B_LVL, V(0), SL_A_W2, V(1.0f / 9), SL_A_W2A, V(0.4f), SL_VMODE, V(2.0f / 2), SL_GLIDE, V(0.35f), SL_DRIVE, V(0.4f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(10.0f / 28), SL_MAMT0 + 4, V(0.8f) } },
  { "SUPERSAW", E_SAW7, 4, { SL_DETUNE, V(0.55f), SL_CUT, V(0.8f), SL_A1, V(0.1f), SL_R1, V(0.5f) } },
  { "GATED", E_SAW7, 7, { SL_DETUNE, V(0.45f), SL_CUT, V(0.7f), SL_L1SYNC, V(8.0f / 11), SL_L1SHAPE, V(4.0f / 7), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(5.0f / 28), SL_MAMT0 + 4, V(0.95f) } },
  { "DARK WALL", E_SAW7, 6, { SL_DETUNE, V(0.35f), SL_CUT, V(0.35f), SL_RES, V(0.3f), SL_A1, V(0.6f), SL_R1, V(0.7f), SL_SUB, V(0.5f) } },
  { "RAVE PIANO", E_SAW7, 7, { SL_DETUNE, V(0.2f), SL_A1, V(0.0f), SL_D1, V(0.35f), SL_S1, V(0.1f), SL_FENV, V(0.75f), SL_D2, V(0.3f), SL_CUT, V(0.5f) } },
  { "OCTAVE STACK", E_SAW7, 4, { SL_B_LVL, V(0.6f), SL_B_SEMI, V(12.0f / 48), SL_DETUNE, V(0.4f), SL_CUT, V(0.7f) } },
  { "FIFTHS", E_SAW7, 5, { SL_B_LVL, V(0.55f), SL_B_SEMI, V(31.0f / 48), SL_DETUNE, V(0.3f), SL_CUT, V(0.65f), SL_RES, V(0.25f) } },
  { "SWEEP UP", E_SAW7, 8, { SL_DETUNE, V(0.5f), SL_CUT, V(0.5f), SL_RES, V(0.45f), SL_L1SYNC, V(2.0f / 11), SL_L1SHAPE, V(2.0f / 7), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(2.0f / 28), SL_MAMT0 + 4, V(0.68f) } },
  { "BRASSY", E_SAW7, 6, { SL_DETUNE, V(0.25f), SL_A1, V(0.12f), SL_FENV, V(0.85f), SL_D2, V(0.4f), SL_CUT, V(0.35f), SL_RES, V(0.2f) } },
  { "SCREAMER", E_SAW7, 6, { SL_DETUNE, V(0.7f), SL_DRIVE, V(0.8f), SL_VMODE, V(2.0f / 2), SL_GLIDE, V(0.5f), SL_CUT, V(0.65f), SL_RES, V(0.5f) } },
  { "SOFT STRINGS", E_SAW7, 8, { SL_DETUNE, V(0.3f), SL_CUT, V(0.45f), SL_A1, V(0.7f), SL_R1, V(0.75f), SL_L1RATE, V(0.15f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(2.0f / 28), SL_MAMT0 + 4, V(0.6f) } },
  { "DX BASS", E_FM4, 7, { SL_EA, V(0.0f / 10), FM_R2, V(1.0f / 15), FM_L2, V(0.7f), FM_D2, V(0.25f), SL_VMODE, V(1.0f / 2), SL_D1, V(0.4f), SL_S1, V(0.5f) } },
  { "GLASS KEYS", E_FM4, 7, { SL_EA, V(4.0f / 10), FM_R2, V(9.0f / 15), FM_L2, V(0.55f), FM_R4, V(5.0f / 15), FM_L4, V(0.4f), FM_D2, V(0.3f), SL_R1, V(0.6f) } },
  { "TUBULAR", E_FM4, 7, { SL_EA, V(6.0f / 10), FM_R2, V(7.0f / 15), FM_L2, V(0.6f), FM_D1, V(0.85f), SL_D1, V(0.85f), SL_S1, V(0.0f), SL_R1, V(0.8f) } },
  { "WOOD MALLET", E_FM4, 7, { SL_EA, V(0.0f / 10), FM_R2, V(4.0f / 15), FM_L2, V(0.5f), FM_D2, V(0.08f), SL_D1, V(0.3f), SL_S1, V(0.0f), SL_R1, V(0.3f) } },
  { "NOISE ZAP", E_FM4, 9, { SL_EA, V(0.0f / 10), SL_EB, V(0.9f), FM_L2, V(0.9f), FM_D2, V(0.12f), SL_D1, V(0.25f), SL_S1, V(0.0f), SL_MSRC0 + 4, V(1.0f / 13), SL_MDST0 + 4, V(1.0f / 28), SL_MAMT0 + 4, V(0.9f) } },
  { "ORGAN FM", E_FM4, 9, { SL_EA, V(7.0f / 10), FM_R1, V(1.0f / 15), FM_R2, V(3.0f / 15), FM_R3, V(5.0f / 15), FM_R4, V(7.0f / 15), FM_L2, V(0.5f), FM_L3, V(0.35f), FM_L4, V(0.25f), SL_S1, V(1.0f) } },
  { "BRASS FM", E_FM4, 9, { SL_EA, V(1.0f / 10), FM_R2, V(1.0f / 15), FM_L2, V(0.7f), SL_A1, V(0.12f), SL_EB, V(0.3f), SL_CUT, V(0.7f), SL_MSRC0 + 4, V(1.0f / 13), SL_MDST0 + 4, V(2.0f / 28), SL_MAMT0 + 4, V(0.8f) } },
  { "CRYSTAL", E_FM4, 8, { SL_EA, V(5.0f / 10), FM_R2, V(13.0f / 15), FM_R3, V(11.0f / 15), FM_L2, V(0.4f), FM_L3, V(0.3f), FM_D2, V(0.4f), SL_D1, V(0.7f), SL_S1, V(0.1f) } },
  { "GROWL FM", E_FM4, 9, { SL_EA, V(0.0f / 10), SL_EB, V(0.7f), FM_L2, V(0.8f), SL_VMODE, V(1.0f / 2), SL_L1SYNC, V(7.0f / 11), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(4.0f / 28), SL_MAMT0 + 4, V(0.8f), SL_DRIVE, V(0.5f) } },
  { "CLAV", E_FM4, 8, { SL_EA, V(3.0f / 10), FM_R2, V(2.0f / 15), FM_L2, V(0.6f), FM_D2, V(0.15f), SL_D1, V(0.35f), SL_S1, V(0.2f), SL_FTYPE, V(3.0f / 10), SL_CUT, V(0.25f) } },
  { "SOPRANO", E_VOICE, 6, { V_VOWA, V(0.0f), V_VOWB, V(0.5f), V_SHIFT, V(0.8f), V_VIBD, V(0.5f), V_VIBR, V(0.55f), SL_A1, V(0.3f) } },
  { "MONK", E_VOICE, 6, { V_VOWA, V(0.75f), V_VOWB, V(1.0f), V_SHIFT, V(0.05f), V_SIZE, V(0.9f), SL_A1, V(0.45f), SL_R1, V(0.7f) } },
  { "YEAH", E_VOICE, 6, { V_VOWA, V(0.25f), V_VOWB, V(0.0f), V_TALK, V(0.4f), SL_D1, V(0.4f), SL_S1, V(0.4f), V_MORPH, V(0.2f) } },
  { "WAH CHOIR", E_VOICE, 7, { V_VOWA, V(0.75f), V_VOWB, V(0.0f), SL_L1SYNC, V(6.0f / 11), V_BREATH, V(0.3f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(11.0f / 28), SL_MAMT0 + 4, V(0.95f) } },
  { "GHOST", E_VOICE, 6, { V_BREATH, V(1.0f), V_SIZE, V(0.8f), SL_A1, V(0.6f), SL_R1, V(0.8f), V_VIBD, V(0.3f), SL_CUT, V(0.55f) } },
  { "ALIEN", E_VOICE, 5, { V_SHIFT, V(1.0f), V_TALK, V(0.8f), V_VIBD, V(0.8f), V_VIBR, V(0.9f), SL_DRIVE, V(0.4f) } },
  { "BARITONE", E_VOICE, 6, { V_VOWA, V(0.5f), V_VOWB, V(0.75f), V_SHIFT, V(0.25f), V_VIBD, V(0.35f), SL_VMODE, V(2.0f / 2), SL_GLIDE, V(0.3f) } },
  { "SPEAKER", E_VOICE, 7, { V_TALK, V(1.0f), V_VOWA, V(0.0f), V_VOWB, V(0.5f), SL_FTYPE, V(2.0f / 10), SL_CUT, V(0.55f), SL_RES, V(0.3f), SL_DRIVE, V(0.5f) } },
  { "NYLON", E_PLUCK, 3, { PL_MODE, V(1.0f / 6), PL_DECAY, V(0.45f), PL_BRIGHT, V(0.4f) } },
  { "HARP", E_PLUCK, 5, { PL_MODE, V(0.0f / 6), PL_DECAY, V(0.7f), PL_BRIGHT, V(0.55f), PL_POS, V(0.2f), SL_R1, V(0.7f) } },
  { "MARIMBA", E_PLUCK, 4, { PL_MODE, V(2.0f / 6), PL_DECAY, V(0.4f), PL_BRIGHT, V(0.3f), PL_POS, V(0.5f) } },
  { "GLASS HARP", E_PLUCK, 4, { PL_MODE, V(5.0f / 6), PL_DECAY, V(0.7f), PL_BRIGHT, V(0.7f), PL_EXC, V(0.5f) } },
  { "STEEL DRUM", E_PLUCK, 4, { PL_MODE, V(6.0f / 6), PL_DECAY, V(0.45f), PL_BRIGHT, V(0.5f), PL_POS, V(0.35f) } },
  { "SITAR-ISH", E_PLUCK, 6, { PL_MODE, V(0.0f / 6), PL_DECAY, V(0.75f), PL_BRIGHT, V(0.95f), PL_POS, V(0.05f), SL_FTYPE, V(7.0f / 10), SL_CUT, V(0.6f) } },
  { "MUTED", E_PLUCK, 4, { PL_MODE, V(0.0f / 6), PL_DECAY, V(0.15f), PL_BRIGHT, V(0.25f), PL_DAMP, V(0.8f) } },
  { "MUSIC BOX", E_PLUCK, 4, { PL_MODE, V(2.0f / 6), PL_DECAY, V(0.6f), PL_BRIGHT, V(0.85f), PL_POS, V(0.15f) } },
  { "BOWED", E_PLUCK, 5, { PL_MODE, V(0.0f / 6), PL_EXC, V(1.0f), PL_DECAY, V(0.9f), SL_A1, V(0.4f), SL_R1, V(0.6f) } },
  { "WARM", E_PAD, 4, { SL_CUT, V(0.5f), PD_ENS, V(0.6f), SL_A1, V(0.55f), SL_R1, V(0.7f) } },
  { "AIR", E_PAD, 6, { SL_FTYPE, V(3.0f / 10), SL_CUT, V(0.35f), SL_NOISE, V(0.3f), PD_ENS, V(0.9f), SL_A1, V(0.8f), SL_R1, V(0.85f) } },
  { "SWEEPER", E_PAD, 7, { SL_CUT, V(0.3f), SL_RES, V(0.4f), SL_L1SYNC, V(2.0f / 11), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(2.0f / 28), SL_MAMT0 + 4, V(0.85f), SL_A1, V(0.6f) } },
  { "PWM DREAM", E_PAD, 5, { PD_PWM, V(1.0f), PD_ENS, V(0.5f), SL_A_POS, V(1.0f), SL_CUT, V(0.65f), SL_A1, V(0.5f) } },
  { "ANALOG BRASS", E_PAD, 5, { SL_A1, V(0.2f), SL_FENV, V(0.8f), SL_D2, V(0.45f), SL_CUT, V(0.35f), PD_ENS, V(0.3f) } },
  { "FROST", E_PAD, 6, { SL_A_POS, V(0.3f), PD_ENS, V(1.0f), PD_ENSR, V(0.7f), SL_CUT, V(0.75f), SL_A1, V(0.7f), SL_R1, V(0.9f) } },
  { "DRONE", E_PAD, 11, { SL_A1, V(0.3f), SL_R1, V(0.9f), SL_CUT, V(0.5f), SL_RES, V(0.5f), SL_L1RATE, V(0.08f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(2.0f / 28), SL_MAMT0 + 4, V(0.65f), SL_MSRC0 + 5, V(3.0f / 13), SL_MDST0 + 5, V(6.0f / 28), SL_MAMT0 + 5, V(0.9f) } },
  { "CHORDAL", E_PAD, 5, { SL_A1, V(0.15f), SL_D1, V(0.5f), SL_S1, V(0.6f), SL_CUT, V(0.55f), PD_ENS, V(0.7f) } },
  { "TAPE PAD", E_PAD, 8, { PD_ENS, V(0.8f), PD_ENSR, V(0.15f), SL_CUT, V(0.45f), SL_A1, V(0.5f), SL_NOISE, V(0.12f), SL_MSRC0 + 4, V(3.0f / 13), SL_MDST0 + 4, V(1.0f / 28), SL_MAMT0 + 4, V(0.76f) } },
  { "BREATHING", E_PAD, 9, { SL_A1, V(0.6f), SL_L1SYNC, V(4.0f / 11), SL_L1SHAPE, V(1.0f / 7), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(5.0f / 28), SL_MAMT0 + 4, V(0.75f), SL_MSRC0 + 5, V(2.0f / 13), SL_MDST0 + 5, V(2.0f / 28), SL_MAMT0 + 5, V(0.7f) } },
  { "GHOST PAD", E_PAD, 6, { SL_FTYPE, V(9.0f / 10), SL_CUT, V(0.5f), SL_RES, V(0.5f), PD_ENS, V(0.8f), SL_A1, V(0.7f), SL_R1, V(0.8f) } },
  { "STARDUST", E_GRAIN, 5, { G_SRC, V(1.0f / 3), G_SIZE, V(0.15f), G_DENS, V(0.85f), G_SPRAY, V(0.8f), G_PRAND, V(0.4f) } },
  { "TIME STRETCH", E_GRAIN, 5, { G_SCAN, V(0.53f), G_SPRAY, V(0.05f), G_SIZE, V(0.5f), G_DENS, V(0.7f), G_PRAND, V(0.0f) } },
  { "REVERSE CLOUD", E_GRAIN, 4, { G_REV, V(1.0f), G_SIZE, V(0.55f), G_DENS, V(0.6f), G_SPRAY, V(0.4f) } },
  { "SHIMMER", E_GRAIN, 5, { G_PRAND, V(0.7f), G_SIZE, V(0.35f), G_DENS, V(0.75f), G_SPREAD, V(1.0f), G_SRC, V(1.0f / 3) } },
  { "STORM", E_GRAIN, 7, { G_SRC, V(2.0f / 3), G_SIZE, V(0.25f), G_DENS, V(1.0f), G_SPRAY, V(1.0f), SL_FTYPE, V(2.0f / 10), SL_CUT, V(0.55f), SL_RES, V(0.4f) } },
  { "GRAIN BASS", E_GRAIN, 6, { G_SIZE, V(0.6f), G_DENS, V(0.7f), G_SPRAY, V(0.08f), SL_FTYPE, V(1.0f / 10), SL_CUT, V(0.52f), SL_VMODE, V(1.0f / 2) } },
  { "STUTTER", E_GRAIN, 5, { G_SIZE, V(0.13f), G_DENS, V(0.55f), G_SPRAY, V(0.0f), G_SCAN, V(0.5f), G_EMIT, V(1.0f) } },
  { "WHALE", E_GRAIN, 7, { G_SRC, V(0.0f / 3), G_PRAND, V(0.2f), G_SIZE, V(0.9f), G_DENS, V(0.4f), SL_CUT, V(0.4f), SL_A1, V(0.7f), SL_R1, V(0.9f) } },
  { "SCAN DRIFT", E_GRAIN, 7, { G_SCAN, V(0.62f), G_SPRAY, V(0.2f), G_SIZE, V(0.4f), G_DENS, V(0.55f), SL_MSRC0 + 4, V(2.0f / 13), SL_MDST0 + 4, V(9.0f / 28), SL_MAMT0 + 4, V(0.7f) } },
  { "MY SAMPLE", E_GRAIN, 4, { G_SRC, V(3.0f / 3), G_SIZE, V(0.3f), G_DENS, V(0.6f), G_SPRAY, V(0.25f) } },
  { "RAIN ON TIN", E_OBJ, 6, { O_MAT, V(1.0f / 7), O_COUNT, V(1.0f), O_SCATTER, V(0.9f), O_SIZE, V(0.8f), O_SYNC, V(0), O_DECAY, V(0.25f) } },
  { "GLASS BALLS", E_OBJ, 4, { O_MAT, V(0), O_BOUNCE, V(0.8f), O_SIZE, V(0.55f), O_DECAY, V(0.55f) } },
  { "DRUM CIRCLE", E_OBJ, 5, { O_MAT, V(3.0f / 7), O_COUNT, V(2.0f / 3), O_SYNC, V(1.0f / 4), O_BOUNCE, V(0.55f), O_SIZE, V(0.3f) } },
  { "GONG DROP", E_OBJ, 5, { O_MAT, V(5.0f / 7), O_SIZE, V(0.15f), O_DECAY, V(0.9f), O_BOUNCE, V(0.25f), O_HEIGHT, V(1.0f) } },
  { "PING PONG", E_OBJ, 5, { O_MAT, V(1), O_BOUNCE, V(0.95f), O_GRAVITY, V(0.7f), O_SIZE, V(0.8f), O_SYNC, V(2.0f / 4) } },
  { "ROLLING STONES", E_OBJ, 5, { O_MAT, V(4.0f / 7), O_TILT, V(0.85f), O_COUNT, V(2.0f / 3), O_BOUNCE, V(0.3f), O_GRAVITY, V(0.8f) } },
  { "SPACE CHIMES", E_OBJ, 5, { O_MAT, V(6.0f / 7), O_GRAVITY, V(0.05f), O_SCATTER, V(0.7f), O_DECAY, V(0.8f), O_COUNT, V(1) } },
  { "CLOCKWORK", E_OBJ, 6, { O_MAT, V(2.0f / 7), O_SYNC, V(1.0f / 4), O_BOUNCE, V(0.98f), O_SIZE, V(0.75f), O_DECAY, V(0.15f), O_GRAVITY, V(0.6f) } },
  /* SWARM */
  { "STARLINGS", E_SWARM, 0, { 0 } },
  { "BEE CHOIR", E_SWARM, 6, { XW_TARGET, V(4.0f / 6), XW_COUNT, V(1), XW_CHAOS, V(0.5f), XW_PULL, V(0.3f), XW_EMIT, V(0.8f), XW_LIFE, V(0.3f) } },
  { "ORGAN BLOOM", E_SWARM, 7, { XW_TARGET, V(0), XW_CHAOS, V(0), XW_PULL, V(0.9f), XW_SPREAD, V(0.2f), XW_LIFE, V(0.9f), XW_EMIT, V(0.3f), SL_A1, V(0.5f) } },
  { "GHOST BELLS", E_SWARM, 6, { XW_TARGET, V(1), XW_LIFE, V(0.25f), XW_EMIT, V(0.6f), XW_CHAOS, V(0.1f), SL_R1, V(0.8f), SL_S1, V(0.5f) } },
  { "FIREFLIES", E_SWARM, 6, { XW_TARGET, V(2.0f / 6), XW_COUNT, V(0.6f), XW_LIFE, V(0.1f), XW_EMIT, V(0.9f), XW_CHAOS, V(0.7f), XW_SHAPE, V(0) } },
  { "TIDE", E_SWARM, 6, { XW_TARGET, V(5.0f / 6), XW_CHAOS, V(0.2f), XW_PULL, V(0.1f), XW_SPREAD, V(0.9f), SL_A1, V(0.6f), SL_R1, V(0.8f) } },
  { "FIFTH SKY", E_SWARM, 4, { XW_TARGET, V(3.0f / 6), XW_PULL, V(0.6f), XW_SHAPE, V(0.6f), SL_CUT, V(0.7f) } },
  { "LOCUSTS", E_SWARM, 6, { XW_TARGET, V(1.0f / 6), XW_COUNT, V(1), XW_CHAOS, V(1), XW_PULL, V(0.2f), XW_SHAPE, V(1), SL_DRIVE, V(0.4f) } },
  { "SPLINTERS", E_SWARM, 6, { XW_TARGET, V(1.0f / 6), XW_LIFE, V(0.05f), XW_EMIT, V(1), XW_PULL, V(1), XW_SHAPE, V(0), XW_CHAOS, V(0.3f) } },
  { "SLOW FLOCK", E_SWARM, 6, { XW_EMIT, V(0.15f), XW_LIFE, V(1), XW_CHAOS, V(0.15f), XW_PULL, V(0.2f), SL_A1, V(0.6f), SL_R1, V(0.85f) } },
  /* ORBIT */
  { "SOLAR", E_ORBIT, 0, { 0 } },
  { "CLOCKWORK MOONS", E_ORBIT, 4, { XR_RATIOS, V(1.0f / 5), XR_CYCLE, V(1.0f / 4), XR_DECAY, V(0.15f), XR_TIMBRE, V(0.2f) } },
  { "PRIME TIME", E_ORBIT, 4, { XR_RATIOS, V(3.0f / 5), XR_PLANETS, V(1), XR_CYCLE, V(2.0f / 4), XR_DEGREES, V(1.0f / 5) } },
  { "GOLDEN DRIFT", E_ORBIT, 4, { XR_RATIOS, V(1), XR_DRIFT, V(0.6f), XR_DEGREES, V(2.0f / 5), XR_DECAY, V(0.6f) } },
  { "GAMELAN", E_ORBIT, 4, { XR_TIMBRE, V(0.9f), XR_DEGREES, V(3.0f / 5), XR_DECAY, V(0.5f), XR_RATIOS, V(2.0f / 5) } },
  { "FALLING STARS", E_ORBIT, 5, { XR_DEGREES, V(1), XR_PLANETS, V(0.75f), XR_CYCLE, V(1.0f / 4), XR_TIMBRE, V(0.5f), XR_ECC, V(0.6f) } },
  { "MUSIC BOX", E_ORBIT, 5, { XR_TIMBRE, V(0.05f), XR_DECAY, V(0.25f), XR_DEGREES, V(4.0f / 5), XR_RATIOS, V(0), XR_CYCLE, V(0) } },
  { "SLOW PLANETS", E_ORBIT, 4, { XR_CYCLE, V(1), XR_DECAY, V(0.9f), XR_TIMBRE, V(0.3f), XR_PLANETS, V(1) } },
  { "BELL TOWER", E_ORBIT, 5, { XR_PLANETS, V(0.25f), XR_DEGREES, V(0), XR_TIMBRE, V(0.8f), XR_DECAY, V(0.8f), XR_RATIOS, V(0) } },
  { "KALIMBA WHEEL", E_ORBIT, 5, { XR_RATIOS, V(4.0f / 5), XR_TIMBRE, V(0.15f), XR_DECAY, V(0.3f), XR_DEGREES, V(1.0f / 5), XR_PLANETS, V(1) } },
  /* RAIN */
  { "FIRST DROPS", E_RAIN, 0, { 0 } },
  { "LEAF CANOPY", E_RAIN, 4, { XN_SURF, V(1.0f / 4), XN_DENS, V(0.7f), XN_BED, V(0.4f), XN_WIND, V(0.6f) } },
  { "TIN ROOF", E_RAIN, 4, { XN_SURF, V(2.0f / 4), XN_SYNC, V(2.0f / 3), XN_DENS, V(0.6f), XN_DECAY, V(0.5f) } },
  { "GLASS HOUSE", E_RAIN, 4, { XN_SURF, V(3.0f / 4), XN_SCAT, V(0.7f), XN_DECAY, V(0.7f), XN_DENS, V(0.35f) } },
  { "WOODEN PORCH", E_RAIN, 4, { XN_SURF, V(1), XN_SYNC, V(1.0f / 3), XN_DENS, V(0.6f), XN_SIZE, V(0.6f) } },
  { "MONSOON", E_RAIN, 4, { XN_DENS, V(1), XN_BED, V(1), XN_WIND, V(0.8f), XN_SURF, V(1.0f / 4) } },
  { "DRIP LOOP", E_RAIN, 3, { XN_SYNC, V(2.0f / 3), XN_DENS, V(0.5f), XN_SCAT, V(0.2f) } },
  { "ICE MELT", E_RAIN, 4, { XN_SURF, V(3.0f / 4), XN_SYNC, V(1), XN_DENS, V(0.25f), XN_SIZE, V(0.1f) } },
  { "PUDDLE BASS", E_RAIN, 5, { XN_SIZE, V(1), XN_SCAT, V(0), XN_SYNC, V(1.0f / 3), XN_DENS, V(0.8f), XN_BED, V(0) } },
  { "STORM WINDOW", E_RAIN, 5, { XN_SURF, V(2.0f / 4), XN_DENS, V(0.9f), XN_WIND, V(1), XN_BED, V(0.7f), XN_SCAT, V(0.8f) } },
  /* INSECT */
  { "SUMMER FIELD", E_INSECT, 0, { 0 } },
  { "CICADA NOON", E_INSECT, 3, { XI_SPEC, V(1.0f / 5), XI_CROWD, V(0.8f), XI_RATE, V(0.3f) } },
  { "KATYDID NIGHT", E_INSECT, 3, { XI_SPEC, V(2.0f / 5), XI_CROWD, V(0.6f), XI_RATE, V(0.6f) } },
  { "BEEHIVE", E_INSECT, 3, { XI_SPEC, V(3.0f / 5), XI_CROWD, V(1), XI_WANDER, V(0.6f) } },
  { "MOSQUITO", E_INSECT, 4, { XI_SPEC, V(4.0f / 5), XI_CROWD, V(0), XI_WANDER, V(0.8f), XI_WIDTH, V(1) } },
  { "FROG POND", E_INSECT, 4, { XI_SPEC, V(1), XI_CROWD, V(0.6f), XI_RATE, V(0.4f), XI_DIST, V(0.3f) } },
  { "MACHINE CRICKET", E_INSECT, 4, { XI_PULSE, V(1), XI_RATE, V(0.85f), XI_WANDER, V(0), XI_CROWD, V(0) } },
  { "DISTANT CHORUS", E_INSECT, 3, { XI_CROWD, V(1), XI_DIST, V(0.8f), XI_WANDER, V(0.5f) } },
  { "CICADA STORM", E_INSECT, 5, { XI_SPEC, V(1.0f / 5), XI_CROWD, V(1), XI_SYNC, V(0), XI_RATE, V(0.8f), XI_BUZZ, V(0.9f) } },
  { "HORNET BASS", E_INSECT, 6, { XI_SPEC, V(3.0f / 5), XI_CROWD, V(0), XI_BUZZ, V(0.2f), SL_CUT, V(0.45f), SL_DRIVE, V(0.5f), SL_VMODE, V(0.5f) } },
  /* BOW */
  { "CELLO", E_BOW, 0, { 0 } },
  { "SUL TASTO", E_BOW, 2, { XB_POS, V(0.6f), XB_BRIGHT, V(0.3f) } },
  { "PONTICELLO", E_BOW, 3, { XB_POS, V(0), XB_BRIGHT, V(1), XB_PRESS, V(0.7f) } },
  { "GLASS HARP", E_BOW, 3, { XB_BODY, V(2.0f / 3), XB_PRESS, V(0.3f), XB_BRIGHT, V(0.6f) } },
  { "SAW BLADE", E_BOW, 3, { XB_BODY, V(1), XB_PRESS, V(0.9f), XB_SPEED, V(0.8f) } },
  { "DRONE STRING", E_BOW, 4, { XB_BODY, V(0), XB_VIB, V(0.1f), XB_ATTACK, V(0.8f), SL_A1, V(0.6f) } },
  { "SCRATCH", E_BOW, 3, { XB_PRESS, V(1), XB_SPEED, V(0.2f), XB_NOISE, V(0.6f) } },
  { "WHISPER BOW", E_BOW, 3, { XB_PRESS, V(0.1f), XB_SPEED, V(0.3f), XB_NOISE, V(0.4f) } },
  { "FIDDLE SLIDE", E_BOW, 5, { XB_VIB, V(0.8f), XB_POS, V(0.15f), SL_GLIDE, V(0.45f), SL_VMODE, V(0.5f), XB_BRIGHT, V(0.7f) } },
  { "BOWED CYMBAL", E_BOW, 3, { XB_BODY, V(1), XB_POS, V(0.9f), XB_BRIGHT, V(0.9f) } },
  /* BLOW */
  { "FLUTE", E_BLOW, 0, { 0 } },
  { "BREATHY", E_BLOW, 2, { XF_NOISE, V(0.8f), XF_BREATH, V(0.3f) } },
  { "PAN PIPE", E_BLOW, 2, { XF_BORE, V(1.0f / 3), XF_CHIFF, V(0.6f) } },
  { "OCARINA", E_BLOW, 2, { XF_BORE, V(2.0f / 3), XF_VIB, V(0.15f) } },
  { "TIN WHISTLE", E_BLOW, 2, { XF_BORE, V(1), XF_BRIGHT, V(0.8f) } },
  { "BAMBOO", E_BLOW, 5, { XF_BREATH, V(0.8f), XF_NOISE, V(0.6f), XF_CHIFF, V(0.7f), XF_VIB, V(0.5f), XF_JET, V(0.2f) } },
  { "OVERBLOWN", E_BLOW, 3, { XF_JET, V(1), XF_BREATH, V(1), XF_NOISE, V(0.5f) } },
  { "BOTTLE", E_BLOW, 3, { XF_BORE, V(2.0f / 3), XF_NOISE, V(0.9f), XF_BRIGHT, V(0.2f) } },
  { "FIFE", E_BLOW, 3, { XF_BORE, V(1), XF_BRIGHT, V(1), XF_VIB, V(0.2f) } },
  { "AIR PAD", E_BLOW, 4, { XF_NOISE, V(0.5f), SL_A1, V(0.7f), SL_R1, V(0.8f), XF_ATTACK, V(0.9f) } },
  /* CHAOS */
  { "LORENZ", E_CHAOS, 0, { 0 } },
  { "ROSSLER HUM", E_CHAOS, 4, { XC_SYS, V(0.5f), XC_CHAOS, V(0.25f), XC_DRIFT, V(2.0f / 6), SL_SUB, V(0.3f) } },
  { "THOMAS DRIFT", E_CHAOS, 5, { XC_SYS, V(1), XC_DRIFT, V(1.0f / 6), XC_STEREO, V(0.9f), SL_A1, V(0.5f), SL_R1, V(0.7f) } },
  { "RAW STORM", E_CHAOS, 4, { XC_CHAOS, V(1), XC_DRIFT, V(1), XC_INDEX, V(0.6f), XC_FOLD, V(0.45f) } },
  { "FOLDED STAR", E_CHAOS, 3, { XC_FOLD, V(0.8f), XC_CHAOS, V(0.4f), XC_DRIFT, V(5.0f / 6) } },
  { "BENT BASS", E_CHAOS, 6, { XC_INDEX, V(0.8f), XC_SPEED, V(0.25f), XC_CHAOS, V(0.35f), XC_DRIFT, V(5.0f / 6), SL_VMODE, V(0.5f), SL_CUT, V(0.5f) } },
  { "ROSSLER RATTLE", E_CHAOS, 4, { XC_SYS, V(0.5f), XC_CHAOS, V(1), XC_DRIFT, V(1), XC_FOLD, V(0.3f) } },
  { "WIDE STORM", E_CHAOS, 3, { XC_STEREO, V(1), XC_CHAOS, V(0.8f), XC_DRIFT, V(4.0f / 6) } },
  { "CALM ATTRACTOR", E_CHAOS, 2, { XC_CHAOS, V(0), XC_DRIFT, V(0) } },
  { "GLITCH THROAT", E_CHAOS, 6, { XC_SYS, V(1), XC_CHAOS, V(1), XC_FOLD, V(0.5f), XC_DRIFT, V(1), SL_CUT, V(0.55f), SL_RES, V(0.5f) } },
  /* BYTE */
  { "STAIRS", E_BYTE, 0, { 0 } },
  { "CHIRPS", E_BYTE, 1, { XY_FORM, V(1.0f / 7) } },
  { "MACHINE", E_BYTE, 2, { XY_FORM, V(2.0f / 7), XY_A, V(0.2f) } },
  { "ARCADE", E_BYTE, 1, { XY_FORM, V(3.0f / 7) } },
  { "SIERPINSKI", E_BYTE, 1, { XY_FORM, V(4.0f / 7) } },
  { "BYTE BELLS", E_BYTE, 2, { XY_FORM, V(5.0f / 7), XY_SMOOTH, V(0.6f) } },
  { "FREIGHT", E_BYTE, 1, { XY_FORM, V(6.0f / 7) } },
  { "STATIC", E_BYTE, 2, { XY_FORM, V(1), XY_BITS, V(3.0f / 7) } },
  { "FOUR BIT BASS", E_BYTE, 5, { XY_BITS, V(3.0f / 7), XY_OCT, V(0.25f), XY_SMOOTH, V(0.5f), SL_VMODE, V(0.5f), SL_CUT, V(0.6f) } },
  { "CRUSHED ARP", E_BYTE, 3, { XY_FORM, V(1.0f / 7), XY_BITS, V(4.0f / 7), XY_OCT, V(0.75f) } },
  /* OBJECTS */
  { "MARBLES", E_OBJ, 0, { 0 } },
  { "TIN CANS", E_OBJ, 5, { O_MAT, V(1.0f / 7), O_SIZE, V(0.6f), O_BOUNCE, V(0.45f), O_DECAY, V(0.3f), O_COUNT, V(1.0f / 3) } },
  { "WOOD BLOCKS", E_OBJ, 5, { O_MAT, V(2.0f / 7), O_BOUNCE, V(0.5f), O_GRAVITY, V(0.5f), O_SYNC, V(1.0f / 4), O_BRIGHT, V(0.8f) } },
  { "TABLA DROP", E_OBJ, 6, { O_MAT, V(3.0f / 7), O_SIZE, V(0.4f), O_BOUNCE, V(0.75f), O_HEIGHT, V(0.4f), O_DECAY, V(0.6f), O_SYNC, V(2.0f / 4) } },
  { "PEBBLES", E_OBJ, 6, { O_MAT, V(4.0f / 7), O_COUNT, V(1), O_SCATTER, V(0.9f), O_BOUNCE, V(0.4f), O_SYNC, V(0), O_SIZE, V(0.65f) } },
  { "TEMPLE BELLS", E_OBJ, 5, { O_MAT, V(5.0f / 7), O_SIZE, V(0.35f), O_DECAY, V(0.7f), O_BOUNCE, V(0.3f), O_SYNC, V(3.0f / 4) } },
  { "WIND CHIMES", E_OBJ, 6, { O_MAT, V(6.0f / 7), O_COUNT, V(2.0f / 3), O_SCATTER, V(1), O_TILT, V(0.7f), O_SYNC, V(0), O_DECAY, V(0.6f) } },
  { "TOY BOX", E_OBJ, 5, { O_MAT, V(1), O_SIZE, V(0.7f), O_BOUNCE, V(0.85f), O_GRAVITY, V(0.6f), O_COUNT, V(1.0f / 3) } },
  /* KEYS */
  { "SUITCASE", E_KEYS, 3, { XK_TREM, V(0.5f), XK_TRATE, V(0.45f), XK_WIDTH, V(0.9f) } },
  { "BELL TINE", E_KEYS, 3, { XK_BELL, V(0.9f), XK_HARD, V(0.7f), XK_DECAY, V(0.7f) } },
  { "DIRTY REED", E_KEYS, 3, { XK_MODEL, V(1.0f / 4), XK_BARK, V(0.8f), XK_TREM, V(0.3f) } },
  { "STICKY KEYS", E_KEYS, 3, { XK_MODEL, V(2.0f / 4), XK_HARD, V(0.7f), XK_BARK, V(0.4f) } },
  { "FELT ROOM", E_KEYS, 4, { XK_MODEL, V(3.0f / 4), XK_HARD, V(0.3f), XK_DECAY, V(0.6f), SL_R1, V(0.6f) } },
  { "GRAND", E_KEYS, 4, { XK_MODEL, V(1), XK_HARD, V(0.6f), XK_DECAY, V(0.8f), XK_STRETCH, V(0.5f) } },
  { "UNDERWATER KEYS", E_KEYS, 4, { XK_TREM, V(0.8f), XK_TRATE, V(0.2f), SL_CUT, V(0.55f), XK_WIDTH, V(1) } },
  { "BARKING TINE", E_KEYS, 3, { XK_BARK, V(1), XK_HARD, V(1), XK_BELL, V(0.6f) } },
  /* ORGAN */
  { "JAZZ CLUB", E_ORGAN, 0, { 0 } },
  { "GOSPEL FAST", E_ORGAN, 3, { XO_REG, V(2.0f / 7), XO_ROTOR, V(1), XO_DRIVE, V(0.4f) } },
  { "ROCK DRIVE", E_ORGAN, 4, { XO_REG, V(3.0f / 7), XO_DRIVE, V(0.85f), XO_ROTOR, V(1), XO_PERC, V(0) } },
  { "FULL STOPS", E_ORGAN, 2, { XO_REG, V(4.0f / 7), XO_PERC, V(0) } },
  { "CHAPEL", E_ORGAN, 6, { XO_MODEL, V(1), XO_REG, V(5.0f / 7), XO_ROTOR, V(0), XO_PERC, V(0), SL_A1, V(0.2f), SL_R1, V(0.5f) } },
  { "COMBO", E_ORGAN, 4, { XO_MODEL, V(0.5f), XO_REG, V(3.0f / 7), XO_VIB, V(0.8f), XO_ROTOR, V(0) } },
  { "SQUEAL", E_ORGAN, 4, { XO_REG, V(7.0f / 7), XO_PERC, V(0.5f), XO_ROTOR, V(1), XO_DRIVE, V(0.6f) } },
  { "BALLAD", E_ORGAN, 3, { XO_REG, V(1.0f / 7), XO_VIB, V(0.5f), XO_PERC, V(0) } },
  /* STRINGS */
  { "STRING MACHINE", E_STRINGS, 0, { 0 } },
  { "CELLO SECTION", E_STRINGS, 3, { XS_SECTION, V(1.0f / 4), XS_BRIGHT, V(0.35f), XS_OCT, V(0.8f) } },
  { "CHOIR OF AH", E_STRINGS, 2, { XS_SECTION, V(2.0f / 4), XS_BRIGHT, V(0.9f) } },
  { "CHOIR OF OO", E_STRINGS, 3, { XS_SECTION, V(2.0f / 4), XS_BRIGHT, V(0.1f), XS_ENS, V(0.8f) } },
  { "BLOOMING BRASS", E_STRINGS, 4, { XS_SECTION, V(3.0f / 4), XS_BLOOM, V(0.6f), XS_BITE, V(0.6f), SL_A1, V(0.15f) } },
  { "BITING BRASS", E_STRINGS, 5, { XS_SECTION, V(3.0f / 4), XS_BLOOM, V(0.1f), XS_BITE, V(1), XS_BRIGHT, V(0.8f), SL_A1, V(0.02f) } },
  { "EVERYTHING", E_STRINGS, 3, { XS_SECTION, V(1), XS_ENS, V(0.8f), XS_OCT, V(0.6f) } },
  { "SLOW SWELL", E_STRINGS, 4, { SL_A1, V(0.75f), XS_BRIGHT, V(0.7f), XS_ENS, V(1), SL_R1, V(0.8f) } },
  /* CHIP */
  { "HERO PULSE", E_CHIP, 0, { 0 } },
  { "MAJOR ARP", E_CHIP, 2, { XH_ARP, V(2.0f / 6), XH_SPEED, V(3.0f / 4) } },
  { "MINOR ARP", E_CHIP, 2, { XH_ARP, V(3.0f / 6), XH_SPEED, V(1.0f / 4) } },
  { "TRIANGLE BASS", E_CHIP, 3, { XH_WAVE, V(2.0f / 6), SL_VMODE, V(0.5f), XH_VIB, V(0) } },
  { "NOISE DRUM", E_CHIP, 4, { XH_WAVE, V(3.0f / 6), XH_DROP, V(0.6f), SL_S1, V(0), SL_D1, V(0.25f) } },
  { "SYNC LEAD", E_CHIP, 3, { XH_WAVE, V(4.0f / 6), XH_PW, V(0.6f), XH_PWM, V(0.6f) } },
  { "RING BELL", E_CHIP, 4, { XH_WAVE, V(5.0f / 6), XH_PW, V(0.4f), SL_S1, V(0.2f), SL_D1, V(0.5f) } },
  { "LASER DROP", E_CHIP, 2, { XH_DROP, V(1), SL_S1, V(0.3f) } },
  /* METAL */
  { "GAMELAN", E_METAL, 0, { 0 } },
  { "GONG", E_METAL, 4, { XM_MAT, V(1.0f / 5), XM_DECAY, V(0.8f), XM_BEND, V(0.2f), XM_HARD, V(0.4f) } },
  { "KALIMBA", E_METAL, 4, { XM_MAT, V(2.0f / 5), XM_OMBAK, V(0.1f), XM_DECAY, V(0.35f), XM_HARD, V(0.5f) } },
  { "CHURCH BELL", E_METAL, 3, { XM_MAT, V(3.0f / 5), XM_DECAY, V(0.85f), XM_HARD, V(0.8f) } },
  { "SINGING BOWL", E_METAL, 4, { XM_MAT, V(4.0f / 5), XM_OMBAK, V(0.35f), XM_HARD, V(0.2f), XM_DECAY, V(0.9f) } },
  { "STEEL PAN", E_METAL, 3, { XM_MAT, V(1), XM_OMBAK, V(0.15f), XM_DECAY, V(0.4f) } },
  { "WIDE OMBAK", E_METAL, 2, { XM_OMBAK, V(0.8f), XM_WIDTH, V(1) } },
  { "DARK METAL", E_METAL, 4, { XM_DAMP, V(0.9f), XM_HARD, V(0.3f), XM_STRETCH, V(0.8f), SL_CUT, V(0.6f) } },
  /* CHOP */
  { "VOCAL CHOPS", E_CHOP, 0, { 0 } },
  { "VOCAL STUTTER", E_CHOP, 1, { XQ_STUT, V(3.0f / 4) } },
  { "BREAK", E_CHOP, 1, { XQ_SRC, V(1.0f / 3) } },
  { "BROKEN BREAK", E_CHOP, 3, { XQ_SRC, V(1.0f / 3), XQ_REV, V(0.3f), XQ_STUT, V(2.0f / 4) } },
  { "STAB KEYS", E_CHOP, 2, { XQ_SRC, V(2.0f / 3), XQ_MODE, V(1) } },
  { "STABS", E_CHOP, 1, { XQ_SRC, V(2.0f / 3) } },
  { "MY SAMPLE", E_CHOP, 2, { XQ_SRC, V(1), XQ_SLICES, V(1) } },
  { "MY SAMPLE WHOLE", E_CHOP, 2, { XQ_SRC, V(1), XQ_MODE, V(0.5f) } },
  /* CANVAS */
  { "EMITTER FIELD", E_CANVAS, 0, { 0 } },
  { "BOUNCING BREAK", E_CANVAS, 3, { XV_SET, V(1.0f / 2), XV_MOVE, V(3.0f / 4), XV_SPEED, V(0.5f) } },
  { "FROZEN AIR", E_CANVAS, 9, { XV_MOVE, V(0), 70, V(0.8f), 71, V(0.8f), 72, V(0.85f), 73, V(0.9f), 76, V(0.6f), 77, V(0.6f), 78, V(0.6f), 79, V(0.6f) } },
  { "ORBIT CHOIR", E_CANVAS, 3, { XV_MOVE, V(2.0f / 4), XV_PITCH, V(3.0f / 4), XV_COUNT, V(1) } },
  { "OCTAVE CLOUD", E_CANVAS, 2, { XV_PITCH, V(1.0f / 4), XV_SPRAY, V(0.6f) } },
  { "SHIMMER WANDER", E_CANVAS, 4, { XV_MOVE, V(1), XV_PITCH, V(1), XV_REV, V(0.4f), XV_COUNT, V(1) } },
  { "GRAIN RHYTHM", E_CANVAS, 11, { XV_SET, V(1.0f / 2), XV_SHAPE, V(1), XV_MOVE, V(2.0f / 4), 70, V(0.12f), 71, V(0.1f), 72, V(0.15f), 73, V(0.1f), 76, V(0.75f), 77, V(0.8f), 78, V(0.7f), 79, V(0.85f) } },
  { "MY SAMPLE", E_CANVAS, 2, { XV_SET, V(1), XV_MOVE, V(1.0f / 4) } },
  /* COMPASS */
  { "COMPASS ROSE", E_COMPASS, 0, { 0 } },
  { "VOWEL ORBIT", E_COMPASS, 4, { XP_A, V(5.0f / 11), XP_B, V(6.0f / 11), XP_C, V(9.0f / 11), XP_D, V(0) } },
  { "BELL DIAMOND", E_COMPASS, 5, { XP_A, V(4.0f / 11), XP_B, V(7.0f / 11), XP_PATH, V(3.0f / 5), XP_BLEND, V(1.0f / 3), SL_S1, V(0.4f) } },
  { "BENT LEAD", E_COMPASS, 5, { XP_BLEND, V(1), XP_AMT, V(0.7f), XP_PATH, V(4.0f / 5), XP_SPEED, V(0.6f), SL_VMODE, V(1) } },
  { "PHASE BASS", E_COMPASS, 6, { XP_A, V(0), XP_B, V(1.0f / 11), XP_BLEND, V(2.0f / 3), XP_AMT, V(0.8f), SL_VMODE, V(0.5f), SL_CUT, V(0.6f) } },
  { "WANDERING PAD", E_COMPASS, 6, { XP_PATH, V(1), XP_SPEED, V(0.15f), XP_SIZE, V(0.9f), SL_A1, V(0.5f), SL_R1, V(0.75f), XP_C, V(8.0f / 11) } },
  { "ORGAN EIGHT", E_COMPASS, 4, { XP_A, V(3.0f / 11), XP_D, V(9.0f / 11), XP_PATH, V(2.0f / 5), XP_SPEED, V(0.5f) } },
  { "METAL RING", E_COMPASS, 5, { XP_A, V(10.0f / 11), XP_B, V(11.0f / 11), XP_BLEND, V(1.0f / 3), XP_AMT, V(0.8f), SL_S1, V(0.3f) } },
  /* the second round: at the end, so that the ones before keep their numbers */
  { "808 LONG", E_BASS, 14, { SL_A_LVL, V(0.95f), SL_SUB, V(0), SL_FTYPE, V(0), SL_CUT, V(0.6f), SL_RES, V(0), SL_FENV, V(0.5f), SL_DRIVE, V(0.25f), SL_D1, V(0.92f), SL_S1, V(0), SL_R1, V(0.5f), SL_D2, V(0.4f), SL_MSRC0 + 4, V(1.0f / 13), SL_MDST0 + 4, V(1.0f / 28), SL_MAMT0 + 4, V(0.75f) } },
  { "808 DIRT", E_BASS, 15, { SL_A_LVL, V(0.95f), SL_A_POS, V(0.12f), SL_SUB, V(0), SL_FTYPE, V(0), SL_CUT, V(0.55f), SL_RES, V(0.1f), SL_FENV, V(0.5f), SL_DRIVE, V(0.75f), SL_D1, V(0.88f), SL_S1, V(0), SL_R1, V(0.45f), SL_D2, V(0.43f), SL_MSRC0 + 4, V(1.0f / 13), SL_MDST0 + 4, V(1.0f / 28), SL_MAMT0 + 4, V(0.8f) } },
  { "KICK BASS", E_BASS, 13, { SL_A_LVL, V(0.95f), SL_SUB, V(0.2f), SL_CUT, V(0.42f), SL_RES, V(0.2f), SL_FENV, V(0.65f), SL_DRIVE, V(0.45f), SL_D1, V(0.76f), SL_S1, V(0), SL_R1, V(0.25f), SL_D2, V(0.36f), SL_MSRC0 + 4, V(1.0f / 13), SL_MDST0 + 4, V(1.0f / 28), SL_MAMT0 + 4, V(0.95f) } },
  { "DUB STAB", E_SAW7, 11, { SL_A1, V(0), SL_D1, V(0.8f), SL_S1, V(0), SL_R1, V(0.5f), SL_CUT, V(0.4f), SL_RES, V(0.45f), SL_FENV, V(0.72f), SL_D2, V(0.64f), SL_S2, V(0), SL_DETUNE, V(0.18f), SL_DRIVE, V(0.35f) } },
  { "RAVE SIREN", E_SAW7, 13, { SL_A_POS, V(0.7f), SL_DETUNE, V(0.65f), SL_SUB, V(0.35f), SL_VMODE, V(1), SL_GLIDE, V(0.45f), SL_CUT, V(0.7f), SL_FENV, V(0.5f), SL_A1, V(0.05f), SL_D2, V(0.6f), SL_S2, V(0), SL_MSRC0 + 4, V(1.0f / 13), SL_MDST0 + 4, V(1.0f / 28), SL_MAMT0 + 4, V(0.25f) } },
  { "DONK", E_FM4, 14, { SL_EA, V(0), SL_EB, V(0.1f), FM_R2, V(3.0f / 15), FM_L2, V(0.75f), FM_D2, V(0.2f), FM_L3, V(0), SL_D1, V(0.72f), SL_S1, V(0), SL_R1, V(0.25f), SL_D2, V(0.3f), SL_S2, V(0), SL_MSRC0 + 4, V(1.0f / 13), SL_MDST0 + 4, V(1.0f / 28), SL_MAMT0 + 4, V(0.85f) } },
  { "ORGAN BASS", E_FM4, 13, { SL_EA, V(7.0f / 10), FM_R1, V(1.0f / 15), FM_R2, V(2.0f / 15), FM_R3, V(3.0f / 15), FM_R4, V(4.0f / 15), FM_L2, V(0.6f), FM_L3, V(0.15f), FM_L4, V(0.35f), SL_VMODE, V(0.5f), SL_D1, V(0.74f), SL_S1, V(0.15f), SL_R1, V(0.15f), SL_CUT, V(0.7f) } },
  { "SNAP BASS", E_FM4, 11, { SL_EA, V(0), SL_EB, V(0.45f), FM_R2, V(1.0f / 15), FM_L2, V(0.9f), FM_D2, V(0.2f), FM_L3, V(0.5f), FM_R3, V(2.0f / 15), SL_VMODE, V(0.5f), SL_D1, V(0.68f), SL_S1, V(0.3f), SL_R1, V(0.2f) } },
  { "VOWEL PLUCK", E_WAVE, 11, { SL_A_TAB, V(4.0f / 28), SL_A_POS, V(0.2f), SL_B_LVL, V(0), SL_CUT, V(0.6f), SL_D1, V(0.78f), SL_S1, V(0), SL_R1, V(0.4f), SL_D2, V(0.56f), SL_MSRC0 + 4, V(1.0f / 13), SL_MDST0 + 4, V(10.0f / 28), SL_MAMT0 + 4, V(0.9f) } },
  { "FROSTED KEYS", E_WAVE, 9, { SL_A_TAB, V(8.0f / 28), SL_A_POS, V(0.25f), SL_B_TAB, V(7.0f / 28), SL_B_LVL, V(0.25f), SL_B_SEMI, V(36.0f / 48), SL_CUT, V(0.7f), SL_D1, V(0.65f), SL_S1, V(0.15f), SL_R1, V(0.6f) } },
  { "SQUEAL LEAD", E_WAVE, 10, { SL_A_TAB, V(15.0f / 28), SL_A_POS, V(0.55f), SL_B_LVL, V(0), SL_VMODE, V(1), SL_GLIDE, V(0.35f), SL_CUT, V(0.6f), SL_RES, V(0.35f), SL_DRIVE, V(0.45f), SL_S1, V(0.7f), SL_R1, V(0.35f) } },
  { "SUNSET", E_PAD, 9, { SL_A_POS, V(0.35f), PD_PWM, V(0.55f), PD_ENS, V(0.85f), PD_ENSR, V(0.2f), SL_CUT, V(0.42f), SL_RES, V(0.25f), SL_FENV, V(0.66f), SL_A1, V(0.62f), SL_R1, V(0.78f) } },
  { "HOUSE PIANO", E_KEYS, 5, { XK_MODEL, V(1), XK_HARD, V(0.95f), XK_DECAY, V(0.4f), XK_BARK, V(0.35f), SL_R1, V(0.25f) } },
  { "KOTO", E_PLUCK, 6, { PL_MODE, V(0), PL_BRIGHT, V(0.8f), PL_DECAY, V(0.42f), PL_POS, V(0.12f), PL_EXC, V(0.1f), SL_R1, V(0.55f) } },
  { "STACCATO", E_STRINGS, 6, { XS_BRIGHT, V(0.65f), XS_BITE, V(0.8f), SL_A1, V(0.05f), SL_D1, V(0.72f), SL_S1, V(0), SL_R1, V(0.3f) } },
  { "DEEP ORGAN", E_ORGAN, 7, { XO_REG, V(5.0f / 7), XO_PERC, V(1), XO_CLICK, V(0.7f), XO_ROTOR, V(0), SL_D1, V(0.72f), SL_S1, V(0.1f), SL_CUT, V(0.7f) } },
};
#define NPRESET ((int)(sizeof PRESETS / sizeof PRESETS[0]))

int preset_count(int e) { int n = 0; for (int i = 0; i < NPRESET; i++) n += PRESETS[i].engine == e; return n; }
static const preset_def *preset_get(int e, int k) { for (int i = 0; i < NPRESET; i++) if (PRESETS[i].engine == e && k-- == 0) return &PRESETS[i]; return 0; }
/* every preset's loudness trim, measured by tools/trim.sh so that all sounds play at one loudness (0 = as it is) */
#include "ptrim.inc"
const char *preset_name(int e, int k) { const preset_def *d = preset_get(e, k); return d ? d->name : "-"; }
/* control flow, every frame: a GRAIN or CHOP track whose source was turned gets that source made */
void sources_follow(void)
{
  for (int t = 0; t < NT; t++) {
    const track_t *tr = &SONG.trk[t];
    if (tr->engine == E_CHOP) { int k = choice(tr->p[XQ_SRC], NQSRC); int v = choice(tr->p[XQ_VAR], 4); if (k < NQSRC - 1) { if (GKIND[t] != 100 + k + 10 * v) chop_texture(t, k, v); } else if (samp_stale(t)) samp_recall(t); }
    else if (tr->engine == E_CANVAS) { int k = choice(tr->p[XV_SET], NVSET); if (k < NVSET - 1) { if (GKIND[t] != 200 + k) canvas_texture(t, k); } else if (samp_stale(t)) samp_recall(t); }
    else if (tr->engine == E_GRAIN) { int k = choice(tr->p[G_SRC], 4); if (k < 3) { if (GKIND[t] != k) grain_texture(t, k); } else if (samp_stale(t)) samp_recall(t); }
  }
}

void preset_apply(int t, int k)
{
  int e = (int)SONG.trk[t].engine;
  const preset_def *d = preset_get(e, k);
  if (!d) return;
  track_engine(t, e);
  for (int i = 0; i < d->n; i++) SONG.trk[t].p[d->kv[i * 2]] = (float)d->kv[i * 2 + 1] / 255.0f;
  if (e != E_OBJ && (int)(d - PRESETS) < (int)sizeof PTRIM) SONG.trk[t].p[SL_LEVEL] = (float)PTRIM[d - PRESETS] / 255.0f;
  if (e != E_OBJ && e != E_DRUM) tone_way(SONG.trk[t].p, e == E_PLUCK);
  sources_follow();
}

/* preset k of engine e into p, no track touched (its loudness trim too): 0 = there is none */
int preset_into(int e, int k, float *p)
{
  const preset_def *d = preset_get(e, k); if (!d) return 0;
  defaults_into(0, e, p, 0);
  for (int i = 0; i < d->n; i++) p[d->kv[i * 2]] = (float)d->kv[i * 2 + 1] / 255.0f;
  if (e != E_OBJ && (int)(d - PRESETS) < (int)sizeof PTRIM) p[SL_LEVEL] = (float)PTRIM[d - PRESETS] / 255.0f;
  return 1;
}
void preset_tone(float *p, int e) { if (e != E_OBJ && e != E_DRUM) tone_way(p, e == E_PLUCK); }

/* ---- kits ---------------------------------------------------------------------------------------------------- */
const char *const KIT_NAMES[NKIT] = { "MAIN", "HEAVY", "TIGHT", "METAL", "DUSTY", "ROOM", "CLICK", "FAT", "BROKEN", "TRIBAL",
  "MINI", "DEEP", "SHINY", "TOY", "NOISE", "WOOD", "FACTORY", "ELECTRO", "CARNIVAL", "TEMPLE" };
#define DV drum_voice
static void kit_fill(float *p, int k)
{
  kit_default(p);
  switch (k) {
  case 1: DV(p, 0, DT_KICK, 1, 0.45f, 0.3f, 0.6f, 0.4f, 0.9f, 0.5f); DV(p, 1, DT_SNARE, 1, 0.45f, 0.5f, 0.4f, 0.6f, 0.48f, 0.5f); DV(p, 7, DT_CYMBAL, 1, 0.5f, 0.6f, 0.5f, 0.5f, 0.22f, 0.5f); break;
  case 2: DV(p, 0, DT_KICK, 2, 0.55f, 0.4f, 0.3f, 0.7f, 0.9f, 0.5f); DV(p, 2, DT_HAT, 0, 0.6f, 0.2f, 0.6f, 0.5f, 0.45f, 0.4f); DV(p, 6, DT_RIM, 0, 0.5f, 0.3f, 0.5f, 0.5f, 0.5f, 0.6f); break;
  case 3: DV(p, 2, DT_HAT, 2, 0.5f, 0.3f, 0.5f, 0.5f, 0.4f, 0.4f); DV(p, 3, DT_CYMBAL, 0, 0.5f, 0.5f, 0.5f, 0.5f, 0.35f, 0.6f); DV(p, 6, DT_PERC, 0, 0.5f, 0.3f, 0.5f, 0.5f, 0.45f, 0.5f); break;
  case 4: /* DUSTY: soft, dark, short */
    DV(p, 0, DT_KICK, 0, 0.45f, 0.35f, 0.15f, 0.3f, 0.85f, 0.5f); DV(p, 1, DT_SNARE, 1, 0.42f, 0.35f, 0.2f, 0.35f, 0.5f, 0.5f);
    DV(p, 2, DT_HAT, 0, 0.4f, 0.25f, 0.15f, 0.4f, 0.4f, 0.45f); DV(p, 3, DT_HAT, 1, 0.4f, 0.35f, 0.15f, 0.4f, 0.32f, 0.55f); DV(p, 4, DT_CLAP, 1, 0.45f, 0.3f, 0.25f, 0.4f, 0.5f, 0.5f); break;
  case 5: /* ROOM: long tails */
    DV(p, 0, DT_KICK, 1, 0.5f, 0.45f, 0.4f, 0.5f, 0.85f, 0.5f); DV(p, 1, DT_SNARE, 0, 0.48f, 0.75f, 0.5f, 0.5f, 0.55f, 0.5f);
    DV(p, 4, DT_CLAP, 2, 0.5f, 0.8f, 0.5f, 0.5f, 0.5f, 0.5f); DV(p, 5, DT_TOM, 0, 0.4f, 0.7f, 0.4f, 0.5f, 0.6f, 0.3f); DV(p, 7, DT_CYMBAL, 0, 0.5f, 0.8f, 0.5f, 0.5f, 0.25f, 0.6f); break;
  case 6: /* CLICK: everything tiny and sharp */
    DV(p, 0, DT_KICK, 2, 0.6f, 0.2f, 0.6f, 0.9f, 0.85f, 0.5f); DV(p, 1, DT_RIM, 1, 0.55f, 0.15f, 0.7f, 0.9f, 0.55f, 0.5f);
    DV(p, 2, DT_HAT, 0, 0.7f, 0.08f, 0.9f, 0.8f, 0.42f, 0.35f); DV(p, 3, DT_HAT, 2, 0.65f, 0.15f, 0.8f, 0.8f, 0.32f, 0.65f); DV(p, 6, DT_PERC, 1, 0.7f, 0.1f, 0.8f, 0.8f, 0.45f, 0.5f); break;
  case 7: /* FAT: low and wide */
    DV(p, 0, DT_KICK, 1, 0.4f, 0.38f, 0.5f, 0.45f, 0.95f, 0.5f); DV(p, 1, DT_SNARE, 0, 0.4f, 0.5f, 0.35f, 0.4f, 0.6f, 0.5f);
    DV(p, 4, DT_CLAP, 2, 0.45f, 0.5f, 0.3f, 0.4f, 0.55f, 0.5f); DV(p, 5, DT_TOM, 0, 0.35f, 0.55f, 0.3f, 0.5f, 0.65f, 0.4f); break;
  case 8: /* BROKEN: odd pitches, crushed tones */
    DV(p, 0, DT_KICK, 0, 0.6f, 0.4f, 0.8f, 0.7f, 0.85f, 0.5f); DV(p, 1, DT_SNARE, 2, 0.6f, 0.4f, 0.8f, 0.8f, 0.5f, 0.45f);
    DV(p, 2, DT_HAT, 2, 0.35f, 0.3f, 0.9f, 0.6f, 0.38f, 0.3f); DV(p, 6, DT_FX, 2, 0.55f, 0.3f, 0.7f, 0.6f, 0.4f, 0.7f); DV(p, 7, DT_FX, 0, 0.65f, 0.25f, 0.8f, 0.7f, 0.35f, 0.4f); break;
  case 9: /* TRIBAL: congas, toms, wood */
    DV(p, 1, DT_TOM, 2, 0.6f, 0.35f, 0.5f, 0.6f, 0.55f, 0.4f); DV(p, 4, DT_RIM, 2, 0.5f, 0.3f, 0.5f, 0.5f, 0.5f, 0.6f);
    DV(p, 5, DT_TOM, 2, 0.45f, 0.4f, 0.5f, 0.6f, 0.6f, 0.65f); DV(p, 6, DT_TOM, 1, 0.55f, 0.35f, 0.5f, 0.5f, 0.5f, 0.35f); DV(p, 7, DT_PERC, 0, 0.6f, 0.4f, 0.5f, 0.5f, 0.35f, 0.5f); break;
  case 10: /* MINI: the small machine */
    DV(p, 0, DT_KICK, 0, 0.55f, 0.25f, 0.25f, 0.6f, 0.8f, 0.5f); DV(p, 1, DT_SNARE, 0, 0.6f, 0.25f, 0.4f, 0.6f, 0.5f, 0.5f);
    DV(p, 2, DT_HAT, 0, 0.6f, 0.15f, 0.4f, 0.5f, 0.4f, 0.5f); DV(p, 6, DT_PERC, 1, 0.65f, 0.2f, 0.5f, 0.5f, 0.42f, 0.5f); break;
  case 11: /* DEEP: sub and dark */
    DV(p, 0, DT_KICK, 1, 0.38f, 0.33f, 0.2f, 0.3f, 0.95f, 0.5f); DV(p, 1, DT_CLAP, 0, 0.4f, 0.5f, 0.2f, 0.4f, 0.5f, 0.5f);
    DV(p, 2, DT_HAT, 0, 0.42f, 0.25f, 0.25f, 0.4f, 0.38f, 0.45f); DV(p, 5, DT_TOM, 1, 0.35f, 0.5f, 0.2f, 0.5f, 0.55f, 0.4f); DV(p, 7, DT_FX, 1, 0.4f, 0.6f, 0.2f, 0.5f, 0.35f, 0.5f); break;
  case 12: /* SHINY: bright tops */
    DV(p, 1, DT_SNARE, 2, 0.55f, 0.35f, 0.8f, 0.7f, 0.55f, 0.5f); DV(p, 2, DT_HAT, 0, 0.6f, 0.25f, 0.85f, 0.6f, 0.42f, 0.4f);
    DV(p, 3, DT_HAT, 1, 0.6f, 0.45f, 0.85f, 0.6f, 0.36f, 0.6f); DV(p, 7, DT_CYMBAL, 2, 0.55f, 0.55f, 0.8f, 0.5f, 0.25f, 0.55f); DV(p, 6, DT_PERC, 0, 0.7f, 0.35f, 0.8f, 0.5f, 0.4f, 0.65f); break;
  case 13: /* TOY: high, short, bleepy */
    DV(p, 0, DT_KICK, 2, 0.7f, 0.2f, 0.5f, 0.8f, 0.75f, 0.5f); DV(p, 1, DT_PERC, 1, 0.75f, 0.2f, 0.6f, 0.6f, 0.5f, 0.4f);
    DV(p, 2, DT_RIM, 1, 0.7f, 0.1f, 0.6f, 0.6f, 0.45f, 0.6f); DV(p, 6, DT_FX, 2, 0.7f, 0.2f, 0.6f, 0.6f, 0.4f, 0.5f); DV(p, 7, DT_FX, 0, 0.8f, 0.2f, 0.6f, 0.6f, 0.35f, 0.5f); break;
  case 14: /* NOISE: all noise colours */
    DV(p, 1, DT_SNARE, 1, 0.5f, 0.5f, 0.7f, 0.6f, 0.55f, 0.5f); DV(p, 3, DT_HAT, 2, 0.45f, 0.5f, 0.7f, 0.5f, 0.35f, 0.65f);
    DV(p, 4, DT_CLAP, 2, 0.5f, 0.55f, 0.7f, 0.5f, 0.5f, 0.5f); DV(p, 7, DT_FX, 1, 0.5f, 0.6f, 0.6f, 0.5f, 0.4f, 0.5f); break;
  case 15: /* WOOD: clicks and blocks */
    DV(p, 1, DT_RIM, 2, 0.45f, 0.3f, 0.4f, 0.6f, 0.6f, 0.5f); DV(p, 2, DT_RIM, 1, 0.6f, 0.15f, 0.5f, 0.6f, 0.45f, 0.35f);
    DV(p, 4, DT_RIM, 2, 0.6f, 0.25f, 0.5f, 0.6f, 0.5f, 0.65f); DV(p, 6, DT_PERC, 2, 0.5f, 0.3f, 0.4f, 0.5f, 0.45f, 0.5f); break;
  case 16: /* FACTORY: a driven kick, a gated snare, sheet metal */
    DV(p, 0, DT_KICK, 3, 0.47f, 0.42f, 0.55f, 0.6f, 0.9f, 0.5f); DV(p, 1, DT_SNARE, 3, 0.45f, 0.5f, 0.45f, 0.5f, 0.55f, 0.5f);
    DV(p, 2, DT_HAT, 4, 0.55f, 0.2f, 0.7f, 0.5f, 0.45f, 0.42f); DV(p, 3, DT_HAT, 1, 0.45f, 0.35f, 0.6f, 0.5f, 0.4f, 0.58f); DV(p, 4, DT_CLAP, 4, 0.45f, 0.4f, 0.4f, 0.5f, 0.55f, 0.5f);
    DV(p, 5, DT_RIM, 4, 0.4f, 0.4f, 0.5f, 0.5f, 0.6f, 0.35f); DV(p, 6, DT_FX, 4, 0.45f, 0.3f, 0.6f, 0.5f, 0.35f, 0.65f); DV(p, 7, DT_CYMBAL, 2, 0.45f, 0.4f, 0.6f, 0.5f, 0.35f, 0.5f); break;
  case 17: /* ELECTRO: a kick with a zap on it, snaps, a sub that falls */
    DV(p, 0, DT_KICK, 4, 0.5f, 0.45f, 0.3f, 0.6f, 0.9f, 0.5f); DV(p, 1, DT_SNARE, 0, 0.55f, 0.35f, 0.6f, 0.5f, 0.6f, 0.5f);
    DV(p, 2, DT_HAT, 4, 0.6f, 0.12f, 0.6f, 0.5f, 0.45f, 0.42f); DV(p, 3, DT_HAT, 4, 0.6f, 0.7f, 0.6f, 0.5f, 0.38f, 0.58f); DV(p, 4, DT_CLAP, 3, 0.5f, 0.4f, 0.5f, 0.5f, 0.6f, 0.5f);
    DV(p, 5, DT_TOM, 4, 0.5f, 0.45f, 0.4f, 0.5f, 0.55f, 0.35f); DV(p, 6, DT_PERC, 0, 0.5f, 0.3f, 0.5f, 0.5f, 0.5f, 0.65f); DV(p, 7, DT_FX, 3, 0.5f, 0.55f, 0.3f, 0.5f, 0.6f, 0.5f); break;
  case 18: /* CARNIVAL: shakers, claves, bongos, a cuica */
    DV(p, 0, DT_KICK, 0, 0.42f, 0.5f, 0.2f, 0.35f, 0.85f, 0.5f); DV(p, 1, DT_RIM, 3, 0.5f, 0.4f, 0.5f, 0.5f, 0.55f, 0.4f);
    DV(p, 2, DT_HAT, 3, 0.5f, 0.35f, 0.5f, 0.5f, 0.55f, 0.6f); DV(p, 3, DT_PERC, 3, 0.55f, 0.35f, 0.5f, 0.5f, 0.4f, 0.68f); DV(p, 4, DT_CLAP, 0, 0.5f, 0.4f, 0.4f, 0.5f, 0.5f, 0.5f);
    DV(p, 5, DT_TOM, 3, 0.5f, 0.4f, 0.4f, 0.5f, 0.55f, 0.35f); DV(p, 6, DT_TOM, 2, 0.5f, 0.45f, 0.5f, 0.6f, 0.55f, 0.65f); DV(p, 7, DT_PERC, 4, 0.5f, 0.4f, 0.5f, 0.5f, 0.45f, 0.45f); break;
  case 19: /* TEMPLE: a deep kick, blocks, a triangle, a gong */
    DV(p, 0, DT_KICK, 1, 0.42f, 0.4f, 0.25f, 0.3f, 0.9f, 0.5f); DV(p, 1, DT_SNARE, 4, 0.42f, 0.45f, 0.35f, 0.5f, 0.55f, 0.5f);
    DV(p, 2, DT_HAT, 3, 0.42f, 0.25f, 0.4f, 0.5f, 0.5f, 0.4f); DV(p, 3, DT_PERC, 3, 0.45f, 0.6f, 0.5f, 0.5f, 0.4f, 0.65f); DV(p, 4, DT_RIM, 4, 0.5f, 0.4f, 0.5f, 0.5f, 0.55f, 0.6f);
    DV(p, 5, DT_TOM, 0, 0.4f, 0.5f, 0.3f, 0.5f, 0.6f, 0.35f); DV(p, 6, DT_RIM, 2, 0.4f, 0.35f, 0.5f, 0.5f, 0.55f, 0.4f); DV(p, 7, DT_CYMBAL, 4, 0.5f, 0.6f, 0.4f, 0.5f, 0.45f, 0.5f); break;
  }
  for (int r = 0; r < NROW; r++) { float *q = p + r * DSLOTS; q[DK_LEVEL] *= drum_even(q[DK_TYPE], q[DK_MODEL]); }
}
#undef DV
float KITS[NKIT][64];
void kits_init(void) { static float tmp[NP]; for (int k = 0; k < NKIT; k++) { kit_fill(tmp, k); for (int i = 0; i < 64; i++) KITS[k][i] = tmp[i]; } }
void kit_apply(int t, int k)
{
  float *p = SONG.trk[t].p;
  float kb = p[DK_KITB], m = p[DK_MORPH], vm = p[DK_VMORPH], rm = p[DK_RMORPH];   /* the morph stays with the track */
  kit_fill(p, k);
  p[DK_KITB] = kb; p[DK_MORPH] = m; p[DK_VMORPH] = vm; p[DK_RMORPH] = rm;
}

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
/* ---- clips from strings -------------------------------------------------------------------------------------------- */
/* x = hit, X = accent, o = soft, - = hold the previous longer, 2..8 = that many repeats, ? = half the time, . = rest */
static void row_set(int t, int c, int r, int note, int rate, const char *s)
{
  clip_t *cl = &SONG.clip[t][c];
  int n = slen(s), last = -1;
  if (n > NSTEP) n = NSTEP;
  cl->row[r].a = r_pack_a(n, rate, DIR_FWD, 0);
  cl->row[r].b = r_pack_b(note, 0, 0, 0);
  for (int i = 0; i < n; i++) {
    char ch = s[i];
    step_t *st = &cl->st[r][i];
    st->a = st->b = st->c = 0;
    if (ch == '.') continue;
    if (ch == '-') { if (last >= 0) { step_t *p = &cl->st[r][last]; int len = S_LEN(*p) ? S_LEN(*p) : 16;
        if (len + 16 < S_TIE - 15) p->a = s_pack_a(S_VEL(*p), len + 16, S_OFF(*p), S_REP(*p), S_RAMP(*p));
        else { p->a = s_pack_a(S_VEL(*p), S_TIE, S_OFF(*p), S_REP(*p), S_RAMP(*p)); st->a = s_pack_a(S_VEL(*p), 0, 0, 1, 0); st->b = p->b; last = i; } }
      continue; }   /* past fifteen steps a long note goes on tied: the same note again, merged into one */
    int vel = ch == 'X' ? 124 : ch == 'o' ? 64 : 100, rep = (ch >= '2' && ch <= '8') ? ch - '0' : 1, ch100 = ch == '?' ? 50 : 100;
    st->a = s_pack_a(vel, 0, 0, rep, rep > 1 ? -3 : 0);
    st->b = s_pack_b(0, ch100, C_ALWAYS, 0);
    last = i;
  }
  /* held to the end of the row: tied over into whatever comes next, when the row starts on its first step */
  if (n > 0 && s[n - 1] == '-' && last >= 0 && S_VEL(cl->st[r][0])) { step_t *p = &cl->st[r][last]; p->a = s_pack_a(S_VEL(*p), S_TIE, S_OFF(*p), S_REP(*p), S_RAMP(*p)); }
  cl->used = 1;
  if ((uint32_t)n > cl->length) cl->length = (uint32_t)n;
}
static void clip_clear(int t, int c)
{
  clip_t *cl = &SONG.clip[t][c];
  for (int r = 0; r < NROW; r++) { cl->row[r].a = r_pack_a(16, RT_16, DIR_FWD, 0); cl->row[r].b = r_pack_b(60 + r, 0, 0, 0); for (int i = 0; i < NSTEP; i++) cl->st[r][i].a = cl->st[r][i].b = cl->st[r][i].c = 0; }
  cl->used = 0; cl->length = 16;
}
static void step_mod(int t, int c, int r, int i, int pitch, int chance, int cond, int dev)
{
  step_t *s = &SONG.clip[t][c].st[r][i];
  s->b = s_pack_b(pitch, chance, cond, dev);
}

/* a melodic clip from a degree string: one row per distinct degree. chars '0'-'9' 'a'-'e' = degrees 0..14, '.' rest,
   '-' hold, upper case letters A-E... no: '^' accent the next note */
static void mel_clip(int t, int c, int base, int scale, int key, int rate, const char *s)
{
  clip_t *cl = &SONG.clip[t][c];
  int n = slen(s), rows = 0, deg_of_row[NROW], last_r = -1, last_i = -1, acc = 0, steps = 0;
  for (int i = 0; i < n; i++) if (s[i] != '^') steps++;
  for (int r = 0; r < NROW; r++) deg_of_row[r] = -99;
  int i2 = 0;
  for (int i = 0; i < n; i++) {
    char ch = s[i];
    if (ch == '^') { acc = 1; continue; }
    if (ch == '.') { i2++; continue; }
    if (ch == '-') { if (last_r >= 0) { step_t *p = &cl->st[last_r][last_i]; int len = S_LEN(*p) ? S_LEN(*p) : 16;
        if (len + 16 < S_TIE - 15) p->a = s_pack_a(S_VEL(*p), len + 16, 0, 1, 0);
        else { p->a = s_pack_a(S_VEL(*p), S_TIE, 0, 1, 0); cl->st[last_r][i2].a = s_pack_a(S_VEL(*p), 0, 0, 1, 0); cl->st[last_r][i2].b = p->b; last_i = i2; } }
      i2++; continue; }
    int d = (ch >= '0' && ch <= '9') ? ch - '0' : 10 + ch - 'a';
    int r = -1;
    for (int k = 0; k < rows; k++) if (deg_of_row[k] == d) r = k;
    if (r < 0 && rows < NROW) { r = rows++; deg_of_row[r] = d; cl->row[r].a = r_pack_a(steps, rate, DIR_FWD, 0); cl->row[r].b = r_pack_b(scale_note(scale, key, d, base), 0, 0, 0); }
    if (r < 0) { i2++; continue; }
    cl->st[r][i2].a = s_pack_a(acc ? 124 : 96, 0, 0, 1, 0);
    cl->st[r][i2].b = s_pack_b(0, 100, C_ALWAYS, 0);
    last_r = r; last_i = i2; acc = 0; i2++;
  }
  for (int r = rows; r < NROW; r++) cl->row[r].a = r_pack_a(steps, rate, DIR_FWD, 0);
  /* a note held to the end of the clip ties over into whatever comes next, when its row starts on the first step */
  if (n > 0 && s[n - 1] == '-' && last_r >= 0 && S_VEL(cl->st[last_r][0])) { step_t *p = &cl->st[last_r][last_i]; p->a = s_pack_a(S_VEL(*p), S_TIE, 0, 1, 0); }
  cl->used = 1; cl->length = (uint32_t)steps;
}

/* ---- the demo projects ------------------------------------------------------------------------------------------------ */

static void song_base(float bpm, int key, int scale)
{
  for (int i = 0; i < (int)sizeof SONG / 4; i++) ((uint32_t *)&SONG)[i] = 0;
  SONG.magic = SONG_MAGIC; SONG.version = SONG_VERSION;
  SONG.bpm = bpm; SONG.swing = 0; SONG.key = (uint32_t)key; SONG.scale = (uint32_t)scale;
  for (int t = 0; t < NT; t++) {
    track_t *tr = &SONG.trk[t];
    tr->level = 0.8f; tr->pan = 0; tr->send_dly = 0; tr->send_rev = 0;
    for (int k = 0; k < 2; k++) for (int i = 0; i < 16; i++) tr->lfo_draw[k][i] = 0.5f + 0.5f * vd_sin((float)i / 16.0f);
    for (int c = 0; c < NCLIP; c++) clip_clear(t, c);
  }
  float *M = SONG.master;
  M[M_DLY_TIME] = 1.0f / 3; M[M_DLY_FB] = 0.45f; M[M_REV_SIZE] = 0.6f; M[M_REV_DAMP] = 0.5f; M[M_GATE_DEPTH] = 0.9f;
  M[M_WIDE] = 0.25f; M[M_PUSH] = 0.2f; M[M_DRIVE] = 0.2f; M[M_FREEZE_SIZE] = 0.4f; M[M_TWIST_SIZE] = 0.45f; M[M_LEVEL] = 0.8f;
  /* the gate curves: chops, pumps, triplets, stutters */
  for (int g = 0; g < NGATE; g++) for (int i = 0; i < GATE_N; i++) {
    int v = 255;
    switch (g) {
    case 0: v = (i & 1) ? 0 : 255; break;
    case 1: v = (i % 8) * 36; break;
    case 2: v = (i % 4 == 3) ? 0 : 255; break;
    case 3: v = (i % 3 == 2) ? 0 : 255; break;
    case 4: v = (i % 8 < 5) ? 255 : 0; break;
    case 5: v = (i < 16) ? 255 : ((i & 1) ? 0 : 255); break;
    case 6: v = 255 - (i % 4) * 60; break;
    case 7: v = ((i * 5) % 7 < 3) ? 255 : 0; break;
    case 8: v = (i % 16 < 2 || (i % 16 > 5 && i % 16 < 8) || i % 16 == 11) ? 255 : 20; break;
    case 9: v = (i & 2) ? 255 : 60; break;
    case 10: v = (int)(127.0f + 127.0f * vd_sin((float)i / 8.0f)); break;
    case 11: v = (i % 6 < 2) ? 255 : 0; break;
    case 12: v = (i > 24) ? ((i & 1) ? 0 : 255) : 255; break;
    case 13: v = (i % 4 == 0) ? 0 : 255; break;
    case 14: v = (i % 8) < 6 ? 220 : 0; break;
    default: v = ((i * 7 + 3) % 5 < 3) ? 255 : 0;
    }
    SONG.gate[g][i] = (uint8_t)clampi(v, 0, 255);
  }
  SONG.gate_sel[0] = 0; SONG.gate_sel[1] = 1; SONG.gate_sel[2] = 3; SONG.gate_sel[3] = 8;
  for (int s = 0; s < NCLIP; s++) SONG.scene_follow[s] = 0;
}

static void name_tracks(void)
{
  for (int t = 0; t < NT; t++) {
    const char *n = ENGINE_NAMES[SONG.trk[t].engine];
    int i = 0; for (; n[i] && i < 11; i++) SONG.trk[t].name[i] = n[i];
    SONG.trk[t].name[i] = 0;
  }
}


/* ---- demo helpers ------------------------------------------------------------------------------------------------ */
static void nm(int t, const char *n) { int i = 0; for (; n[i] && i < 11; i++) SONG.trk[t].name[i] = n[i]; SONG.trk[t].name[i] = 0; }
/* clip automation: lane k of clip c moves slot from a to b over the clip's sixteenths (curve 1 = straight, 2 = slow start) */
static void aut_ramp(int t, int c, int k, int slot, float a, float b, int len, int curve)
{
  clip_t *cl = &SONG.clip[t][c]; cl->aut_slot[k] = (uint32_t)slot + 1;
  for (int i = 0; i < len && i < NSTEP; i++) { float x = (float)i / (float)(len > 1 ? len - 1 : 1); if (curve == 2) x *= x;
    cl->aut[k][i] = (uint8_t)(1 + (int)(clampf(a + (b - a) * x, 0, 1) * 254.0f)); }
}
/* a wave: slot swings between a and b, period sixteenths, over len */
static void aut_wave(int t, int c, int k, int slot, float a, float b, int period, int len)
{
  clip_t *cl = &SONG.clip[t][c]; cl->aut_slot[k] = (uint32_t)slot + 1;
  for (int i = 0; i < len && i < NSTEP; i++) { float x = 0.5f + 0.5f * vd_sin((float)i / (float)period);
    cl->aut[k][i] = (uint8_t)(1 + (int)(clampf(a + (b - a) * x, 0, 1) * 254.0f)); }
}
static void fx_set(int t, int slot, int type, float a, float b, float c, float d)
{ fxslot_t *f = &SONG.trk[t].fx[slot]; f->type = (uint32_t)type; f->p[0] = a; f->p[1] = b; f->p[2] = c; f->p[3] = d; }
static void follow(int s, int next, int bars) { SONG.scene_follow[s] = (uint32_t)(next + 1) | (uint32_t)bars << 8; }
static void lv(const float *l) { for (int t = 0; t < NT; t++) SONG.trk[t].level = l[t]; }

/* a track in one line: engine, preset (-1 none), level, delay and space sends, name */
static void tk(int t, int eng, int pre, float lvl, float dly, float rev, const char *name)
{
  track_engine(t, eng); if (pre >= 0) preset_apply(t, pre);
  SONG.trk[t].level = lvl; SONG.trk[t].send_dly = dly; SONG.trk[t].send_rev = rev; nm(t, name);
}
static void kit(int t, int k, float lvl, const char *name) { track_engine(t, E_DRUM); kit_apply(t, k);
  for (int r = 0; r < NROW; r++) { float *q = SONG.trk[t].p + r * DSLOTS; q[DK_LEVEL] /= drum_even(q[DK_TYPE], q[DK_MODEL]); }      /* the demos were mixed with these as loud as they are */
  SONG.trk[t].level = lvl; nm(t, name); }
/* MIND: a style, each chord this long, and how each track follows (a string of 8: . off, m move, c chord, b bass) */
static void mind(int style, int len, const char *fol)
{
  mind_style(style); mind_set(1, len, MIND_N);
  for (int t = 0; t < NT; t++) SONG.trk[t].spare[0] = fol[t] == 'm' ? MF_MOVE : fol[t] == 'c' ? MF_CHORD : fol[t] == 'b' ? MF_BASS : MF_OFF;
}
static void chain(int a, int b, int c, int d) { follow(0, 1, a); follow(1, 2, b); follow(2, 3, c); follow(3, 1, d); }

/* the tricks lane (lane 1) of a clip: codes as tools.c rec_trick */
static void tricks_lane(int t, int c, const uint8_t *code, int n)
{
  clip_t *cl = &SONG.clip[t][c]; cl->aut_slot[1] = AUT_TRICKS + 1;
  for (int i = 0; i < NSTEP; i++) cl->aut[1][i] = (uint8_t)(i < n ? code[i] : 1);
  cl->used = 1;
}
/* MIND with these chords (degrees as digits), each len long, and how each track follows (. m c b) */
static void mind_chords(int len, const char *degs, int colour, const char *fol)
{
  int n = slen(degs); mind_set(1, len, n);
  for (int i = 0; i < n; i++) MIND_CH(i) = (uint32_t)(degs[i] - '0') | (uint32_t)colour << 8;
  for (int t = 0; t < NT; t++) SONG.trk[t].spare[0] = fol[t] == 'm' ? MF_MOVE : fol[t] == 'c' ? MF_CHORD : fol[t] == 'b' ? MF_BASS : MF_OFF;
}
/* intro 8, groove 8, build 8, drop 16, break 8, build 8, drop 16, twist 8, then the groove again */
static void arrange(void)
{
  static const int BARS[8] = { 8, 8, 8, 16, 8, 8, 16, 8 };
  for (int s = 0; s < 8; s++) { follow(s, s == 7 ? 1 : s + 1, BARS[s]); SONG.scene_follow[s] |= 1u << 16; }
}
/* a demo's own arrangement: n scenes of these many bars, then back to scene loop */
static void arrange_n(const int *b, int n, int loop)
{
  for (int s = 0; s < n; s++) { follow(s, s == n - 1 ? loop : s + 1, b[s]); SONG.scene_follow[s] |= 1u << 16; }
}
/* notes of a row: chance, condition, velocity deviation, offset, for every `every`-th note from note `from` (-1 keeps what is there) */
static void st_mod(int t, int c, int r, int from, int every, int chance, int cond, int dev, int off)
{
  clip_t *cl = &SONG.clip[t][c]; int k = -1;
  for (int s = 0; s < NSTEP; s++) { step_t *x = &cl->st[r][s]; if (!S_VEL(*x)) continue;
    if (++k < from || (k - from) % (every > 0 ? every : 1)) continue;
    x->b = s_pack_b(S_PITCH(*x), chance >= 0 ? chance : S_CHANCE(*x), cond >= 0 ? cond : S_COND(*x), dev >= 0 ? dev : S_DEV(*x));
    if (off != -99) x->a = s_pack_a(S_VEL(*x), S_LEN(*x), off, S_REP(*x), S_RAMP(*x)); }
}
/* a row: rate, direction, swing, group (-1 keeps) */
static void row_mod(int t, int c, int r, int rate, int dir, int swing, int group)
{
  row_t *w = &SONG.clip[t][c].row[r];
  w->a = r_pack_a(R_LEN(*w), rate >= 0 ? rate : R_RATE(*w), dir >= 0 ? dir : R_DIR(*w), swing >= 0 ? swing : R_SWING(*w));
  w->b = r_pack_b(R_NOTE(*w), R_MUTE(*w), R_SOLO(*w), group >= 0 ? group : R_GROUP(*w));
}
static void lfo_fade(int t, int a, int b) { SONG.trk[t].spare[1] = (uint32_t)clampi(a, 0, 255) | (uint32_t)clampi(b, 0, 255) << 8; }
static void gates(int a, int b, int c, int d) { SONG.gate_sel[0] = (uint32_t)a; SONG.gate_sel[1] = (uint32_t)b; SONG.gate_sel[2] = (uint32_t)c; SONG.gate_sel[3] = (uint32_t)d; }
/* the notes of a row take these conditions in turn */
static void st_conds(int t, int c, int r, const uint8_t *cs, int n)
{
  clip_t *cl = &SONG.clip[t][c]; int k = 0;
  for (int s = 0; s < NSTEP; s++) { step_t *x = &cl->st[r][s]; if (!S_VEL(*x)) continue;
    x->b = s_pack_b(S_PITCH(*x), S_CHANCE(*x), cs[k++ % n], S_DEV(*x)); }
}
/* a lock on every `every`-th note of a row, from note `from` */
static void lock_notes(int t, int c, int r, int from, int every, int slot, float v)
{
  clip_t *cl = &SONG.clip[t][c]; int k = 0;
  for (int s = 0; s < NSTEP; s++) { if (!S_VEL(cl->st[r][s])) continue;
    if (k >= from && (k - from) % every == 0) lock_set(t, c, r, s, slot, v); k++; }
}
static void mind_label(int st) { MIND_CFG = (MIND_CFG & ~(15u << 16)) | (uint32_t)st << 16; }
/* an insert with its own defaults */
static void fx_def(int t, int slot, int type) { fx_set(t, slot, type, FX_DEF[type][0], FX_DEF[type][1], FX_DEF[type][2], FX_DEF[type][3]); }
#include "demos.inc"

void demo_build(int i) { DEMO_FN[i % NDEMO](); SONG_DEMO = 1; }
void song_default(void) { demo_build(0); }
/* a new song: the first demo's sounds and mix, every clip empty, no scene following */
void song_new(void)
{
  demo_build(0);
  for (int t = 0; t < NT; t++) for (int c = 0; c < NCLIP; c++) {
    clip_t *cl = &SONG.clip[t][c]; for (int i = 0; i < (int)sizeof *cl / 4; i++) ((uint32_t *)cl)[i] = 0; clip_clear(t, c);
    if (SONG.trk[t].engine != E_DRUM && SONG.trk[t].engine != E_OBJ) {        /* the rows: the scale's notes, low to high */
      int base = SONG.trk[t].engine == E_BASS ? 36 : 48;
      for (int r = 0; r < NROW; r++) cl->row[r].b = r_pack_b(scale_note((int)SONG.scale, (int)SONG.key, r, base), 0, 0, 0); } }
  for (int s = 0; s < NCLIP; s++) SONG.scene_follow[s] = 1u << 16;             /* a scene sounds as its row looks: a track without a clip there stops */
  for (int i = 36; i <= 39; i++) SONG.spare[i] = 0;                            /* no name, no drawn gates, the scenes' own names */
  SONG.spare[51] = SONG.spare[52] = 0; SONG_DEMO = 0;
  mind_style(1); mind_set(0, 2, MIND_N);                                       /* the chord brain off: what you write plays as written. How the tracks would follow stays */
  SONG.swing = 0;
  static const char *const NM[NT] = { "DRUMS", "BASS", "LEAD", "VOICE", "SITAR", "PAD", "FX", "PERC" };          /* what each is for, not the demo's names */
  for (int t = 0; t < NT; t++) { int i = 0; for (; NM[t][i]; i++) SONG.trk[t].name[i] = NM[t][i]; for (; i < (int)sizeof SONG.trk[t].name; i++) SONG.trk[t].name[i] = 0; }
}
