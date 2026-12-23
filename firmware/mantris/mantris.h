/* MANTRIS - a groovebox for VIBE FM. MIT License, see LICENSE.
   The shared model: the song (tracks, clips, rows, steps), what the control flow asks the audio flow for, and what the
   audio flow tells the picture. Two flows (VIBE_PARALLEL_AUDIO): every shared value is 32 bits with one writer. */
#ifndef MANTRIS_H
#define MANTRIS_H
#include "vibe.h"
#include "vibe_dsp.h"
#include "vibe_gfx.h"
/* lines: the SDK's vg_line walks the whole box around a line, so a long diagonal costs the whole screen.
   Every line here goes through line_fast (cat.c): cut to the picture, then drawn in short pieces */
void line_fast(float x0, float y0, float x1, float y1, float wd, uint32_t c);
void line_area(int w, int h);                              /* the size of what is drawn now */
#define vg_line(x0, y0, x1, y1, wd, c) line_fast(x0, y0, x1, y1, wd, c)
/* see-through boxes: the SDK's vg_rect_a blends each pixel in floats; rect_fast does it in integers on the picture drawn now */
void draw_target(uint16_t *fb, int w, int h);
void rect_fast(int x, int y, int w, int h, uint32_t c, float a);
#define vg_rect_a(x, y, w, h, c, a) rect_fast(x, y, w, h, c, a)

#define NT 8          /* tracks */
#define NCLIP 8       /* clips per track = scenes */
#define NROW 8        /* rows per clip: a drum sound each, or a pitch each */
#define NSTEP 128     /* steps per row at most */
#define NP 80         /* sound parameters per track, all 0..1 */
#define NFX 3         /* insert slots per track */
#define NGATE 16      /* gate curves */
#define GATE_N 32     /* points per curve (a bar) */
#define PPQ 96        /* sequencer ticks per quarter */

/* ---- engines -------------------------------------------------------------------------------------------------- */
enum { E_DRUM, E_BASS, E_WAVE, E_SAW7, E_FM4, E_VOICE, E_PLUCK, E_PAD, E_GRAIN, E_OBJ,
       E_SWARM, E_ORBIT, E_RAIN, E_INSECT, E_BOW, E_BLOW, E_CHAOS, E_BYTE,
       E_KEYS, E_ORGAN, E_STRINGS, E_CHIP, E_METAL, E_CHOP, E_CANVAS, E_COMPASS, E_COUNT };
extern const char *const ENGINE_NAMES[E_COUNT];

/* ---- a step: three words. All zero = empty --------------------------------------------------------------------- */
typedef struct { uint32_t a, b, c; } step_t;
/* a: velocity 0..127 (0 = off) | length (1/16 step units, 0 = one step) <<8 | offset (int8, 1/64 step) <<16 |
      repeat <<24 (low nibble: repeats - 1, high nibble: velocity ramp, signed -8..7)
   b: pitch (int8 semitones above the row's note) | 100 - chance <<8 | condition <<16 | velocity deviation <<24
   c: parameter lock: slot + 1 (0 = none) | value 0..65535 <<16 */
#define S_VEL(s)    ((int)((s).a & 0x7F))
#define S_LEN(s)    ((int)((s).a >> 8 & 0xFF))
#define S_TIE       255          /* the longest length: held until the row's next note */
#define S_OFF(s)    ((int)(int8_t)((s).a >> 16 & 0xFF))
#define S_REP(s)    ((int)((s).a >> 24 & 0x0F) + 1)
#define S_RAMP(s)   ((int)((int32_t)((s).a) >> 28))
#define S_PITCH(s)  ((int)(int8_t)((s).b & 0xFF))
#define S_CHANCE(s) (100 - (int)((s).b >> 8 & 0xFF))
#define S_COND(s)   ((int)((s).b >> 16 & 0xFF))
#define S_DEV(s)    ((int)((s).b >> 24 & 0xFF))
#define S_LOCKP(s)  ((int)((s).c & 0xFF))
#define S_LOCKV(s)  ((float)((s).c >> 16) * (1.0f / 65535.0f))
uint32_t s_pack_a(int vel, int len, int off, int rep, int ramp);
/* parameter locks: up to NLK per step, the first in the step's c word, the rest in the clip's pool */
#define NLK 4
#define NXL 48
#define LOCK_REF(c, r, s) (0x80000000u | (uint32_t)(c) << 16 | (uint32_t)(r) << 8 | (uint32_t)(s))
struct clip_s;
int step_locks(int t, uint32_t ref, int *slot, float *val);          /* -> how many */
int lock_set(int t, int c, int r, int s, int slot, float v);        /* 0 = no room */
void lock_clear(int t, int c, int r, int s);                         /* all of the step's */
int lock_find(int t, int c, int r, int s, int slot, float *v);
uint32_t s_pack_b(int pitch, int chance, int cond, int dev);

