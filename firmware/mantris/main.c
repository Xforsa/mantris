/* MANTRIS - a groovebox for VIBE FM: the parameters, the events, saving, the demo. MIT License. */
#include "mantris.h"
#include "io.h"
#include "tables.h"
#include "synth.h"
#include "store.h"
#include "ui.h"
#include "samp.h"
#include "viz.h"
#include "objects.h"

VIBE_PARALLEL_AUDIO

static const char *const ONOFF[2] = { "OFF", "ON" };
static const char *const DLY_C[4] = { "1/8", "3/16", "1/4", "3/8" };
static const char *const TRK_C[NT] = { "1", "2", "3", "4", "5", "6", "7", "8" };

#define U(id, name, def) { id, name, 0, 1, def, "%", 0, 0 }
#define TRICK(id, name) { id, name, 0, 1, 0, "", 2, ONOFF }
#define MIXP(n) { "mix_" #n "_level", "Level " #n, 0, 1, 0.8f, "", 0, 0 }, { "mix_" #n "_pan", "Pan " #n, -1, 1, 0, "", 0, 0 }, \
                { "mix_" #n "_mute", "Mute " #n, 0, 1, 0, "", 2, ONOFF }, { "mix_" #n "_solo", "Solo " #n, 0, 1, 0, "", 2, ONOFF }
#define MACP(n) { "t" #n "_tone", "Tone " #n, 0, 1, 0, "%", 0, 0 }, { "t" #n "_dirt", "Dirt " #n, 0, 1, 0, "%", 0, 0 }, \
                { "t" #n "_motion", "Motion " #n, 0, 1, 0, "%", 0, 0 }, { "t" #n "_space", "Space " #n, 0, 1, 0, "%", 0, 0 }
const vibe_param PARAMS[P_COUNT] = {
  { "bpm", "Tempo", 60, 200, 142, "BPM", 0, 0 },
  U("swing", "Swing", 0),
  { "key", "Key", 0, 11, 4, "", 12, KEY_NAMES },
  { "scale", "Scale", 0, NSCALE - 1, 2, "", NSCALE, SCALE_NAMES },
  { "dly_time", "Delay Time", 0, 3, 1, "", 4, DLY_C },
  U("dly_fb", "Delay Feedback", 0.45f), U("rev_size", "Reverb Size", 0.6f), U("rev_damp", "Reverb Damp", 0.5f),
  U("gate_depth", "Gate Depth", 0.9f), U("wide", "Width", 0.25f), U("push", "Punch", 0.2f), U("drive", "Drive", 0.2f),
  U("freeze_size", "Freeze Grain", 0.4f), U("twist_size", "Octave Grain", 0.45f), U("level", "Master", 0.8f),
  TRICK("tr_freeze", "Freeze"), TRICK("tr_freeze_all", "Freeze All"), TRICK("tr_dive", "Dive"), TRICK("tr_stutter", "Stutter"),
  TRICK("tr_alt", "Octave Alternate"), TRICK("tr_up", "Octave Up"), TRICK("tr_talk", "Talk"), TRICK("tr_down", "Octave Down"),
  TRICK("tr_gate1", "Gate 1"), TRICK("tr_gate2", "Gate 2"), TRICK("tr_gate3", "Gate 3"), TRICK("tr_gate4", "Gate 4"),
  TRICK("tr_lp", "Low Pass"), TRICK("tr_hp", "High Pass"), TRICK("tr_reverse", "Reverse"), TRICK("tr_tapestop", "Tape Stop"),
  MIXP(1), MIXP(2), MIXP(3), MIXP(4), MIXP(5), MIXP(6), MIXP(7), MIXP(8),
  { "mix_select", "Track", 1, NT, 1, "", NT, TRK_C },
  MACP(1), MACP(2), MACP(3), MACP(4), MACP(5), MACP(6), MACP(7), MACP(8),
};

/* a parameter moved (the host, or ours): into the song */
void param_apply(int i, float v)
{
  if (i == P_BPM) SONG.bpm = clampf(v, 60, 200);
  else if (i == P_SWING) SONG.swing = v;
  else if (i == P_KEY) SONG.key = (uint32_t)clampi((int)(v + 0.5f), 0, 11);
  else if (i == P_SCALE) SONG.scale = (uint32_t)clampi((int)(v + 0.5f), 0, NSCALE - 1);
  else if (i >= P_DLY_TIME && i <= P_LEVEL) SONG.master[i - P_DLY_TIME] = i == P_DLY_TIME ? v / 3.0f : v;
  else if (i >= P_TR0 && i < P_TR0 + TR_COUNT) { uint32_t b = 1u << (i - P_TR0); REQ.trick = v > 0.5f ? (REQ.trick | b) : (REQ.trick & ~b); }
  else if (i >= P_MIX0 && i < P_MIX0 + NT * 4) {
    int t = (i - P_MIX0) / 4, k = (i - P_MIX0) % 4; track_t *tr = &SONG.trk[t];
    if (k == 0) tr->level = v; else if (k == 1) tr->pan = v; else if (k == 2) tr->mute = v > 0.5f; else tr->solo = v > 0.5f;
  }
  else if (i == P_SELECT) UI.track = clampi((int)(v + 0.5f) - 1, 0, NT - 1);
  else if (i >= P_MAC0 && i < P_MAC0 + NT * 4) { int t = (i - P_MAC0) / 4, k = (i - P_MAC0) % 4; SONG.trk[t].p[SL_MAC0 + k] = v; }
}
/* ours: tell the host too */
void param_set(int i, float v) { vibe_param_set(i, v); param_apply(i, v); }

/* after a song is loaded or built: the parameters follow the song */
void params_from_song(void) { WAVE_DIRTY = 1; LAB_DIRTY = (1 << NLAB) - 1; params_sync(); }
void params_sync(void)
{
  vibe_param_set(P_BPM, SONG.bpm); vibe_param_set(P_SWING, SONG.swing);
  vibe_param_set(P_KEY, (float)SONG.key); vibe_param_set(P_SCALE, (float)SONG.scale);
  for (int k = 0; k < M_COUNT; k++) vibe_param_set(P_DLY_TIME + k, k == 0 ? SONG.master[0] * 3.0f : SONG.master[k]);
  for (int t = 0; t < NT; t++) {
    const track_t *tr = &SONG.trk[t];
    vibe_param_set(P_MIX0 + t * 4, tr->level); vibe_param_set(P_MIX0 + t * 4 + 1, tr->pan);
    vibe_param_set(P_MIX0 + t * 4 + 2, (float)tr->mute); vibe_param_set(P_MIX0 + t * 4 + 3, (float)tr->solo);
    for (int k = 0; k < 4; k++) vibe_param_set(P_MAC0 + t * 4 + k, tr->p[SL_MAC0 + k]);
  }
}

void vibe_on_init(float sr)
{
  kits_init(); tables_init(sr); synth_init(sr); drum_init(sr); objects_init(sr); fx_init(sr); seq_init(sr); audio_init(sr);
  vibe_params(PARAMS, P_COUNT);
  vibe_extras_own(1);                                         /* knobs that can be pressed (the VIBE Box) come as buttons: ui.c, knob_push */
  ui_init();
  stage_init();
  io_init(); samp_init();
  /* the start screen: nothing plays until something is picked (the saved song waits behind CONTINUE) */
  int has = song_load(-1); if (!has) demo_build(0);
  params_from_song(); UI.demo = 0; ui_start(has); if (REQ.play & 1) REQ.play++;
}

void vibe_on_audio(const float *in, float *l, float *r, int n) { audio_render(in, l, r, n); }

void vibe_on_event(const vibe_event *e)
{
  if (e->type == VIBE_EV_PARAM) { if (e->id >= 0 && e->id < P_COUNT) param_apply(e->id, e->value); return; }
  if (e->type == VIBE_EV_SAVE) { song_save(-1); return; }
  if (e->type == VIBE_EV_STAGE) { ui_before(e); stage_event(e); ui_after(e); return; }
  if (e->type == VIBE_EV_MEDIA) { ui_media(e); return; }
  if (e->type == VIBE_EV_PEDAL) { io_pedal(e); return; }
  ui_before(e); ui_event(e); ui_after(e);
}
