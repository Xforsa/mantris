/* MANTRIS - the control flow's state and the parameter list. MIT License. */
#ifndef MANTRIS_UI_H
#define MANTRIS_UI_H
#include "mantris.h"

enum {
  P_BPM, P_SWING, P_KEY, P_SCALE,
  P_DLY_TIME, P_DLY_FB, P_REV_SIZE, P_REV_DAMP, P_GATE_DEPTH, P_WIDE, P_PUSH, P_DRIVE, P_FREEZE_SIZE, P_TWIST_SIZE, P_LEVEL,
  P_TR0,
  P_MIX0 = P_TR0 + TR_COUNT,
  P_SELECT = P_MIX0 + NT * 4,
  P_MAC0,
  P_COUNT = P_MAC0 + NT * 4
};
extern const vibe_param PARAMS[P_COUNT];

enum { PG_SOUND, PG_ENV, PG_MOD, PG_MIX, PG_FX, PG_SEQ, PG_HOME, PG_COUNT };   /* ENV is part of the MOD key */
enum { OV_NONE, OV_FILE, OV_NAME, OV_BROWSE, OV_SAMP };                                    /* screens over a page */
enum { ST_CONT, ST_SONGS, ST_NEW, ST_DEMO, ST_HOW = ST_DEMO + NDEMO, NSTART };   /* the rows of the start screen */
typedef struct {
  int page, bank[PG_COUNT], track, row, cursor, step_page, shift, help, clips, view;
  int demo, octave, frame, tick, toast_until, builds, slot, dirty, last_touch, sel_clip, mslot, ins;
  int held_step, held_edit, pads_held[16], latched[16], trsel, rec, tool, tool_live, resampling;
  int start, start_sel, start_has;   /* the start screen: 1 the choice, 2 how to play, 3 my songs; the row; a song to go back to */
  int over, over_sel, over_arm, name_pos, browse_from;   /* the screen over the page, its pick, a press to confirm, the name typed */
  int whole;                         /* HOME: the frame is round a whole scene, and so is what the buttons do */
  int layout, half, mind, mind_sel, lab, lab_u, lab_bank;   /* LAB: open, which LAB table, which bank */                 /* pads: 0 steps / notes, 1 rows + steps, 2 slices; the eight-step window in ROWS */
  float tool_p[32][4];   /* (NTOOL <= 32) */
  char toast[48];
  int guide;                         /* a song from NEW SONG, not saved yet: HOME says what comes next */
} ui_state;
extern ui_state UI;
extern int UI_CURVE_SLOT, UI_CURVE_TRACK; extern const char *UI_CURVE_NAME;   /* the last sound knob turned: the stage draws its curve over the steps */

void ui_init(void);
void ui_start(int has);          /* the start screen; has: the last song is loaded (CONTINUE) */
void ui_event(const vibe_event *e);
void ui_before(const vibe_event *e);      /* round everything you do: what it changed can be undone */
void ui_after(const vibe_event *e);
void ui_toast(const char *s);
void ui_media(const vibe_event *e);
void param_apply(int i, float v);
void param_set(int i, float v);
void params_from_song(void);
void params_sync(void);                     /* the host's knobs as the song has them */
void audio_init(float sr);
void viz_draw(uint16_t *fb, int w, int h, int mode);
void viz_frame(void);
void stage_init(void);
void stage_tick(void);           /* the stage's memory of the sound, by its time */
void ui_play(int t, int note, int vel, int on);
void ui_trick(int k, int down);
int mac_linked(const track_t *tr, int m);   /* the matrix link a macro drives: its slot + 1, or 0 */
void mac_route(track_t *tr, int m);
void ui_take_knob(int t, int slot);         /* a macro that moves nothing gets its own target */
int ui_silent(int t);                       /* it plays, and this track has nothing to say: 1 muted, 2 no notes here */
const char *mac_target(const track_t *tr, int m);
void ui_track(int t);
const char *gate_name(int k);   /* the gate pad k (0..3): its rhythm, short */
void ui_scene(int s);           /* launch scene s, the demo stops */
void ui_clip(int t, int c);     /* one clip on or off */
int ui_plays(int t);            /* the clip heard on track t, -1: none */
int ui_want(int t);             /* what waits for the bar on track t: -1 nothing, 0 a stop, clip + 1 */
int ui_scene_on(int s);
void ui_wake(void);             /* anything touched: the demo stops */
int sig_period(int t);   /* the period of a track's sound in samples, from the sound itself */
#endif