/* trig conditions */
enum { C_ALWAYS, C_1_2, C_2_2, C_1_3, C_2_3, C_3_3, C_1_4, C_2_4, C_3_4, C_4_4, C_FILL, C_NOFILL, C_FIRST, C_NOFIRST,
       C_PREV, C_NOPREV, C_COUNT };
extern const char *const COND_NAMES[C_COUNT];

/* ---- a row ---------------------------------------------------------------------------------------------------- */
typedef struct { uint32_t a, b; } row_t;
/* a: steps - 1 (0..127) | rate <<8 | direction <<16 | swing 0..100 <<24
   b: note (MIDI; drums: unused) | flags <<8 (1 mute, 2 solo) | probability group <<16 (0 = play all, 1..3 = play one) */
#define R_LEN(r)   ((int)((r).a & 0x7F) + 1)
#define R_RATE(r)  ((int)((r).a >> 8 & 0xFF))
#define R_DIR(r)   ((int)((r).a >> 16 & 0xFF))
#define R_SWING(r) ((int)((r).a >> 24 & 0xFF))
#define R_NOTE(r)  ((int)((r).b & 0x7F))
#define R_MUTE(r)  ((int)((r).b >> 8 & 1))
#define R_SOLO(r)  ((int)((r).b >> 9 & 1))
#define R_GROUP(r) ((int)((r).b >> 16 & 3))
enum { RT_32, RT_16T, RT_16, RT_8T, RT_8, RT_4T, RT_4, RT_2, RT_1, RT_COUNT };
enum { DIR_FWD, DIR_BACK, DIR_PING, DIR_RAND, DIR_PEND, DIR_WALK, DIR_COUNT };
extern const int RATE_TICKS[RT_COUNT];
extern const char *const RATE_NAMES[RT_COUNT], *const DIR_NAMES[DIR_COUNT];
uint32_t r_pack_a(int len, int rate, int dir, int swing);
uint32_t r_pack_b(int note, int mute, int solo, int group);

typedef struct {
  row_t row[NROW];
  step_t st[NROW][NSTEP];
  uint32_t used;                /* 1 = the clip has something (a pad shows it) */
  uint32_t length;              /* steps shown (the longest row), 1..128 */
  uint32_t aut_slot[2];         /* clip automation: two lanes, each a sound slot + 1 (0 = none) */
  uint8_t aut[2][NSTEP];        /* per sixteenth of the clip: 0 = no value, 1..255 = 0..1 */
  uint32_t xl[NXL];             /* more parameter locks: row <<29 | step <<22 | slot <<15 | value (15 bits); 0 = free */
} clip_t;

/* ---- a track --------------------------------------------------------------------------------------------------- */
enum { FX_OFF, FX_DIST, FX_CRUSH, FX_EQ, FX_CHORUS, FX_PHASER, FX_FLANGER, FX_SHIFT, FX_COMP, FX_DELAY, FX_FREEZE,
       FX_TWIST, FX_GATE, FX_WIDE, FX_PUSH, FX_SPACE, FX_PUMP, FX_RESONATE, FX_MOTION, FX_COSMOS,
       FX_TRANSIENT, FX_TAPE, FX_LOSSY, FX_SPIRAL, FX_GRIND, FX_GRAINS, FX_VOWEL, FX_TREMOLO, FX_AMP, FX_BLUR, FX_CATCH, FX_RUMBLE, FX_SPRING, FX_COUNT };
extern const char *const FX_NAMES[FX_COUNT];
typedef struct { uint32_t type; float p[4]; } fxslot_t;

typedef struct {
  uint32_t engine;
  float p[NP];                  /* the sound, 0..1 each (meaning: synth.h / drum.h slots) */
  fxslot_t fx[NFX];
  float level, pan, send_dly, send_rev;
  uint32_t mute, solo;
  float lfo_draw[2][16];        /* the drawn LFO shapes */
  char name[12];
  uint32_t spare[8];
} track_t;

/* ---- the song --------------------------------------------------------------------------------------------------- */
#define SONG_MAGIC 0x3354524Du  /* "MRT3" */
#define SONG_VERSION 7         /* 4: 29 wave tables (were 25); 5: TWIST, GATE, MOTION choices; 6: the macros' own targets; 7: twenty kits (were 16) */
typedef struct {
  uint32_t magic, version;
  float bpm, swing;
  uint32_t key, scale;
  track_t trk[NT];
  clip_t clip[NT][NCLIP];
  uint32_t scene_follow[NCLIP];  /* low byte: next scene + 1 (0 = stay), next byte: after this many bars, bit 16: stop the tracks without a clip */
  float master[16];              /* master FX: see enum MASTER */
  uint8_t gate[NGATE][GATE_N];
  uint32_t gate_sel[4];
  uint32_t spare[60];             /* [0..7]: the drawn wave table, 32 points of 8 bits (all 0 = never drawn) */
} song_t;
#define SONG_WAVE ((uint8_t *)&SONG.spare[0])
/* tuning: spare[8] = which, spare[9] = the whole song's offset in cents (signed); both 0 in older songs = equal, A 440 */
#define NTUNE 8
#define SONG_TUNE (SONG.spare[8])
#define SONG_CENTS (SONG.spare[9])
/* the meter: spare[50], an index into METER_16 (0 in older songs = 4/4) */
#define SONG_METER (SONG.spare[50])
/* scene names: spare[51..52], a byte each: 0 = the scene's own name (INTRO, GROOVE ...), else 1 + an index into SCENE_NAMES */
#define NSCN 32
extern const char *const SCENE_NAMES[NSCN];
#define SONG_SCN ((uint8_t *)&SONG.spare[51])
/* the song's name: spare[36..38], 11 letters and a 0 (all 0 in older songs: no name). spare[39]: the gate curves drawn by hand, a bit each */
#define SONG_NAME ((char *)&SONG.spare[36])
#define SONG_GDRAWN (SONG.spare[39])
/* how the song falls into a drop: spare[53]. 0 BOOM (a beat of nothing, a sub boom), CUT, SWEEP, DEEP, NONE */
#define SONG_DROP (SONG.spare[53])
#define SONG_CHANGED (SONG.spare[55])       /* 1: changed since it was saved there */
#define SONG_DEMO (SONG.spare[56])          /* 1: one of the demos, as it came (0 in a new song) */
#define SONG_SLOT (SONG.spare[54])          /* the slot it was saved in or opened from, 1-8; 0: none yet */
#define NDROP 5
const char *scene_name(int i);
#define NMETER 7
extern const int METER_16[NMETER];
extern const char *const METER_NAMES[NMETER];
int bar16(void);
extern const char *const TUNE_NAMES[NTUNE];
extern const float TUNE_C[NTUNE][12];
void wave_rebuild(void);
extern volatile int WAVE_DIRTY;  /* set: the drawing flow rebuilds the DRAWN table soon */         /* the DRAWN table from SONG_WAVE (drawing / control flow, never audio) */
enum { M_DLY_TIME, M_DLY_FB, M_REV_SIZE, M_REV_DAMP, M_GATE_DEPTH, M_WIDE, M_PUSH, M_DRIVE, M_FREEZE_SIZE, M_TWIST_SIZE,
       M_LEVEL, M_COUNT };
extern song_t SONG;
/* a synth sound's loudness trim: slot 74 (SL_LEVEL), 0 = 1, else 2^((v - 0.5) * 8); objects use the slot as their level */
static inline float track_trim(const track_t *tr)
{
  float v = tr->p[74];
  if (tr->engine == E_DRUM || tr->engine == E_OBJ || v <= 0.0f) return 1.0f;
  return vd_exp2((v - 0.5f) * 8.0f);
}             /* control writes, audio reads */
static inline float tuned(float n)                 /* a note, bent by the tuning around the song's key (any flow, reads only) */
{
  int pc = ((int)(n + 0.5f) - (int)SONG.key + 1200) % 12; uint32_t k = SONG_TUNE < NTUNE ? SONG_TUNE : 0;
  return n + TUNE_C[k][pc] + (float)(int32_t)SONG_CENTS * 0.01f;
}

/* ---- scales --------------------------------------------------------------------------------------------------- */
#define NSCALE 24
extern const char *const SCALE_NAMES[NSCALE];
extern const char *const KEY_NAMES[12];
int scale_note(int scale, int key, int degree, int base);     /* a degree in the scale -> MIDI note above base */
int scale_fold(int scale, int key, int note);
const uint8_t *scale_tab(int scale);                          /* the count, then semitones from the key */                 /* the nearest note in the scale */

/* ---- control -> audio ---------------------------------------------------------------------------------------------- */
typedef struct {
  volatile uint32_t play;        /* odd = play, even = stop (counter, control writes) */
  volatile uint32_t clip_req[NT];/* (seq << 8) | (clip + 1), 0 clip = stop the track, CLIP_STAY = forget what waits */
  volatile uint32_t join_req[NT];/* (seq << 8) | (clip + 1): a silent track starts this clip at once, in step with the scene */
  volatile uint32_t scene_req;   /* (seq << 8) | (scene + 1) */
  volatile uint32_t fresh;       /* (seq << 8) | 1: another song is in SONG, nothing of the old one plays on; 2: opened, what it has in those places does */
  volatile uint32_t fill;        /* 1 while FILL is held */
  volatile uint32_t hold;        /* 1: the scene stays, what its LENGTH says waits (PLAY held) */
  volatile uint32_t build_req, drop_req, cancel_req, resample_req;
  volatile uint32_t trick;       /* bit per performance trick held (enum TRICK) */
  volatile float freeze_pitch;   /* semitones the frozen sound plays at (keys while FREEZE) */
  volatile uint32_t demo;        /* 1: the demo drives the tricks */
  volatile uint32_t audition;    /* (seq << 8) | track: a short preview note */
  volatile uint32_t resample;    /* (seq << 8) | track: the master into that track's grain source */
} req_t;
extern req_t REQ;
enum { TR_FREEZE, TR_FREEZE_ALL, TR_DIVE, TR_STUTTER, TR_ALT, TR_UP, TR_TALK, TR_DOWN, TR_GATE1, TR_GATE2, TR_GATE3,
       TR_GATE4, TR_LP, TR_HP, TR_REVERSE, TR_TAPESTOP, TR_COUNT };

/* live notes from the keys: single writer ring (control) -> audio */
#define QN 128
typedef struct { uint8_t track, note, vel, on; } live_note;
extern live_note LQ[QN];
extern volatile uint32_t LQ_w, LQ_r;
void live_push(int track, int note, int vel, int on);

/* ---- audio -> picture ------------------------------------------------------------------------------------------- */
#define VZN 2048
typedef struct {
  volatile int playing;
  volatile float bpm;
  volatile double tick;            /* written as two halves would tear: read with care (draw only) */
  volatile int bar, beat16;        /* bars since start, sixteenth in the bar */
  volatile int cur_clip[NT];       /* -1 none */
  volatile int row_pos[NT][NROW];  /* the step each row is on */
  volatile uint32_t hits[NT];      /* counts up per note */
  volatile uint32_t row_hits[NT][NROW];
  volatile int last_note[NT];
  volatile float env[NT];          /* each track's loudness */
  volatile float level;
  volatile float gate, build;
  volatile int build_on;
  volatile uint32_t drops;
  volatile int scene, sc_left;     /* the scene, and the bars it has left (0: it has no end) */
  volatile float cpu;              /* 0..1 of the block's time (estimate) */
  volatile float clip_start[NT];   /* the tick the playing clip started at */
  volatile float tickf;            /* the tick now, as a float (no tearing) */
  volatile uint32_t resampled;     /* counts up when a resample is done */
  float ring[VZN];                 /* the master, mono */
  float ringL[VZN], ringR[VZN];
  volatile uint32_t ring_w;
} viz_t;
extern viz_t VZ;
#define TRN 4096
extern float TRING[NT][TRN];          /* each track's own sound, mono, after mute: what the SOUND picture shows */

/* ---- modules --------------------------------------------------------------------------------------------------- */
void tables_init(float sr);
void synth_init(float sr);
void drum_init(float sr);
void fx_init(float sr);
void seq_init(float sr);
void song_default(void);
int slice_of(int t, int note);           /* a CHOP whose keys are its slices: which one (0..), else -1 */
int rec_bars(void);                      /* how many bars a recording takes at this tempo */
void track_engine(int t, int engine);      /* sets the engine and its default sound */
void engine_defaults(int t, int engine, float *p);
void song_new(void);                       /* the sounds of demo 1, nothing written */   /* only the default sound, into p */
void audio_render(const float *in, float *l, float *r, int n);

/* the sound as it plays this block: the song's values with the clip's automation (audio flow) */
extern float PCUR[NT][NP];

/* engines, called from the track's job only */
void eng_note_on(int t, int note, float vel, int row, uint32_t lock, int legato);
void eng_note_off(int t, int note, int row);
void eng_render(int t, float *L, float *R, float *K, int n);   /* adds the track; K: its kick part (drums) */
void eng_all_off(int t);
int  eng_active(int t);

/* the sound parameters each engine shows, by page */
typedef struct { const char *name; int slot; int steps; const char *const *choices; } pslot;
int engine_page(int engine, int page, const pslot **out);      /* page 0 SOUND 1 ENV 2 MOD; returns how many */
void engine_value_text(int engine, int slot, float v, char *buf);
extern const char *const SLOT_NAMES[NP];

/* presets */
typedef struct { const char *name; uint8_t engine; void (*make)(float *p); } preset_t;
int preset_count(int engine);
const char *preset_name(int engine, int i);
void preset_apply(int t, int i);
extern volatile uint32_t EVEN_REQ[NT], EVEN_DONE[NT], EVEN_ACK[NT]; extern volatile float EVEN_T[NT], EVEN_G[NT], EVEN_REF[NT];     /* audio.c: a rolled sound as loud as the last */
int preset_into(int engine, int i, float *p);      /* the preset's knobs alone, no track touched */
void preset_tone(float *p, int engine);
void macros_renew(track_t *tr, const clip_t *cl);   /* a sound from before 0.22: its untouched macros get today's targets */
void sources_follow(void);                /* control flow: GRAIN and CHOP sources follow their SOURCE choice */

/* drum kits */
#define NKIT 20
extern const char *const KIT_NAMES[NKIT];
void kit_apply(int t, int k);
void kits_init(void);                    /* the kits as numbers, for the morph (control flow, at start) */
extern float KITS[NKIT][64];

/* demo projects */
#define NDEMO 8
extern const char *const DEMO_NAMES[NDEMO];
void demo_build(int i);                    /* writes SONG */

/* shared helpers */
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float flushf(float v) { return (v > -1e-20f && v < 1e-20f) ? 0.0f : v; }
extern uint32_t TRNG[NT + 1];   /* a dice per track (the jobs never share one), the last for the master */
static inline uint32_t trand(int t) { uint32_t x = TRNG[t] ? TRNG[t] : 0x9E3779B9u + (uint32_t)t * 0x85EBCA6Bu; x ^= x << 13; x ^= x >> 17; x ^= x << 5; TRNG[t] = x; return x; }
static inline float hannf(float x) { float s = vd_sin(x * 0.5f); return s * s; }
static inline int clampi(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
#endif
