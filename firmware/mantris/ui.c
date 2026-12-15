/* MANTRIS - the controls: pages, banks, the step editor, the clips, the pads, the demo. MIT License. */
#include "mantris.h"
#include "synth.h"
#include "drum.h"
#include "xeng.h"
#include "mind.h"
#include "tables.h"
#include "store.h"
#include "ui.h"
#include "seq.h"
#include "viz.h"
#include "tools.h"
#include "io.h"
#include "fx.h"
#include "objects.h"

ui_state UI;
#define HT_X 62
#define HT_W 51
#define HS_Y 102
#define HS_H 17
#define HB_Y 240
#define BR_Y 88
#define BR_H 21
#define MS_Y 230
#define SQ_X 54
#define SQ_Y 72
#define SQ_W 26
#define SQ_H 20
static int streq_(const char *a, const char *b);
static void gate_touch(int x, int y, int down);
static void draw_gates(void); static void draw_home(void); static void draw_over(void); static void draw_hint(void);
extern const char *const DIST_NAMES[6];
static const char *const PAGE_NAMES[PG_COUNT] = { "SOUND", "MOD", "MOD", "MIX", "FX", "SEQ", "HOME" };
/* the six keys K1-K6 and the tabs: HOME first. ENV and MOD share the MOD key (F1-F2 envelopes, F3-F6 LFOs, matrix, macros) */
static const int KPG[6] = { PG_HOME, PG_SEQ, PG_SOUND, PG_MOD, PG_FX, PG_MIX };
static const char *const KNAME[6] = { "HOME", "SEQ", "SOUND", "MOD", "FX", "MIX" };
static int tab_of(int pg) { if (pg == PG_ENV) pg = PG_MOD; for (int i = 0; i < 6; i++) if (KPG[i] == pg) return i; return 0; }

void ui_toast(const char *s)
{
  int i = 0;
  for (; s[i] && i < 47; i++) UI.toast[i] = s[i];
  UI.toast[i] = 0;
  UI.toast_until = UI.tick + 50;
}
static void scat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static void scpy(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; }

/* ================================================================================================================ */
/* what the encoders hold                                                                                            */
/* ================================================================================================================ */
enum { K_NONE, K_TP, K_DP, K_MAS, K_TRK, K_FX, K_STEP, K_ROW, K_TOOL, K_SONG, K_MIND, K_LAB, K_IO, K_SCENE, K_UI, K_LFOF };
enum { F_PCT, F_BIP, F_SEMI, F_CH, F_INT };
typedef struct { const char *name; uint8_t kind; uint8_t fmt; int16_t slot; uint8_t n; const char *const *ch; } ctl;
typedef struct { const char *name; ctl c[4]; } bank;

#define TP(nm, s) { nm, K_TP, F_PCT, s, 0, 0 }
#define TB(nm, s) { nm, K_TP, F_BIP, s, 0, 0 }
#define TC(nm, s, n, ch) { nm, K_TP, F_CH, s, n, ch }
#define TS(nm, s) { nm, K_TP, F_SEMI, s, 49, 0 }
#define NONE { 0, K_NONE, 0, 0, 0, 0 }

static const char *const OCT_C[7] = { "-3", "-2", "-1", "0", "+1", "+2", "+3" };
static const char *const UNI_C[7] = { "1", "2", "3", "4", "5", "6", "7" };
static const char *const RATIO_C[16] = { "0.5", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "0.25" };
static const char *const EMIT_C[4] = { "1", "2", "3", "4" };

#define B_OSC_MIX { "MIX", { TC("OCTAVE", SL_A_OCT, 7, OCT_C), TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("GLIDE", SL_GLIDE) } }
#define B_OSC_FILT { "FILTER", { TC("TYPE", SL_FTYPE, NFTYPE, FTYPE_NAMES), TP("CUTOFF", SL_CUT), TP("RESO", SL_RES), TP("DRIVE", SL_DRIVE) } }
#define B_OSC_VOICE { "VOICE", { TC("MODE", SL_VMODE, 3, VMODE_NAMES), TB("FLT ENV", SL_FENV), TP("KEY TRACK", SL_KEYTRK), TP("ACCENT", SL_ACCENT) } }
static const bank B_OSC[6] = {
  { "OSC A", { TC("TABLE", SL_A_TAB, NTAB, TABLE_NAMES), TP("POSITION", SL_A_POS), TC("WARP", SL_A_WMODE, NWARP, WARP_NAMES), TP("AMOUNT", SL_A_WARP) } },
  { "OSC B", { TC("TABLE", SL_B_TAB, NTAB, TABLE_NAMES), TP("POSITION", SL_B_POS), TP("LEVEL", SL_B_LVL), TS("SEMI", SL_B_SEMI) } },
  { "UNISON", { TC("VOICES", SL_UNI, 7, UNI_C), TP("DETUNE", SL_DETUNE), TP("BLEND", SL_BLEND), TP("SPREAD", SL_SPREAD) } },
  B_OSC_MIX, B_OSC_FILT, B_OSC_VOICE,
};
/* BASS: one saw-to-square oscillator, a saw B, no unison */
static const bank B_BASS[6] = {
  { "OSC", { TP("SHAPE", SL_A_POS), TP("LEVEL", SL_A_LVL), TC("OCTAVE", SL_A_OCT, 7, OCT_C), TP("SUB", SL_SUB) } },
  { "OSC B", { TP("LEVEL", SL_B_LVL), TS("SEMI", SL_B_SEMI), TP("FINE", SL_B_FINE), TP("NOISE", SL_NOISE) } },
  { "SLIDE", { TC("MODE", SL_VMODE, 3, VMODE_NAMES), TP("GLIDE", SL_GLIDE), TP("VELOCITY", SL_VELS), TP("RELEASE", SL_R1) } },
  B_OSC_FILT,
  { "ACID", { TB("FLT ENV", SL_FENV), TP("ENV DECAY", SL_D2), TP("ACCENT", SL_ACCENT), TP("KEY TRACK", SL_KEYTRK) } },
};
/* SAW7: stacked saws that turn square, a second oscillator, the unison */
static const bank B_SAW7[6] = {
  { "OSC", { TP("SHAPE", SL_A_POS), TP("LEVEL", SL_A_LVL), TC("OCTAVE", SL_A_OCT, 7, OCT_C), TP("SUB", SL_SUB) } },
  { "OSC B", { TP("SHAPE", SL_B_POS), TP("LEVEL", SL_B_LVL), TS("SEMI", SL_B_SEMI), TP("FINE", SL_B_FINE) } },
  { "UNISON", { TC("VOICES", SL_UNI, 7, UNI_C), TP("DETUNE", SL_DETUNE), TP("BLEND", SL_BLEND), TP("SPREAD", SL_SPREAD) } },
  { "PLAY", { TP("NOISE", SL_NOISE), TP("GLIDE", SL_GLIDE), TP("VELOCITY", SL_VELS), TP("RELEASE", SL_R1) } }, B_OSC_FILT, B_OSC_VOICE,
};
/* WAVE: F1 / F2 pressed again, the second page of the oscillator */
static const bank B_OSC2[2] = {
  { "A WARP 2", { TC("WARP 2", SL_A_W2, NWARP, WARP_NAMES), TP("AMOUNT 2", SL_A_W2A), TP("LEVEL", SL_A_LVL), TP("VELOCITY", SL_VELS) } },
  { "B WARPS", { TC("WARP", SL_B_WMODE, NWARP, WARP_NAMES), TP("AMOUNT", SL_B_WARP), TC("WARP 2", SL_B_W2, NWARP, WARP_NAMES), TP("AMOUNT 2", SL_B_W2A) } },
};
/* CLIPS: the selected row's scene, what comes after it */
static const char *SC_THEN[9] = { "STAY", "INTRO", "GROOVE", "BUILD", "DROP", "BREAK", "BUILD 2", "DROP 2", "TWIST" };   /* the names: sc_then_fill */
static void sc_then_fill(void) { for (int i = 0; i < NCLIP; i++) SC_THEN[i + 1] = scene_name(i); }
static const char *const SC_BARS[7] = { "1 BAR", "2 BARS", "4 BARS", "8 BARS", "16 BARS", "32 BARS", "64 BARS" };
static const char *const SC_EMPTY[2] = { "PLAY ON", "STOP" };
static const bank B_SCENE = { "SCENE", { { "THEN", K_SCENE, F_CH, 0, 9, (const char *const *)SC_THEN }, { "AFTER", K_SCENE, F_CH, 1, 7, SC_BARS },
  { "EMPTY TRACKS", K_SCENE, F_CH, 2, 2, SC_EMPTY }, { "NAME", K_SCENE, F_CH, 3, NSCN, SCENE_NAMES } } };
static int bars_i(int b) { int i = 0; while (i < 6 && (1 << i) < b) i++; return i; }
/* MIX: F6 again, the world outside */
static const bank B_IO = { "OUTSIDE", { { "MIDI OUT", K_IO, F_CH, IO_MIDI, NIO_MIDI, IO_MIDI_NAMES }, { "CV GATE", K_IO, F_CH, IO_CV, NT + 1, IO_CV_NAMES },
  { "PEDAL", K_IO, F_CH, IO_PEDAL, NIO_PEDAL, IO_PEDAL_NAMES }, { "OUTPUTS", K_IO, F_CH, IO_OUTS, 2, IO_OUTS_NAMES } } };
static const bank B_CVFILT;
static const bank B_SPACE2;
static const bank *alt_bank_p(int pg, int k)
{
  if (pg == PG_SOUND) { int e = SONG.trk[UI.track].engine;
    return e == E_WAVE && k < 2 ? &B_OSC2[k] : e == E_CANVAS && k == 5 ? &B_CVFILT : 0; }
  if (pg == PG_FX) return k == 4 ? &B_SPACE2 : 0;
  return 0;
}
static const bank *alt_bank(int k) { return alt_bank_p(UI.page, k); }
/* LAB: a table made of two (SHIFT + F3 on a WAVE track) */
#define LC(nm, s, n, ch) { nm, K_LAB, F_CH, s, n, ch }
#define LP(nm, s) { nm, K_LAB, F_PCT, s, 0, 0 }
#define LB(nm, s) { nm, K_LAB, F_BIP, s, 0, 0 }
static const bank B_LAB[3] = {
  { "LAYER", { LC("SOURCE A", LP_SRCA, T_LAB, TABLE_NAMES), LC("SOURCE B", LP_SRCB, T_LAB, TABLE_NAMES), LC("MODE", LP_MODE, NLMODE, LMODE_NAMES), LP("AMOUNT", LP_AMT) } },
  { "SPECTRUM", { LB("TILT", LP_TILT), LB("ODD EVEN", LP_ODD), LP("SMOOTH", LP_SMOOTH), LP("SHIFT", LP_SHIFT) } },
  { "SHAPE", { LP("FOLD", LP_FOLD), LP("CRUSH", LP_CRUSH), LP("PHASE", LP_PHASE), LC("SWEEP", LP_SWEEP, NLSWEEP, LSWEEP_NAMES) } },
};
static const bank B_FM[6] = {
  { "RATIOS", { TC("OP 1", FM_R1, 16, RATIO_C), TC("OP 2", FM_R2, 16, RATIO_C), TC("OP 3", FM_R3, 16, RATIO_C), TC("OP 4", FM_R4, 16, RATIO_C) } },
  { "LEVELS", { TP("OP 1", FM_L1), TP("OP 2", FM_L2), TP("OP 3", FM_L3), TP("OP 4", FM_L4) } },
  { "DECAYS", { TP("OP 1", FM_D1), TP("OP 2", FM_D2), TP("OP 3", FM_D3), TP("OP 4", FM_D4) } },
  { "ALGO", { TC("ALGO", SL_EA, 11, ALGO_NAMES), TP("FEEDBACK", SL_EB), TP("GLIDE", SL_GLIDE), TC("MODE", SL_VMODE, 3, VMODE_NAMES) } },
  { "FILTER", { TC("TYPE", SL_FTYPE, NFTYPE, FTYPE_NAMES), TP("CUTOFF", SL_CUT), TP("RESO", SL_RES), TP("DRIVE", SL_DRIVE) } },
  { "VOICE", { TB("FLT ENV", SL_FENV), TP("KEY TRACK", SL_KEYTRK), TP("VELOCITY", SL_VELS), TP("ACCENT", SL_ACCENT) } },
};
static const bank B_VOX[6] = {
  { "VOWELS", { TC("VOWEL A", V_VOWA, 5, VOWEL_NAMES), TC("VOWEL B", V_VOWB, 5, VOWEL_NAMES), TP("MORPH", V_MORPH), TP("SHIFT", V_SHIFT) } },
  { "THROAT", { TP("BREATH", V_BREATH), TP("VIBRATO", V_VIBD), TP("VIB RATE", V_VIBR), TP("TALK", V_TALK) } },
  { "BODY", { TP("SIZE", V_SIZE), TP("GLIDE", SL_GLIDE), TC("MODE", SL_VMODE, 3, VMODE_NAMES), TP("VELOCITY", SL_VELS) } },
  { "MIX", { TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT), TP("KEY TRACK", SL_KEYTRK) } },
  { "FILTER", { TC("TYPE", SL_FTYPE, NFTYPE, FTYPE_NAMES), TP("CUTOFF", SL_CUT), TP("RESO", SL_RES), TP("DRIVE", SL_DRIVE) } },
  { "", { NONE, NONE, NONE, NONE } },
};
static const bank B_PLK[6] = {
  { "STRING", { TC("MODEL", PL_MODE, 7, PLUCK_NAMES), TP("BRIGHT", PL_BRIGHT), TP("DECAY", PL_DECAY), TP("POSITION", PL_POS) } },
  { "EXCITE", { TP("EXCITER", PL_EXC), TP("DAMP", PL_DAMP), TP("GLIDE", SL_GLIDE), TC("MODE", SL_VMODE, 3, VMODE_NAMES) } },
  { "MIX", { TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("VELOCITY", SL_VELS), TP("KEY TRACK", SL_KEYTRK) } },
  { "FILTER", { TC("TYPE", SL_FTYPE, NFTYPE, FTYPE_NAMES), TP("CUTOFF", SL_CUT), TP("RESO", SL_RES), TP("DRIVE", SL_DRIVE) } },
  { "", { NONE, NONE, NONE, NONE } },
  { "", { NONE, NONE, NONE, NONE } },
};
static const bank B_PAD[6] = {
  { "OSC", { TP("SHAPE", SL_A_POS), TP("PWM", PD_PWM), TP("LEVEL", SL_A_LVL), TC("OCTAVE", SL_A_OCT, 7, OCT_C) } },
  { "OSC B", { TP("SHAPE", SL_B_POS), TP("LEVEL", SL_B_LVL), TS("SEMI", SL_B_SEMI), TP("FINE", SL_B_FINE) } },
  { "ENSEMBLE", { TP("DEPTH", PD_ENS), TP("RATE", PD_ENSR), TC("VOICES", SL_UNI, 7, UNI_C), TP("DETUNE", SL_DETUNE) } },
  { "MIX", { TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("SPREAD", SL_SPREAD), TP("GLIDE", SL_GLIDE) } },
  { "FILTER", { TC("TYPE", SL_FTYPE, NFTYPE, FTYPE_NAMES), TP("CUTOFF", SL_CUT), TP("RESO", SL_RES), TP("DRIVE", SL_DRIVE) } },
  { "VOICE", { TC("MODE", SL_VMODE, 3, VMODE_NAMES), TB("FLT ENV", SL_FENV), TP("KEY TRACK", SL_KEYTRK), TP("VELOCITY", SL_VELS) } },
};
static const bank B_GRN[6] = {
  { "CLOUD", { TP("POSITION", G_POS), TP("SPRAY", G_SPRAY), TP("SIZE", G_SIZE), TP("DENSITY", G_DENS) } },
  { "GRAINS", { TP("PITCH RND", G_PRAND), TP("REVERSE", G_REV), TP("SPREAD", G_SPREAD), TB("SCAN", G_SCAN) } },
  { "SOURCE", { TC("SOURCE", G_SRC, 4, GSRC_NAMES), TC("EMITTERS", G_EMIT, 4, EMIT_C), TP("GLIDE", SL_GLIDE), TC("MODE", SL_VMODE, 3, VMODE_NAMES) } },
  { "FILTER", { TC("TYPE", SL_FTYPE, NFTYPE, FTYPE_NAMES), TP("CUTOFF", SL_CUT), TP("RESO", SL_RES), TP("DRIVE", SL_DRIVE) } },
  { "VOICE", { TB("FLT ENV", SL_FENV), TP("KEY TRACK", SL_KEYTRK), TP("VELOCITY", SL_VELS), TP("ACCENT", SL_ACCENT) } },
  { "", { NONE, NONE, NONE, NONE } },
};
static const char *const CNT_C[4] = { "1", "2", "3", "4" };
static const char *const SYNC_C[5] = { "FREE", "1/16", "1/8", "1/4", "1/2" };
static const bank B_OBJ[4] = {
  { "OBJECT", { TC("MATERIAL", O_MAT, NMAT, MAT_NAMES), TB("SIZE", O_SIZE), TP("DECAY", O_DECAY), TP("HARDNESS", O_BRIGHT) } },
  { "PHYSICS", { TP("BOUNCE", O_BOUNCE), TP("GRAVITY", O_GRAVITY), TP("HEIGHT", O_HEIGHT), TB("TILT", O_TILT) } },
  { "THROW", { TC("OBJECTS", O_COUNT, 4, CNT_C), TP("SCATTER", O_SCATTER), TP("SPREAD", O_SPREAD), TC("IN TIME", O_SYNC, 5, SYNC_C) } },
  { "OUT", { TP("LEVEL", SL_LEVEL), { "PAN", K_TRK, F_BIP, -3, 0, 0 }, { "DELAY", K_TRK, F_PCT, -2, 0, 0 }, { "SPACE", K_TRK, F_PCT, -1, 0, 0 } } },
};
static const char *const PLAN_C[5] = { "2", "3", "4", "5", "6" };
static const char *const CYC_C[5] = { "1/2 BAR", "1 BAR", "2 BARS", "4 BARS", "8 BARS" };
static const char *const OFFON_C[2] = { "FREE", "IN TIME" };
static const char *const BITS_C[8] = { "1", "2", "3", "4", "5", "6", "7", "8" };
static const char *const OCT5_C[5] = { "-2", "-1", "0", "+1", "+2" };
#define XFILT { "FILTER", { TC("TYPE", SL_FTYPE, NFTYPE, FTYPE_NAMES), TP("CUTOFF", SL_CUT), TP("RESO", SL_RES), TP("DRIVE", SL_DRIVE) } }
#define XVOICE { "VOICE", { TC("MODE", SL_VMODE, 3, VMODE_NAMES), TB("FLT ENV", SL_FENV), TP("VELOCITY", SL_VELS), TP("GLIDE", SL_GLIDE) } }
static const bank B_SWARM[5] = {
  { "EMITTER", { TP("COUNT", XW_COUNT), TP("RATE", XW_EMIT), TP("LIFE", XW_LIFE), TC("TARGET", XW_TARGET, NSWT, SWT_NAMES) } },
  { "FLIGHT", { TP("PULL", XW_PULL), TP("CHAOS", XW_CHAOS), TP("SPREAD", XW_SPREAD), TP("WIDTH", XW_WIDTH) } },
  { "BODY", { TP("SHAPE", XW_SHAPE), TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT) } },
  XFILT, XVOICE };
static const bank B_ORBIT[5] = {
  { "SKY", { TC("PLANETS", XR_PLANETS, 5, PLAN_C), TC("CYCLE", XR_CYCLE, 5, CYC_C), TC("RATIOS", XR_RATIOS, NORAT, ORAT_NAMES), TC("NOTES", XR_DEGREES, NODEG, ODEG_NAMES) } },
  { "RING", { TP("METAL", XR_TIMBRE), TP("RING", XR_DECAY), TP("WOBBLE", XR_ECC), TP("DRIFT", XR_DRIFT) } },
  { "SPACE", { TP("WIDTH", XR_WIDTH), TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT) } },
  XFILT, XVOICE };
static const bank B_RAIN[5] = {
  { "CLOUD", { TC("SURFACE", XN_SURF, NSURF, SURF_NAMES), TP("DENSITY", XN_DENS), TP("DROP SIZE", XN_SIZE), TC("TIME", XN_SYNC, NRSYNC, RSYNC_NAMES) } },
  { "STORM", { TP("SCATTER", XN_SCAT), TP("WIND", XN_WIND), TP("RING", XN_DECAY), TP("DOWNPOUR", XN_BED) } },
  { "SPACE", { TP("WIDTH", XN_WIDTH), TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT) } },
  XFILT, XVOICE };
static const bank B_INSECT[5] = {
  { "SPECIES", { TC("CREATURE", XI_SPEC, NSPEC, SPEC_NAMES), TP("CROWD", XI_CROWD), TP("RATE", XI_RATE), TC("TIME", XI_SYNC, 2, OFFON_C) } },
  { "CALL", { TP("PULSES", XI_PULSE), TP("BUZZ", XI_BUZZ), TP("WANDER", XI_WANDER), TP("DISTANCE", XI_DIST) } },
  { "FIELD", { TP("WIDTH", XI_WIDTH), TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT) } },
  XFILT, XVOICE };
static const bank B_BOW[4] = {
  { "BOW", { TP("PRESSURE", XB_PRESS), TP("SPEED", XB_SPEED), TP("POSITION", XB_POS), TP("ATTACK", XB_ATTACK) } },
  { "STRING", { TC("BODY", XB_BODY, NBODY, BODY_NAMES), TP("BRIGHT", XB_BRIGHT), TP("VIBRATO", XB_VIB), TP("ROSIN", XB_NOISE) } },
  XFILT, XVOICE };
static const bank B_BLOW[4] = {
  { "BREATH", { TP("BREATH", XF_BREATH), TP("AIR", XF_NOISE), TP("CHIFF", XF_CHIFF), TP("ATTACK", XF_ATTACK) } },
  { "PIPE", { TC("PIPE", XF_BORE, NBORE, BORE_NAMES), TP("EMBOUCHURE", XF_JET), TP("BRIGHT", XF_BRIGHT), TP("VIBRATO", XF_VIB) } },
  XFILT, XVOICE };
static const bank B_CHAOS[4] = {
  { "ATTRACTOR", { TC("SYSTEM", XC_SYS, NCSYS, CSYS_NAMES), TP("CHAOS", XC_CHAOS), TC("OCTAVE", XC_SPEED, 5, OCT5_C), TP("FOLD", XC_FOLD) } },
  { "TONE", { TP("TUNED", XC_TONE), TP("BEND", XC_INDEX), TP("STEREO", XC_STEREO), TP("SUB", SL_SUB) } },
  XFILT, XVOICE };
static const bank B_BYTE[4] = {
  { "FORMULA", { TC("FORMULA", XY_FORM, NBYTE, BYTE_NAMES), TP("A", XY_A), TP("B", XY_B), TP("C", XY_C) } },
  { "CRUSH", { TC("BITS", XY_BITS, 8, BITS_C), TC("OCTAVE", XY_OCT, 5, OCT5_C), TP("SMOOTH", XY_SMOOTH), TP("SUB", SL_SUB) } },
  XFILT, XVOICE };
static const char *const PERC_C[3] = { "OFF", "2ND", "3RD" };
static const char *const ROTOR_C[3] = { "STOP", "SLOW", "FAST" };
static const char *const SLC_C[3] = { "4", "8", "16" };
static const char *const QMODE_C[2] = { "KEYS", "PITCHED" };
static const char *const N16_C[16] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16" };
#define XSPACE { "SPACE", { TP("WIDTH", XK_WIDTH), TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT) } }
static const bank B_KEYS[5] = {
  { "KEYS", { TC("MODEL", XK_MODEL, NKEYM, KEYM_NAMES), TP("HARDNESS", XK_HARD), TP("BELL", XK_BELL), TP("DECAY", XK_DECAY) } },
  { "AMP", { TP("BARK", XK_BARK), TP("TREMOLO", XK_TREM), TP("TREM RATE", XK_TRATE), TP("STRETCH", XK_STRETCH) } },
  XSPACE, XFILT, XVOICE };
static const bank B_ORGAN[5] = {
  { "DRAWBARS", { TC("REGISTER", XO_REG, NOREG, OREG_NAMES), TC("MODEL", XO_MODEL, NOMOD, OMOD_NAMES), TP("DRIVE", XO_DRIVE), TP("CLICK", XO_CLICK) } },
  { "ROTOR", { TC("ROTOR", XO_ROTOR, 3, ROTOR_C), TC("PERCUSSION", XO_PERC, 3, PERC_C), TP("PERC DECAY", XO_PDEC), TP("VIBRATO", XO_VIB) } },
  { "SPACE", { TP("WIDTH", XO_WIDTH), TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT) } }, XFILT, XVOICE };
static const bank B_STRINGS[5] = {
  { "SECTION", { TC("SECTION", XS_SECTION, NSECT, SECT_NAMES), TP("BRIGHT", XS_BRIGHT), TP("OCTAVES", XS_OCT), TP("SWELL", SL_A1) } },
  { "BRASS", { TP("BLOOM", XS_BLOOM), TP("BITE", XS_BITE), TP("ENSEMBLE", XS_ENS), TP("VIBRATO", XS_VIB) } },
  { "SPACE", { TP("RELEASE", SL_R1), TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT) } }, XFILT, XVOICE };
static const bank B_CHIP[5] = {
  { "CHIP", { TC("WAVE", XH_WAVE, NCHW, CHW_NAMES), TP("PULSE", XH_PW), TP("SWEEP", XH_PWM), TP("CRUNCH", XH_BITS) } },
  { "ARP", { TC("ARP", XH_ARP, NCARP, CARP_NAMES), TC("SPEED", XH_SPEED, NCSPD, CSPD_NAMES), TP("VIBRATO", XH_VIB), TP("DRUM DROP", XH_DROP) } },
  { "SPACE", { TP("WIDTH", XH_WIDTH), TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT) } }, XFILT, XVOICE };
static const bank B_METAL[5] = {
  { "STRIKE", { TC("MATERIAL", XM_MAT, NMMAT, MMAT_NAMES), TP("HARDNESS", XM_HARD), TP("MALLET", XM_MALLET), TP("RING", XM_DECAY) } },
  { "PAIR", { TP("BEATING", XM_OMBAK), TP("DAMP", XM_DAMP), TB("STRETCH", XM_STRETCH), TB("BEND", XM_BEND) } },
  { "SPACE", { TP("WIDTH", XM_WIDTH), TP("SUB", SL_SUB), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT) } }, XFILT, XVOICE };
static const bank B_CANVAS[6] = {
  { "EMIT 1", { TP("COLUMN", 9), TP("LANE", 13), TP("SIZE", 70), TP("DENSITY", 76) } },
  { "EMIT 2", { TP("COLUMN", 10), TP("LANE", 14), TP("SIZE", 71), TP("DENSITY", 77) } },
  { "EMIT 3", { TP("COLUMN", 11), TP("LANE", 15), TP("SIZE", 72), TP("DENSITY", 78) } },
  { "EMIT 4", { TP("COLUMN", 12), TP("LANE", 18), TP("SIZE", 73), TP("DENSITY", 79) } },
  { "MOTION", { TC("MOVE", XV_MOVE, NVMOVE, VMOVE_NAMES), TP("SPEED", XV_SPEED), TP("SPRAY", XV_SPRAY), TC("EMITTERS", XV_COUNT, 4, CNT_C) } },
  { "CANVAS", { TC("SOUNDS", XV_SET, NVSET, VSET_NAMES), TC("PITCH", XV_PITCH, NVPITCH, VPITCH_NAMES), TP("REVERSE", XV_REV), TP("SHAPE", XV_SHAPE) } },
};
static const bank B_CVFILT = XFILT;
static const char *const PSP_C[NPSPEC] = { "SAW", "SQUARE", "SINE", "ORGAN", "BELL", "VOICE AH", "VOICE OO", "GLASS", "HOLLOW", "BRASS", "METAL", "BUZZ" };
static const bank B_COMPASS[5] = {
  { "CORNERS", { TC("CORNER A", XP_A, NPSPEC, PSP_C), TC("CORNER B", XP_B, NPSPEC, PSP_C), TC("CORNER C", XP_C, NPSPEC, PSP_C), TC("CORNER D", XP_D, NPSPEC, PSP_C) } },
  { "ORBIT", { TC("PATH", XP_PATH, NPPATH, PPATH_NAMES), TP("SPEED", XP_SPEED), TP("SIZE", XP_SIZE), TP("CENTRE X", XP_X) } },
  { "BLEND", { TC("BLEND", XP_BLEND, NPBLEND, PBLEND_NAMES), TP("AMOUNT", XP_AMT), TP("CENTRE Y", XP_Y), TP("SUB", SL_SUB) } },
  XFILT, XVOICE };
static const bank B_CHOP[5] = {
  { "SLICES", { TC("SOURCE", XQ_SRC, NQSRC, QSRC_NAMES), TC("SLICES", XQ_SLICES, 3, SLC_C), TC("PLAY", XQ_MODE, 2, QMODE_C), TC("SLICE", XQ_SLICE, 16, N16_C) } },
  { "PLAY", { TB("SPEED", XQ_SPEED), TP("REVERSE", XQ_REV), TC("STUTTER", XQ_STUT, NQSTUT, QSTUT_NAMES), TP("LENGTH", XQ_LEN) } },
  { "SPACE", { TP("WIDTH", XQ_WIDTH), TP("RELEASE", SL_R1), TP("NOISE", SL_NOISE), TP("ACCENT", SL_ACCENT) } }, XFILT, XVOICE };
#define DP(nm, k, f) { nm, K_DP, f, k, 0, 0 }
static const bank B_DRUM[3] = {
  { "SOUND", { { "TYPE", K_DP, F_CH, DK_TYPE, NDTYPE, DTYPE_NAMES }, { "MODEL", K_DP, F_CH, DK_MODEL, 3, 0 }, DP("TUNE", DK_TUNE, F_BIP), DP("DECAY", DK_DECAY, F_PCT) } },
  { "SHAPE", { DP("COLOR", DK_COLOR, F_PCT), DP("SNAP", DK_SNAP, F_PCT), DP("LEVEL", DK_LEVEL, F_PCT), DP("PAN", DK_PAN, F_BIP) } },
  { "MORPH", { TC("KIT B", DK_KITB, NKIT, KIT_NAMES), TP("MORPH", DK_MORPH), TP("HARD HIT>B", DK_VMORPH), TP("WANDER", DK_RMORPH) } },
};
static const bank B_ENV[3] = {
  { "AMP ENV", { TP("ATTACK", SL_A1), TP("DECAY", SL_D1), TP("SUSTAIN", SL_S1), TP("RELEASE", SL_R1) } },
  { "ENV 2", { TP("ATTACK", SL_A2), TP("DECAY", SL_D2), TP("SUSTAIN", SL_S2), TP("RELEASE", SL_R2) } },
  { "RESPONSE", { TB("FLT ENV", SL_FENV), TP("VELOCITY", SL_VELS), TP("ACCENT", SL_ACCENT), TP("GLIDE", SL_GLIDE) } },
};
static const char *const MSLOT_C[8] = { "1", "2", "3", "4", "5", "6", "7", "8" };
static const bank B_MOD[4] = {
  { "LFO 1", { TC("SHAPE", SL_L1SHAPE, NLFO, LFO_NAMES), TP("RATE", SL_L1RATE), TC("SYNC", SL_L1SYNC, NLSYNC, LSYNC_NAMES), { "FADE IN", K_LFOF, F_PCT, 0, 0, 0 } } },
  { "LFO 2", { TC("SHAPE", SL_L2SHAPE, NLFO, LFO_NAMES), TP("RATE", SL_L2RATE), TC("SYNC", SL_L2SYNC, NLSYNC, LSYNC_NAMES), { "FADE IN", K_LFOF, F_PCT, 1, 0, 0 } } },
  { "MATRIX", { { "SOURCE", K_TP, F_CH, -1, NMSRC, MSRC_NAMES }, { "TARGET", K_TP, F_CH, -2, NMDST, MDST_NAMES }, { "AMOUNT", K_TP, F_BIP, -3, 0, 0 }, { "SLOT", K_UI, F_CH, 0, 8, MSLOT_C } } },
  { "MACROS", { TP("TONE", SL_MAC0), TP("DIRT", SL_MAC0 + 1), TP("MOTION", SL_MAC0 + 2), TP("SPACE", SL_MAC0 + 3) } },
};
#define MS(nm, k) { nm, K_MAS, F_PCT, k, 0, 0 }
#define TK(nm, k, t, f) { nm, K_TRK, f, (int16_t)((t) * 4 + (k)), 0, 0 }
static const char *const DLYT_C[4] = { "1/8", "3/16", "1/4", "3/8" };
static const char *const FOLD_C[2] = { "ALL NOTES", "IN SCALE" };
static const char *const GATE_NAMES[NGATE] = { "16THS", "RAMPS", "3 OF 4", "TRIPLETS", "5 OF 8", "HALF CHOP", "STEPS DOWN", "BROKEN",
  "CLAVE", "8THS", "WAVE", "SIXES", "TAIL CHOP", "NO ONE", "SHORT 8THS", "SCATTER" };
static const char *const GATE_SHORT[NGATE] = { "16THS", "RAMPS", "3 OF 4", "TRIPS", "5 OF 8", "HALF", "STEPS", "BROKEN",
  "CLAVE", "8THS", "WAVE", "SIXES", "TAIL", "NO ONE", "SHORT 8", "SCATTER" };
const char *gate_name(int k) { return GATE_SHORT[SONG.gate_sel[k & 3] & (NGATE - 1)]; }   /* the gate pads say their rhythm */
static const bank B_MIX[6] = {
  { "LEVEL 1-4", { TK("1", 0, 0, F_PCT), TK("2", 0, 1, F_PCT), TK("3", 0, 2, F_PCT), TK("4", 0, 3, F_PCT) } },
  { "LEVEL 5-8", { TK("5", 0, 4, F_PCT), TK("6", 0, 5, F_PCT), TK("7", 0, 6, F_PCT), TK("8", 0, 7, F_PCT) } },
  { "TRACK", { TK("LEVEL", 0, -1, F_PCT), TK("PAN", 1, -1, F_BIP), TK("DELAY", 2, -1, F_PCT), TK("SPACE", 3, -1, F_PCT) } },
  { "TUNING", { { "TUNING", K_SONG, F_CH, 4, NTUNE, TUNE_NAMES }, { "CENTS", K_SONG, F_BIP, 5, 0, 0 }, { "KEY", K_SONG, F_CH, 2, 12, KEY_NAMES }, { "SCALE", K_SONG, F_CH, 3, NSCALE, SCALE_NAMES } } },
  { "MASTER", { MS("WIDE", M_WIDE), MS("PUSH", M_PUSH), MS("DRIVE", M_DRIVE), MS("LEVEL", M_LEVEL) } },
  { "SONG", { { "TEMPO", K_SONG, F_INT, 0, 0, 0 }, { "SWING", K_SONG, F_PCT, 1, 0, 0 }, { "METER", K_SONG, F_CH, 6, NMETER, METER_NAMES }, { "KEYS", K_UI, F_CH, 1, 2, FOLD_C } } },
};
/* HOME: the song. F1-F4 banks, F5 FILE (save, load, new, demos), F6 MIND */
static const bank B_HOME[4] = {
  { "SONG", { { "TEMPO", K_SONG, F_INT, 0, 0, 0 }, { "SWING", K_SONG, F_PCT, 1, 0, 0 }, { "KEY", K_SONG, F_CH, 2, 12, KEY_NAMES }, { "SCALE", K_SONG, F_CH, 3, NSCALE, SCALE_NAMES } } },
  { "SCENE", { { "THEN", K_SCENE, F_CH, 0, 9, (const char *const *)SC_THEN }, { "AFTER", K_SCENE, F_CH, 1, 7, SC_BARS },
    { "EMPTY TRACKS", K_SCENE, F_CH, 2, 2, SC_EMPTY }, { "NAME", K_SCENE, F_CH, 3, NSCN, SCENE_NAMES } } },
  { "TUNING", { { "TUNING", K_SONG, F_CH, 4, NTUNE, TUNE_NAMES }, { "CENTS", K_SONG, F_BIP, 5, 0, 0 }, { "METER", K_SONG, F_CH, 6, NMETER, METER_NAMES }, { "KEYS", K_UI, F_CH, 1, 2, FOLD_C } } },
  { "OUTSIDE", { { "MIDI OUT", K_IO, F_CH, IO_MIDI, NIO_MIDI, IO_MIDI_NAMES }, { "CV GATE", K_IO, F_CH, IO_CV, NT + 1, IO_CV_NAMES },
    { "PEDAL", K_IO, F_CH, IO_PEDAL, NIO_PEDAL, IO_PEDAL_NAMES }, { "OUTPUTS", K_IO, F_CH, IO_OUTS, 2, IO_OUTS_NAMES } } },
};
static const int MIXB[4] = { 0, 1, 2, 4 };   /* MIX: levels 1-4, 5-8, the track, the master (tempo and tuning moved to HOME) */
static const bank B_MIND = { "MIND", { { "CHORD", K_MIND, F_INT, 0, 0, 0 }, { "DEGREE", K_MIND, F_INT, 1, 0, 0 }, { "COLOUR", K_MIND, F_INT, 2, 0, 0 }, { "EACH", K_MIND, F_INT, 3, 0, 0 } } };
static const char *const DROP_NAMES[NDROP] = { "BOOM", "CUT", "SWEEP", "DEEP", "NONE" };
static const bank B_FXM[3] = {
  { "TRICKS", { MS("GATE DEPTH", M_GATE_DEPTH), MS("FREEZE GRN", M_FREEZE_SIZE), MS("TWIST GRN", M_TWIST_SIZE), { "DROP", K_SONG, F_CH, 12, NDROP, DROP_NAMES } } },
  { "DELAY REVERB", { TK("DELAY", 2, -1, F_PCT), TK("REVERB", 3, -1, F_PCT), { "DELAY TIME", K_MAS, F_CH, M_DLY_TIME, 4, DLYT_C }, MS("REVERB SIZE", M_REV_SIZE) } },
  { "GATES", { { "GATE 1", K_SONG, F_CH, 8, NGATE, GATE_NAMES }, { "GATE 2", K_SONG, F_CH, 9, NGATE, GATE_NAMES }, { "GATE 3", K_SONG, F_CH, 10, NGATE, GATE_NAMES }, { "GATE 4", K_SONG, F_CH, 11, NGATE, GATE_NAMES } } },
};
static const bank B_SPACE2 = { "DLY REV MORE", { { "DELAY TIME", K_MAS, F_CH, M_DLY_TIME, 4, DLYT_C }, MS("FEEDBACK", M_DLY_FB), MS("REVERB SIZE", M_REV_SIZE), MS("DAMP", M_REV_DAMP) } };
static const char *const FXP[FX_COUNT][4] = {
  { "", "", "", "" }, { "DRIVE", "CURVE", "TONE", "MIX" }, { "BITS", "RATE", "MIX", "" }, { "LOW", "MID", "HIGH", "MID FREQ" },
  { "RATE", "DEPTH", "MIX", "WIDTH" }, { "RATE", "DEPTH", "FEEDBACK", "MIX" }, { "RATE", "DEPTH", "MIX", "FEEDBACK" },
  { "SHIFT", "MIX", "FEEDBACK", "" }, { "DEPTH", "TIME", "UPWARD", "MIX" }, { "TIME", "FEEDBACK", "MIX", "PING PONG" },
  { "HOLD", "GRAIN", "PITCH", "MIX" }, { "PITCH", "HARMONY", "FORMANT", "ROBOT" }, { "CURVE", "DEPTH", "LENGTH", "TARGET" },
  { "WIDTH", "LOW CUT", "", "" }, { "AMOUNT", "LOW", "PUNCH", "WIDE" }, { "SIZE", "DAMP", "MIX", "PRE DELAY" }, { "DEPTH", "LENGTH", "CURVE", "FROM" },
  { "CHORD", "DECAY", "BRIGHT", "MIX" }, { "CUTOFF", "RESO", "MOTION", "MORPH" }, { "SIZE", "DECAY", "MIX", "SHINE" } ,
  { "ATTACK", "SUSTAIN", "DRIVE", "MIX" }, { "WEAR", "WOBBLE", "DRIVE", "AGE" }, { "QUALITY", "LOSS", "WASH", "MIX" },
  { "TIME", "SHIFT", "FEEDBACK", "MIX" }, { "DRIVE", "TONE", "FEEDBACK", "MIX" }, { "TIME", "PITCH", "FEEDBACK", "MIX" },
  { "VOWEL", "WALK", "SHARPNESS", "MIX" }, { "RATE", "DEPTH", "SHAPE", "STEREO" }, { "GAIN", "BASS", "TREBLE", "CABINET" },
  { "AMOUNT", "SIZE", "DARK", "MIX" }, { "CATCH", "LENGTH", "SPEED", "MIX" }};
static const bank B_SEQ[6] = {
  { "STEP", { { "VELOCITY", K_STEP, F_INT, 0, 0, 0 }, { "LENGTH", K_STEP, F_INT, 1, 0, 0 }, { "PITCH", K_STEP, F_INT, 2, 0, 0 }, { "CHANCE", K_STEP, F_INT, 3, 0, 0 } } },
  { "ROW", { { "LENGTH", K_ROW, F_INT, 0, 0, 0 }, { "RATE", K_ROW, F_CH, 1, RT_COUNT, RATE_NAMES }, { "DIRECTION", K_ROW, F_CH, 2, DIR_COUNT, DIR_NAMES }, { "SWING", K_ROW, F_INT, 3, 0, 0 } } },
  { "TIMING", { { "NUDGE", K_STEP, F_INT, 4, 0, 0 }, { "REPEATS", K_STEP, F_INT, 5, 0, 0 }, { "RAMP", K_STEP, F_INT, 6, 0, 0 }, { "HUMAN", K_STEP, F_INT, 7, 0, 0 } } },
  { "LOGIC", { { "CONDITION", K_STEP, F_CH, 8, C_COUNT, COND_NAMES }, { "LOCK", K_STEP, F_INT, 9, 0, 0 }, { "ON", K_STEP, F_INT, 11, 0, 0 }, { "VALUE", K_STEP, F_INT, 10, 0, 0 } } },
  { "MORE", { { "NOTE", K_ROW, F_INT, 4, 0, 0 }, { "PICK ONE", K_ROW, F_INT, 5, 0, 0 }, { "ROW", K_ROW, F_INT, 6, 0, 0 }, { "ALL ROWS", K_ROW, F_INT, 7, 0, 0 } } },
  { "TOOLS", { { "P1", K_TOOL, F_INT, 0, 0, 0 }, { "P2", K_TOOL, F_INT, 1, 0, 0 }, { "P3", K_TOOL, F_INT, 2, 0, 0 }, { "P4", K_TOOL, F_INT, 3, 0, 0 } } },
};

static int is_drum(void) { return SONG.trk[UI.track].engine == E_DRUM; }
static const bank *synth_banks(int e)
{
  switch (e) { case E_FM4: return B_FM; case E_VOICE: return B_VOX; case E_PLUCK: return B_PLK; case E_PAD: return B_PAD; case E_GRAIN: return B_GRN;
  case E_SWARM: return B_SWARM; case E_ORBIT: return B_ORBIT; case E_RAIN: return B_RAIN; case E_INSECT: return B_INSECT;
  case E_BOW: return B_BOW; case E_BLOW: return B_BLOW; case E_CHAOS: return B_CHAOS; case E_BYTE: return B_BYTE;
  case E_KEYS: return B_KEYS; case E_ORGAN: return B_ORGAN; case E_STRINGS: return B_STRINGS; case E_CHIP: return B_CHIP;
  case E_METAL: return B_METAL; case E_BASS: return B_BASS; case E_SAW7: return B_SAW7; case E_CHOP: return B_CHOP; case E_CANVAS: return B_CANVAS; case E_COMPASS: return B_COMPASS; }
  return B_OSC;
}
static int nbanks(int pg)
{
  switch (pg) {
  case PG_SOUND: { int e = SONG.trk[UI.track].engine;
    return is_drum() ? 3 : e == E_OBJ ? 4 : e == E_CANVAS ? 6 : e == E_PLUCK ? 4 : (e == E_BASS || e == E_VOICE || e == E_GRAIN || (e >= E_SWARM && e <= E_INSECT) || e >= E_KEYS) ? 5 : e >= E_BOW ? 4 : 6; }
  case PG_ENV: return is_drum() ? 4 : SONG.trk[UI.track].engine == E_OBJ ? 3 : 3;
  case PG_MOD: return is_drum() ? 4 : 4;
  case PG_MIX: return 4;
  case PG_FX: return 6;
  case PG_SEQ: return 6;
  case PG_HOME: return 4;
  }
  return 1;
}
/* drums keep a whole page of each sound's decay, level, pan, tune */
static bank DRB;
static const bank *cur_bank(int *name_ok)
{
  int pg = UI.page, b = UI.bank[pg];
  if (b >= 6 && !alt_bank(b - 6)) b = UI.bank[pg] = b - 6;
  if (b < 6 && b >= nbanks(pg)) b = UI.bank[pg] = 0;
  if (name_ok) *name_ok = 1;
  if (UI.mind) return &B_MIND;
  if (UI.lab) return &B_LAB[UI.lab_bank % 3];
  if (UI.clips) return &B_SCENE;
  if (b >= 6) return alt_bank(b - 6);
  switch (pg) {
  case PG_SOUND: return is_drum() ? &B_DRUM[b] : SONG.trk[UI.track].engine == E_OBJ ? &B_OBJ[b] : &synth_banks((int)SONG.trk[UI.track].engine)[b];
  case PG_ENV: case PG_MOD:
    if (is_drum()) {
      static const char *const NM[4] = { "DECAY 1-4", "DECAY 5-8", "LEVEL 1-4", "LEVEL 5-8" };
      static const char *const NM2[4] = { "TUNE 1-4", "TUNE 5-8", "PAN 1-4", "PAN 5-8" };
      static const char *const RN[8] = { "1", "2", "3", "4", "5", "6", "7", "8" };
      int k = pg == PG_ENV ? (b < 2 ? DK_DECAY : DK_LEVEL) : (b < 2 ? DK_TUNE : DK_PAN);
      DRB.name = pg == PG_ENV ? NM[b] : NM2[b];
      for (int i = 0; i < 4; i++) { int r = (b & 1) * 4 + i; DRB.c[i].name = RN[r]; DRB.c[i].kind = K_TP; DRB.c[i].slot = (int16_t)(r * DSLOTS + k); DRB.c[i].fmt = (k == DK_TUNE || k == DK_PAN) ? F_BIP : F_PCT; DRB.c[i].n = 0; DRB.c[i].ch = 0; }
      return &DRB;
    }
    if (SONG.trk[UI.track].engine == E_OBJ) return &B_OBJ[b % 4];       /* no envelopes or LFOs: the object again */
    return pg == PG_ENV ? &B_ENV[b] : &B_MOD[b];
  case PG_MIX: return &B_MIX[MIXB[b & 3]];
  case PG_HOME: return &B_HOME[b & 3];
  case PG_FX:
    if (b < 3) {
      const fxslot_t *fs = &SONG.trk[UI.track].fx[b];
      static const char *const IN[3] = { "INSERT 1", "INSERT 2", "INSERT 3" };
      DRB.name = IN[b];
      for (int i = 0; i < 4; i++) { const char *n = FXP[fs->type][i]; DRB.c[i].name = n[0] ? n : 0; DRB.c[i].kind = n[0] ? K_FX : K_NONE; DRB.c[i].slot = (int16_t)i; DRB.c[i].fmt = F_PCT; DRB.c[i].n = 0; DRB.c[i].ch = 0; }
      if (fs->type == FX_DIST) { DRB.c[1].fmt = F_CH; DRB.c[1].n = 6; DRB.c[1].ch = DIST_NAMES; }
      if (fs->type == FX_SHIFT || fs->type == FX_TWIST) DRB.c[0].fmt = F_BIP;
      if (fs->type == FX_TWIST) { static const char *const HC[7] = { "NONE", "OCT UP", "OCT DOWN", "FIFTH", "OCT+FIFTH", "ALT 1/8", "ALT 1/16" }; DRB.c[1].fmt = F_CH; DRB.c[1].n = 7; DRB.c[1].ch = HC; }
      if (fs->type == FX_GATE) { static const char *const GL[5] = { "1/2 BAR", "1 BAR", "2 BARS", "KICK", "NOTE" }, *const GT[4] = { "VOLUME", "FILTER", "BOTH", "PAN" };
        DRB.c[0].fmt = F_CH; DRB.c[0].n = NGATE; DRB.c[2].fmt = F_CH; DRB.c[2].n = 5; DRB.c[2].ch = GL; DRB.c[3].fmt = F_CH; DRB.c[3].n = 4; DRB.c[3].ch = GT; }
      if (fs->type == FX_FREEZE) { DRB.c[0].fmt = F_CH; DRB.c[0].n = 4; static const char *const OO[4] = { "OFF", "STUTTER", "DIVE", "HOLD" }; DRB.c[0].ch = OO; DRB.c[2].fmt = F_BIP; }
      if (fs->type == FX_PUMP) { static const char *const PF[9] = { "KICK", "TRACK 1", "TRACK 2", "TRACK 3", "TRACK 4", "TRACK 5", "TRACK 6", "TRACK 7", "TRACK 8" }; DRB.c[3].fmt = F_CH; DRB.c[3].n = 9; DRB.c[3].ch = PF; }
      if (fs->type == FX_TRANSIENT) { DRB.c[0].fmt = F_BIP; DRB.c[1].fmt = F_BIP; }
      if (fs->type == FX_SPIRAL) { static const char *const ST[6] = { "1/16", "3/32", "1/8", "3/16", "1/4", "3/8" }; DRB.c[0].fmt = F_CH; DRB.c[0].n = 6; DRB.c[0].ch = ST; DRB.c[1].fmt = F_BIP; }
      if (fs->type == FX_GRAINS) { static const char *const GT2[4] = { "1/8", "1/4", "1/2", "3/4" }, *const GP[5] = { "-12", "-5", "0", "+7", "+12" };
        DRB.c[0].fmt = F_CH; DRB.c[0].n = 4; DRB.c[0].ch = GT2; DRB.c[1].fmt = F_CH; DRB.c[1].n = 5; DRB.c[1].ch = GP; }
      if (fs->type == FX_VOWEL) { static const char *const VW[5] = { "STILL", "4 BARS", "2 BARS", "1 BAR", "1/2 BAR" }; DRB.c[1].fmt = F_CH; DRB.c[1].n = 5; DRB.c[1].ch = VW; }
      if (fs->type == FX_TREMOLO) { static const char *const TR2[6] = { "1 BAR", "1/2", "1/4", "1/8", "1/8 T", "1/16" }; DRB.c[0].fmt = F_CH; DRB.c[0].n = 6; DRB.c[0].ch = TR2; }
      if (fs->type == FX_AMP) { DRB.c[1].fmt = F_BIP; DRB.c[2].fmt = F_BIP; }
      if (fs->type == FX_CATCH) { static const char *const CO[2] = { "LISTEN", "LOOP" }, *const CL[4] = { "1/8", "1/4", "1/2", "1 BAR" }, *const CS[4] = { "REVERSE", "HALF", "NORMAL", "DOUBLE" };
        DRB.c[0].fmt = F_CH; DRB.c[0].n = 2; DRB.c[0].ch = CO; DRB.c[1].fmt = F_CH; DRB.c[1].n = 4; DRB.c[1].ch = CL; DRB.c[2].fmt = F_CH; DRB.c[2].n = 4; DRB.c[2].ch = CS; }
      if (fs->type == FX_MOTION) { static const char *const MR[9] = { "STILL", "1/16", "1/8", "1/4", "1/2", "1 BAR", "2 BARS", "4 BARS", "FOLLOW" }; DRB.c[2].fmt = F_CH; DRB.c[2].n = 9; DRB.c[2].ch = MR; }
      return &DRB;
    }
    return &B_FXM[b - 3];
  case PG_SEQ: return &B_SEQ[b];
  }
  return &B_MIX[0];
}
extern const char *const DIST_NAMES[6];

/* ---- reading and writing a control ---------------------------------------------------------------------------- */
static void tool_text(int p, char *buf);
static clip_t *cur_clip(void) { return &SONG.clip[UI.track][UI.sel_clip]; }
static step_t *cur_step(void) { return &cur_clip()->st[UI.row][UI.cursor]; }
static int tp_slot(const ctl *c)
{
  if (c->slot >= 0) return c->slot;
  return (c->slot == -1 ? SL_MSRC0 : c->slot == -2 ? SL_MDST0 : SL_MAMT0) + UI.mslot;
}
static int held_lock(const ctl *c, float *v);
static float ctl_get(const ctl *c)
{
  track_t *tr = &SONG.trk[UI.track];
  { float lv; if (held_lock(c, &lv)) return lv; }
  switch (c->kind) {
  case K_TP: return tr->p[tp_slot(c)];
  case K_DP: return tr->p[UI.row * DSLOTS + c->slot];
  case K_MAS: return SONG.master[c->slot];
  case K_TRK: { int t = c->slot < 0 ? UI.track : c->slot / 4, k = (c->slot < 0 ? c->slot + 4 : c->slot % 4); track_t *x = &SONG.trk[t];
    return k == 0 ? x->level : k == 1 ? x->pan * 0.5f + 0.5f : k == 2 ? x->send_dly : x->send_rev; }
  case K_FX: return tr->fx[UI.bank[PG_FX]].p[c->slot];
  case K_LAB: return lab_get(UI.lab_u, c->slot);
  case K_IO: return (float)IO[c->slot] / (float)(c->n - 1);
  case K_SCENE: { uint32_t f = SONG.scene_follow[UI.sel_clip];
    if (c->slot == 3) { int k = SONG_SCN[UI.sel_clip]; return (float)(k > 0 && k <= NSCN ? k - 1 : UI.sel_clip) / (float)(NSCN - 1); }
    int v = c->slot == 0 ? (int)(f & 0xFF) : c->slot == 1 ? bars_i((int)(f >> 8 & 0xFF)) : (int)(f >> 16 & 1);
    return (float)v / (float)(c->n - 1); }
  case K_UI: return c->slot == 0 ? (float)UI.mslot / 7.0f : (float)(UI.fold != 0);
  case K_LFOF: return (float)(tr->spare[1] >> (8 * c->slot) & 255) / 255.0f;
  case K_SONG: if (c->slot == 12) return (float)(SONG_DROP % NDROP) / (NDROP - 1);
    if (c->slot >= 8) return (float)(SONG.gate_sel[c->slot - 8] & (NGATE - 1)) / (NGATE - 1);
    if (c->slot == 6) return (float)(SONG_METER % NMETER) / (NMETER - 1); if (c->slot == 4) return (float)SONG_TUNE / (NTUNE - 1); if (c->slot == 5) return ((float)(int32_t)SONG_CENTS + 100.0f) / 200.0f;
    return c->slot == 0 ? SONG.bpm : c->slot == 1 ? SONG.swing : c->slot == 2 ? (float)SONG.key / 11.0f : (float)SONG.scale / (NSCALE - 1);
  }
  return 0;
}
/* a sound slot's knob name, for the locks */
static int UI_LOCK_I;
static const char *slot_name(int slot)
{
  if (is_drum()) {
    for (int b = 0; b < 3; b++) for (int k = 0; k < 4; k++) if (B_DRUM[b].c[k].kind == K_DP && B_DRUM[b].c[k].slot == slot % DSLOTS) return B_DRUM[b].c[k].name;
    return "DRUM"; }
  int e = (int)SONG.trk[UI.track].engine, nb = e == E_OBJ ? 4 : nbanks(PG_SOUND);   /* (the arrays are as long as nbanks says) */
  const bank *bs = e == E_OBJ ? B_OBJ : synth_banks(e);
  for (int b = 0; b < nb; b++) for (int k = 0; k < 4; k++) if (bs[b].name && bs[b].c[k].kind == K_TP && bs[b].c[k].slot == slot) return bs[b].c[k].name;
  if (e == E_WAVE) for (int b = 0; b < 2; b++) for (int k = 0; k < 4; k++) if (B_OSC2[b].c[k].kind == K_TP && B_OSC2[b].c[k].slot == slot) return B_OSC2[b].c[k].name;
  for (int b = 0; b < 3; b++) for (int k = 0; k < 4; k++) if (B_ENV[b].c[k].kind == K_TP && B_ENV[b].c[k].slot == slot) return B_ENV[b].c[k].name;
  for (int b = 0; b < 4; b++) for (int k = 0; k < 4; k++) if (B_MOD[b].c[k].kind == K_TP && B_MOD[b].c[k].slot == slot) return B_MOD[b].c[k].name;
  if (slot >= SL_MSRC0 && slot < SL_MAC0) return "MATRIX";
  return 0;
}
static void ctl_text(const ctl *c, char *buf)
{
  buf[0] = 0;
  if (!c->name) return;
  char n[16];
  if (c->kind == K_TP && UI.page == PG_SOUND && SONG.trk[UI.track].engine == E_FM4 && c->slot >= FM_D1 && c->slot <= FM_D4
      && fm_carrier(choice(SONG.trk[UI.track].p[SL_EA], 11), c->slot - FM_D1)) { scpy(buf, "CARRIER"); return; }   /* the amp envelope shapes it */
  if (c->kind == K_STEP || c->kind == K_ROW || c->kind == K_TOOL) {
    step_t *s = cur_step(); row_t *r = &cur_clip()->row[UI.row];
    int v = 0; const char *str = 0;
    if (c->kind == K_STEP) switch (c->slot) {
      case 0: v = S_VEL(*s); if (!v) str = "-"; break;
      case 1: { int l = S_LEN(*s); if (!l) { str = "1"; break; } if (l == S_TIE) { str = "TIE"; break; } vg_ftoa((float)l / 16.0f, 2, buf); return; }
      case 2: v = S_PITCH(*s); break;
      case 3: v = S_CHANCE(*s); scat(vg_itoa(v, buf), "%"); return;
      case 4: v = S_OFF(*s); break;
      case 5: v = S_REP(*s); if (v == 1) str = "-"; break;
      case 6: v = S_RAMP(*s); break;
      case 7: v = S_DEV(*s); break;
      case 8: str = COND_NAMES[S_COND(*s) % C_COUNT]; break;
      case 9: case 10: case 11: { int sl[NLK]; float vl[NLK]; int nl = step_locks(UI.track, LOCK_REF(UI.sel_clip, UI.row, UI.cursor), sl, vl);
        if (!nl) { str = c->slot == 9 ? "NONE" : "-"; break; }
        int i = UI_LOCK_I % nl;
        if (c->slot == 9) { vg_itoa(i + 1, buf); scat(buf, " OF "); scat(buf, vg_itoa(nl, n)); return; }
        if (c->slot == 11) { const char *nm = slot_name(sl[i]); scpy(buf, nm ? nm : "SOUND"); return; }
        v = (int)(vl[i] * 100.0f + 0.5f); break; }
    }
    else if (c->kind == K_ROW) switch (c->slot) {
      case 0: v = R_LEN(*r); break;
      case 1: str = RATE_NAMES[R_RATE(*r) % RT_COUNT]; break;
      case 2: str = DIR_NAMES[R_DIR(*r) % DIR_COUNT]; break;
      case 3: v = R_SWING(*r); break;
      case 4: { if (is_drum()) { str = DTYPE_NAMES[drum_type(UI.track, UI.row)]; break; } int nt = R_NOTE(*r); scpy(buf, KEY_NAMES[nt % 12]); scat(buf, vg_itoa(nt / 12 - 1, n)); return; }
      case 5: { static const char *const G[4] = { "OFF", "GROUP A", "GROUP B", "GROUP C" }; str = G[R_GROUP(*r) & 3]; break; }
      case 6: str = R_MUTE(*r) ? "MUTED" : "PLAYS"; break;
      case 7: vg_itoa(R_LEN(*r), buf); scat(buf, " STEPS"); return;
    }
    else { tool_text(c->slot, buf); return; }
    if (str) scpy(buf, str); else vg_itoa(v, buf);
    return;
  }
  if (c->kind == K_MIND) {
    int i = UI.mind_sel;
    switch (c->slot) {
    case 0: vg_itoa(i + 1, buf); scat(buf, " / "); { char n2[4]; scat(buf, vg_itoa(MIND_N, n2)); } return;
    case 1: mind_roman(i, buf); scat(buf, "  "); { char n2[12]; mind_chord_name(i, n2); scat(buf, n2); } return;
    case 2: scpy(buf, MC_NAMES[(MIND_CH(i) >> 8 & 15) % MC_COUNT]); return;
    default: scpy(buf, MLEN_NAMES[MIND_LEN]); return;
    }
  }
  float v = ctl_get(c);
  if (c->kind == K_TP && c->slot == -2 && choice(v, NMDST) >= D_SLOT0) {   /* a matrix target in the engine: its knob's name */
    const char *nm = slot_name(choice(v, NMDST) - D_SLOT0); scpy(buf, nm ? nm : "NOT USED"); return; }
  if (c->kind == K_SONG && c->slot == 0) { vg_itoa((int)(v + 0.5f), buf); return; }
  if (c->fmt == F_CH && c->n) {
    int i = choice(v, c->n);
    if (c->ch) scpy(buf, c->ch[i]);
    else if (c->kind == K_DP && c->slot == DK_MODEL) scpy(buf, DMODEL_NAMES[drum_type(UI.track, UI.row)][i]);
    else vg_itoa(i, buf);
    return;
  }
  if (c->fmt == F_SEMI) { int s = choice(v, 49) - 24; if (s > 0) { buf[0] = '+'; vg_itoa(s, buf + 1); } else vg_itoa(s, buf); return; }
  if (c->fmt == F_BIP) { int s = (int)((v - 0.5f) * 200.0f + (v >= 0.5f ? 0.5f : -0.5f)); if (s > 0) { buf[0] = '+'; vg_itoa(s, buf + 1); } else vg_itoa(s, buf); return; }
  vg_itoa((int)(v * 100.0f + 0.5f), buf);
}

/* the tools: DATA picks one, the encoders are its values; it applies at once and again with every turn (a live
   preview), ENTER keeps it, RETURN takes it back */
static void tool_param_turn(int p, int d)
{
  int k = UI.tool; const tool_def *td = &TOOLS[k];
  if (!td->param[p][0]) return;
  int n = tool_nchoice(k, p);
  float *v = &UI.tool_p[k][p];
  *v = clampf(*v + (n > 1 ? (float)d / (float)(n - 1) : (float)d * 0.02f), 0, 1);
  if (UI.tool_live) undo_pop();
  if (tool_apply(UI.track, UI.sel_clip, UI.row, k, UI.tool_p[k])) UI.tool_live = 1;
  else { UI.tool_live = 0; ui_toast("NOT FOR DRUMS"); }
}
static void tool_text(int p, char *buf)
{
  int k = UI.tool; const tool_def *td = &TOOLS[k];
  buf[0] = 0; if (!td->param[p][0]) return;
  int n = tool_nchoice(k, p); float v = UI.tool_p[k][p];
  if (n > 1) scpy(buf, TOOL_CHOICES[k][p][choice(v, n)]);
  else vg_itoa((int)(v * 100.0f + 0.5f), buf);
}
static void step_edit(int k, int d)
{
  step_t *s = cur_step();
  int vel = S_VEL(*s), len = S_LEN(*s), off = S_OFF(*s), rep = S_REP(*s), ramp = S_RAMP(*s);
  int pitch = S_PITCH(*s), ch = S_CHANCE(*s), cond = S_COND(*s), dev = S_DEV(*s);
  if (!vel && k != 0) { vel = 100; }
  switch (k) {
  case 0: vel = clampi(vel + d * 4, 0, 127); break;
  case 1: len = clampi((len ? len : 16) + d * 4, 1, 255); break;
  case 2: pitch = clampi(pitch + d, -48, 48); break;
  case 3: ch = clampi(ch + d * 5, 0, 100); break;
  case 4: off = clampi(off + d * 4, -64, 64); break;
  case 5: rep = clampi(rep + d, 1, 16); break;
  case 6: ramp = clampi(ramp + d, -8, 7); break;
  case 7: dev = clampi(dev + d * 4, 0, 100); break;
  case 8: cond = (cond + d + C_COUNT * 4) % C_COUNT; break;
  case 9: case 11: { int sl[NLK]; float vl[NLK]; int nl = step_locks(UI.track, LOCK_REF(UI.sel_clip, UI.row, UI.cursor), sl, vl);
    if (nl) UI_LOCK_I = (UI_LOCK_I % nl + d + nl) % nl; else ui_toast("HOLD THE STEP, TURN A KNOB"); return; }
  case 10: { int sl[NLK]; float vl[NLK]; int nl = step_locks(UI.track, LOCK_REF(UI.sel_clip, UI.row, UI.cursor), sl, vl);
    if (!nl) { ui_toast("HOLD THE STEP, TURN A KNOB"); return; }
    int i = UI_LOCK_I % nl; undo_push(UI.track, UI.sel_clip); lock_set(UI.track, UI.sel_clip, UI.row, UI.cursor, sl[i], clampf(vl[i] + (float)d * 0.01f, 0, 1)); UI.dirty = 1; return; }
  }
  if (k < 9) { s->a = s_pack_a(vel, len == 16 ? 0 : len, off, rep, ramp); s->b = s_pack_b(pitch, ch, cond, dev); }
  cur_clip()->used = 1;
}
static void row_edit(int k, int d)
{
  clip_t *cl = cur_clip(); row_t *r = &cl->row[UI.row];
  int len = R_LEN(*r), rate = R_RATE(*r), dir = R_DIR(*r), sw = R_SWING(*r), note = R_NOTE(*r), grp = R_GROUP(*r), mute = R_MUTE(*r), solo = R_SOLO(*r);
  switch (k) {
  case 0: len = clampi(len + d, 1, NSTEP); break;
  case 1: rate = clampi(rate + d, 0, RT_COUNT - 1); break;
  case 2: dir = (dir + d + DIR_COUNT * 4) % DIR_COUNT; break;
  case 3: sw = clampi(sw + d * 2, 0, 100); break;
  case 4: note = clampi(note + d, 0, 127); break;
  case 5: grp = clampi(grp + d, 0, 3); break;
  case 6: mute = d > 0; break;
  case 7: { int nl = clampi(len + d, 1, NSTEP); for (int rr = 0; rr < NROW; rr++) cl->row[rr].a = r_pack_a(nl, R_RATE(cl->row[rr]), R_DIR(cl->row[rr]), R_SWING(cl->row[rr])); cl->length = (uint32_t)nl; return; }
  }
  r->a = r_pack_a(len, rate, dir, sw); r->b = r_pack_b(note, mute, solo, grp);
  uint32_t mx = 1; for (int rr = 0; rr < NROW; rr++) if ((uint32_t)R_LEN(cl->row[rr]) > mx) mx = (uint32_t)R_LEN(cl->row[rr]);
  cl->length = mx;
}

/* a held step on a sound page: the knob writes that step's lock (up to four per step) */
static int lock_slot_of(const ctl *c) { return c->kind == K_DP ? UI.row * DSLOTS + c->slot : tp_slot(c); }
static int held_lock(const ctl *c, float *v)
{
  if (!UI.held_step || UI.page == PG_SEQ || (c->kind != K_TP && c->kind != K_DP)) return 0;
  return lock_find(UI.track, UI.sel_clip, UI.row, UI.held_step - 1, lock_slot_of(c), v);
}
static void lock_turn(const ctl *c, float d)
{
  int st = UI.held_step - 1, slot = lock_slot_of(c);
  float v; if (!lock_find(UI.track, UI.sel_clip, UI.row, st, slot, &v)) v = SONG.trk[UI.track].p[slot];
  float step = (c->fmt == F_CH && c->n > 1) ? 1.0f / (float)(c->n - 1) * (d > 0 ? 1.0f : -1.0f) : d * (UI.shift ? 0.002f : 0.01f);
  clip_t *cl = cur_clip(); step_t *s = &cl->st[UI.row][st];
  if (!UI.held_edit) undo_push(UI.track, UI.sel_clip);
  if (!S_VEL(*s)) { s->a = s_pack_a(100, 0, 0, 1, 0); s->b = s_pack_b(0, 100, C_ALWAYS, 0); cl->used = 1; }
  if (!lock_set(UI.track, UI.sel_clip, UI.row, st, slot, clampf(v + step, 0, 1))) ui_toast("4 LOCKS MAX");
  UI.held_edit = 1; UI.dirty = 1;
}

int UI_CURVE_SLOT = -1, UI_CURVE_TRACK = -1; const char *UI_CURVE_NAME = "";
/* KEY or SCALE turned: a synth row still on its scale step moves to the same step of the new scale (rows you set stay) */
static void rows_follow(int ok, int os)
{
  for (int t = 0; t < NT; t++) { int e = (int)SONG.trk[t].engine; if (e == E_DRUM || e == E_OBJ) continue;
    for (int c = 0; c < NCLIP; c++) for (int r = 0; r < NROW; r++) { row_t *rw = &SONG.clip[t][c].row[r]; int nt = R_NOTE(*rw);
      for (int base = 24; base <= 72; base += 12) if (nt == scale_note(os, ok, r, base)) {
        rw->b = (rw->b & ~0x7Fu) | (uint32_t)scale_note((int)SONG.scale, (int)SONG.key, r, base); break; } } }
}
static void ctl_turn(const ctl *c, float d)
{
  if (!c->name || c->kind == K_NONE) return;
  if (c->kind == K_TP || c->kind == K_DP) { UI_CURVE_SLOT = lock_slot_of(c); UI_CURVE_NAME = c->name; UI_CURVE_TRACK = UI.track; }
  int id = d > 0 ? 1 : -1;
  UI.dirty = 1;
  if (c->kind == K_STEP) { step_edit(c->slot, id); return; }
  if (c->kind == K_ROW) { row_edit(c->slot, id); return; }
  if (c->kind == K_TOOL) { tool_param_turn(c->slot, id); return; }
  if (c->kind == K_MIND) {
    int i = UI.mind_sel, n = scale_tab((int)SONG.scale)[0];
    if (c->slot == 0) UI.mind_sel = (i + id + MIND_N) % MIND_N;
    else if (c->slot == 1) MIND_CH(i) = (MIND_CH(i) & ~15u) | (uint32_t)(((int)(MIND_CH(i) & 15) + id + n) % n);
    else if (c->slot == 2) MIND_CH(i) = (MIND_CH(i) & 15u) | (uint32_t)((((int)(MIND_CH(i) >> 8 & 15)) + id + MC_COUNT) % MC_COUNT) << 8;
    else mind_set((int)MIND_ON, (MIND_LEN + id + 4) % 4, MIND_N);
    return;
  }
  if (c->kind == K_SONG) {
    if (c->slot == 12) { SONG_DROP = (uint32_t)(((int)(SONG_DROP % NDROP) + id + NDROP) % NDROP); UI.dirty = 1; return; }
    if (c->slot == 0) param_set(0, clampf(SONG.bpm + (UI.shift ? 0.1f : 1.0f) * d, 60, 200));
    else if (c->slot == 1) param_set(1, clampf(SONG.swing + d * 0.01f, 0, 1));
    else if (c->slot == 6) {                 /* a new meter: rows a bar long (or two, or four) follow it */
      int ob = bar16(); SONG_METER = (uint32_t)(((int)(SONG_METER % NMETER) + id + NMETER) % NMETER); int nb = bar16();
      for (int t = 0; t < NT; t++) for (int k = 0; k < NCLIP; k++) { clip_t *cl = &SONG.clip[t][k];
        for (int r = 0; r < NROW; r++) { int L = R_LEN(cl->row[r]); for (int m = 1; m <= 4; m *= 2) if (L == ob * m && nb * m <= NSTEP) {
          cl->row[r].a = r_pack_a(nb * m, R_RATE(cl->row[r]), R_DIR(cl->row[r]), R_SWING(cl->row[r])); break; } }
        if ((int)cl->length % ob == 0 && (int)cl->length / ob * nb <= NSTEP) cl->length = (uint32_t)((int)cl->length / ob * nb); }
      UI.dirty = 1; }
    else if (c->slot >= 8) { uint32_t *g = &SONG.gate_sel[c->slot - 8]; *g = (uint32_t)(((int)(*g & (NGATE - 1)) + id + NGATE) % NGATE); UI.dirty = 1; }
    else if (c->slot == 4) { SONG_TUNE = (uint32_t)(((int)SONG_TUNE + id + NTUNE) % NTUNE); UI.dirty = 1; }
    else if (c->slot == 5) { int ct = clampi((int)(int32_t)SONG_CENTS + id, -100, 100); SONG_CENTS = (uint32_t)ct; UI.dirty = 1; }
    else { int ok = (int)SONG.key, os = (int)SONG.scale;
      if (c->slot == 2) param_set(2, (float)((ok + id + 12) % 12)); else param_set(3, (float)((os + id + NSCALE) % NSCALE));
      rows_follow(ok, os); }
    return;
  }
  float step = (c->fmt == F_CH && c->n > 1) ? 1.0f / (float)(c->n - 1) * (float)id : (c->fmt == F_SEMI ? (float)id / 48.0f : d * (UI.shift ? 0.002f : 0.01f));
  float v = clampf(ctl_get(c) + step, 0, 1);
  track_t *tr = &SONG.trk[UI.track];
  switch (c->kind) {
  case K_TP: { int s = tp_slot(c); tr->p[s] = v;
               viz_touch(s == SL_CUT || s == SL_RES ? VT_FILTER : s == SL_A_POS || s == SL_B_POS ? VT_TABLE : s == SL_DRIVE ? VT_DRIVE : VT_OTHER, v, d); if (s >= SL_MAC0 && s < SL_MAC0 + 4) { vibe_param_set(P_MAC0 + UI.track * 4 + s - SL_MAC0, v); mac_route(tr, s - SL_MAC0); }
               if (tr->engine == E_GRAIN && s == G_SRC) grain_texture(UI.track, choice(v, 4) == 3 ? 0 : choice(v, 4)); break; }
  case K_DP: tr->p[UI.row * DSLOTS + c->slot] = v; break;
  case K_UI: if (c->slot == 0) UI.mslot = choice(v, 8); else { UI.fold = v > 0.5f; } break;
  case K_LFOF: { uint32_t *sp = &tr->spare[1]; int sh = 8 * c->slot; *sp = (*sp & ~(255u << sh)) | (uint32_t)(v * 255.0f + 0.5f) << sh; break; }
  case K_MAS: param_set(P_DLY_TIME + c->slot, c->slot == M_DLY_TIME ? v * 3.0f : v); break;
  case K_TRK: { int t = c->slot < 0 ? UI.track : c->slot / 4, k = c->slot < 0 ? c->slot + 4 : c->slot % 4;
    if (k == 0) param_set(P_MIX0 + t * 4, v); else if (k == 1) param_set(P_MIX0 + t * 4 + 1, v * 2 - 1);
    else if (k == 2) SONG.trk[t].send_dly = v; else SONG.trk[t].send_rev = v; break; }
  case K_FX: tr->fx[UI.bank[PG_FX]].p[c->slot] = v; viz_touch(VT_FX, v, d); break;
  case K_LAB: lab_set(UI.lab_u, c->slot, v); UI.dirty = 1; break;
  case K_IO: io_set(c->slot, (int)(v * (float)(c->n - 1) + 0.5f)); break;
  case K_SCENE: { uint32_t *f = &SONG.scene_follow[UI.sel_clip]; int i = (int)(v * (float)(c->n - 1) + 0.5f);
    if (c->slot == 3) { SONG_SCN[UI.sel_clip] = (uint8_t)(i == UI.sel_clip ? 0 : i + 1); sc_then_fill(); UI.dirty = 1; break; }
    uint32_t th = *f & 0xFF, br = *f >> 8 & 0xFF, st = *f >> 16 & 1;
    if (c->slot == 0) { th = (uint32_t)i; if (!br) br = 8; } else if (c->slot == 1) br = 1u << i; else st = (uint32_t)i;
    *f = th | br << 8 | st << 16; UI.dirty = 1; break; }
  }
}

/* ================================================================================================================ */
/* the demo: it plays by itself, scenes and tricks, until anything is touched                                        */
/* ================================================================================================================ */
static int demo_song, demo_next_trick, demo_trick_off, demo_since;
static void demo_stop(void)
{
  if (!UI.demo) return;
  UI.demo = 0; REQ.demo = 0;
  for (int i = 0; i < TR_COUNT; i++) param_set(P_TR0 + i, 0);
  ui_toast("YOUR TURN");
}
static void demo_tick(void)
{
  if (!UI.demo) return;
  int f = UI.frame;
  if (f >= demo_trick_off && demo_trick_off) { for (int i = 0; i < TR_COUNT; i++) param_set(P_TR0 + i, 0); demo_trick_off = 0; }
  if (f >= demo_next_trick) {
    static const int PICK[10] = { TR_GATE1, TR_ALT, TR_FREEZE, TR_GATE3, TR_TALK, TR_STUTTER, TR_GATE2, TR_UP, TR_HP, TR_DIVE };
    int k = PICK[(unsigned)(f / 7) % 10];
    param_set(P_TR0 + k, 1);
    demo_trick_off = f + 60 + (int)(vd_rand() % 90);
    demo_next_trick = f + 400 + (int)(vd_rand() % 500);
    static const char *const SAY[10] = { "GATE", "ALTERNATE", "FREEZE", "GATE", "TALK", "STUTTER", "GATE", "TWIST UP", "HIGH PASS", "DIVE" };
    ui_toast(k >= TR_GATE1 && k < TR_GATE1 + 4 ? gate_name(k - TR_GATE1) : SAY[(unsigned)(f / 7) % 10]);
    if ((vd_rand() & 7) == 0) { REQ.build_req++; UI.builds++; }
  }
  if (f > demo_since && (f - demo_since) % (60 * 150) == 0) { /* every two and a half minutes after the pick, the next song */
    demo_song = (demo_song + 1) % NDEMO; demo_build(demo_song); params_from_song();
    char b[32] = "DEMO: "; scat(b, DEMO_NAMES[demo_song]); ui_toast(b);
  }
}

/* ================================================================================================================ */
/* the start screen: CONTINUE, NEW SONG, a demo, HOW TO PLAY. Nothing plays until one is picked                      */
/* ================================================================================================================ */
#define NSTART (3 + NDEMO)
static void labels(void); static void page_set(int p); static void play_note(int note, int vel, int on);
static int start_ok(int i) { return i != 0 || UI.start_has; }
static void start_open(void) { UI.start = 1; UI.help = 0; UI.clips = 0; UI.mind = 0; UI.lab = 0; MIND_LIVE = -1; if (!start_ok(UI.start_sel)) UI.start_sel = 1; labels(); }
static void start_pick(int i)
{
  if (!start_ok(i)) return;
  if (i == NSTART - 1) { UI.start = 2; return; }
  UI.start = 0; UI.start_has = 1;
  if (i == 1) {                                               /* NEW SONG: stopped, every clip empty */
    if (REQ.play & 1) REQ.play++;
    demo_stop(); song_new(); params_from_song(); page_set(PG_SEQ); ui_toast("NEW SONG");
    REQ.scene_req = ((REQ.scene_req >> 8) + 1) << 8 | 1u; return; }
  if (i >= 2) {                                               /* a demo: it plays by itself until anything is touched */
    demo_song = i - 2; demo_build(demo_song); params_from_song(); page_set(PG_SOUND);
    UI.demo = 1; REQ.demo = 1; demo_next_trick = UI.frame + 400; demo_trick_off = 0; demo_since = UI.frame;
    REQ.scene_req = ((REQ.scene_req >> 8) + 1) << 8 | 1u; if (!(REQ.play & 1)) REQ.play++;
    char t[32] = "DEMO: "; scat(t, DEMO_NAMES[demo_song]); ui_toast(t); return; }
  labels(); ui_toast("YOUR SONG");                            /* CONTINUE: the song as it was, PLAY plays it */
}
static void start_event(const vibe_event *e)
{
  if (e->type == VIBE_EV_KEY || e->type == VIBE_EV_NOTE) {        /* the keys still play the sound behind */
    play_note(e->type == VIBE_EV_KEY ? 48 + UI.octave * 12 + e->id : e->id, clampi((int)(e->value * 127), 1, 127), e->down); return; }
  if (UI.start == 2) {                                         /* HOW TO PLAY: anything goes back */
    if ((e->type == VIBE_EV_BUTTON && e->down && e->id != VB_SHIFT) || (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_DOWN)) UI.start = 1;
    return; }
  if (e->type == VIBE_EV_ENCODER && (e->id == VE_DATA || e->id == VE_B)) {
    int d = e->value > 0 ? 1 : -1, i = UI.start_sel;
    do i = (i + d + NSTART) % NSTART; while (!start_ok(i));
    UI.start_sel = i; return; }
  if (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_DOWN) {
    int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e);
    if (x >= 200 && y >= 62) { int i = (y - 62) / 22; if (i >= 0 && i < NSTART && start_ok(i)) { UI.start_sel = i; start_pick(i); } }
    return; }
  if (e->type != VIBE_EV_BUTTON) return;
  if (e->id == VB_SHIFT) { UI.shift = e->down; return; }
  if (!e->down) return;
  switch (e->id) {
  case VB_ENTER: case VB_DATA_PUSH: case VB_PLAY: start_pick(UI.start_sel); break;
  case VB_F1: start_pick(0); break;
  case VB_F2: start_pick(1); break;
  case VB_F3: start_pick(UI.start_sel >= 2 && UI.start_sel < NSTART - 1 ? UI.start_sel : 2); break;
  case VB_F4: start_pick(NSTART - 1); break;
  case VB_OCT_DOWN: UI.octave = clampi(UI.octave - 1, -3, 3); break;
  case VB_OCT_UP: UI.octave = clampi(UI.octave + 1, -3, 3); break;
  case VB_STOP: if (REQ.play & 1) REQ.play++; break;
  case VB_RETURN: case VB_HOME: if (UI.start_has) start_pick(0); break;   /* back to the song, if there is one */
  default:
    if (e->id >= VB_K1 && e->id <= VB_K6 && UI.start_has) { UI.start = 0; page_set(e->id - VB_K1); }
    else ui_toast("PICK ONE: DATA, THEN ENTER");
  }
}

/* ================================================================================================================ */
/* events                                                                                                            */
/* ================================================================================================================ */
static int canvas_touch(int id, int x, int y);
/* the MOD key: which page and bank F1-F6 open. A synth: AMP ENV, ENV 2 (again: RESPONSE), LFO 1, LFO 2, MATRIX, MACROS.
   Drums: DECAY, LEVEL, TUNE, PAN, each sounds 1-4 then (again) 5-8. Objects: their four banks. -1: nothing on that key */
static int modf(int k, int *pg, int *b)
{
  int cp = UI.page, cb = UI.bank[cp] & 7, e = (int)SONG.trk[UI.track].engine;
  if (e == E_OBJ) { if (k > 3) return 0; *pg = PG_MOD; *b = k; return 1; }
  if (e == E_DRUM) { if (k > 3) return 0; int p = k < 2 ? PG_ENV : PG_MOD, b0 = (k & 1) * 2;
    *pg = p; *b = cp == p && cb == b0 ? b0 + 1 : b0; return 1; }
  if (k == 0) { *pg = PG_ENV; *b = 0; return 1; }
  if (k == 1) { *pg = PG_ENV; *b = cp == PG_ENV && cb == 1 ? 2 : 1; return 1; }
  *pg = PG_MOD; *b = k - 2; return 1;
}
static const char *mod_label(int k)
{
  int e = (int)SONG.trk[UI.track].engine;
  if (e == E_OBJ) return k < 4 ? B_OBJ[k].name : "";
  if (e == E_DRUM) { static const char *const D[4] = { "DECAY", "LEVEL", "TUNE", "PAN" }; return k < 4 ? D[k] : ""; }
  static const char *const S[6] = { "AMP ENV", "ENV 2", "LFO 1", "LFO 2", "MATRIX", "MACROS" };
  if (k == 1 && UI.page == PG_ENV && (UI.bank[PG_ENV] & 7) == 2) return "RESPONSE";
  return S[k];
}
static void labels(void)
{
  sc_then_fill();
  for (int i = 0; i < 6; i++) vibe_label(VB_K1 + i, KNAME[i]);
  int pg = UI.page, n = nbanks(pg);
  for (int i = 0; i < 6; i++) {
    const char *s = "";
    if (UI.over == OV_FILE) { static const char *const FL[6] = { "SAVE", "LOAD", "NEW / DEMOS", "RECORD WAV", "NAME", "BACK" }; s = FL[i]; }
    else if (UI.over == OV_NAME) { static const char *const NL[6] = { "DELETE", "SPACE", "CLEAR", "", "", "DONE" }; s = NL[i]; }
    else if (UI.over == OV_BROWSE) { static const char *const BL[6] = { "SAVE SOUND", "", "", "", "KEEP", "CANCEL" }; s = BL[i]; }
    else if (UI.start) { static const char *const ST_[6] = { "CONTINUE", "NEW SONG", "DEMO", "HOW TO", "", "" }; s = i == 0 && !UI.start_has ? "" : ST_[i]; }
    else if (UI.lab) { static const char *const LB_[6] = { "LAYER", "SPECTRUM", "SHAPE", "ON OSC A", "ON OSC B", "RESET" }; s = LB_[i]; }
    else if (UI.mind) { static const char *const MB_[6] = { "ON / OFF", "FOLLOW", "ALL TRACKS", "DICE", "STYLE", "BACK" }; s = MB_[i]; }
    else if (UI.clips) { static const char *const CB_[6] = { "CLIP 1", "CLIP 2", "CLIP 3", "CLIP 4", "CLIP 5", "CLIP 6" }; s = CB_[i]; }
    else if (pg == PG_ENV || pg == PG_MOD) s = mod_label(i);
    else if (pg == PG_HOME) s = i < 4 ? B_HOME[i].name : i == 4 ? "FILE" : "MIND";
    else if (i < n) { int keep = UI.bank[pg]; UI.bank[pg] = keep == 6 + i ? keep : i; const bank *b = cur_bank(0); s = b->name; UI.bank[pg] = keep; }
    vibe_label(VB_F1 + i, s[0] ? s : " ");          /* an F key with nothing on this page: blank, not "F4" */
  }
}
static int back_pg[8], back_n, going_back; static uint32_t page_seq;   /* RETURN: the pages you came from, and what was changed since */
static void page_set(int p)
{
  p = (p + PG_COUNT) % PG_COUNT;
  if (p != UI.page && !going_back) { if (back_n == 8) { for (int i = 1; i < 8; i++) back_pg[i - 1] = back_pg[i]; back_n = 7; } back_pg[back_n++] = UI.page; }
  if (p != UI.page) page_seq = UNDO_SEQ;
  UI.page = p; UI.help = 0; labels();
}
void ui_init(void)
{
  UI.page = PG_SOUND; UI.octave = 0; UI.sel_clip = 0; UI.fold = 1;
  for (int k = 0; k < NTOOL; k++) for (int p = 0; p < 4; p++) UI.tool_p[k][p] = TOOLS[k].def[p];
  vf_mode(VF_ON_HOLD); vf_shift_walk(1); vf_clicks(1);
  labels();
}

static void track_set(int t)
{
  UI.track = (t + NT) % NT;
  vibe_param_set(P_SELECT, (float)(UI.track + 1));
  if (UI.row >= NROW) UI.row = 0;
  UI.step_page = 0; UI.cursor &= 15;
  int c = VZ.cur_clip[UI.track]; if (c >= 0) UI.sel_clip = c;
  UI.tool_live = 0;
  labels();
  char b[32]; char n[4]; scpy(b, "TRACK "); scat(b, vg_itoa(UI.track + 1, n)); scat(b, " "); scat(b, SONG.trk[UI.track].name[0] ? SONG.trk[UI.track].name : ENGINE_NAMES[SONG.trk[UI.track].engine]); ui_toast(b);
}

/* a note from the keys or the pads: FREEZE held plays the frozen sound instead; recording writes it into the clip */
static void play_note(int note, int vel, int on)
{
  if ((REQ.trick >> TR_FREEZE & 1) || (REQ.trick >> TR_FREEZE_ALL & 1)) {
    if (on) REQ.freeze_pitch = (float)(note - (60 + UI.octave * 12));
    return;
  }
  /* a key ends the note it started, on the track it started it on: folding, a new track or a new scale in between
     would otherwise leave it hanging */
  static uint8_t started[128], started_t[128];
  int key = clampi(note, 0, 127);
  if (!on) { if (started[key]) { live_push(started_t[key], started[key] - 1, vel, 0); started[key] = 0; } return; }
  if (started[key]) live_push(started_t[key], started[key] - 1, 0, 0);
  if (UI.fold && !is_drum()) note = scale_fold((int)SONG.scale, (int)SONG.key, note);
  note = clampi(note, 0, 127);
  started[key] = (uint8_t)(note + 1); started_t[key] = (uint8_t)UI.track;
  live_push(UI.track, note, vel, on);
  if (UI.rec && VZ.playing) { if (rec_note(UI.track, note, vel, UI.fold, (int)SONG.scale, (int)SONG.key) >= 0) UI.dirty = 1; }
}

/* ---- automation and the hand: a knob turned over a lane of the playing clip takes it over until the clip starts again ---- */
static int ctl_aut_slot(const ctl *c) { return c->kind == K_TP ? tp_slot(c) : c->kind == K_DP ? UI.row * DSLOTS + c->slot : -1; }
static int aut_lane(int t, int slot)              /* the lane (0, 1) of the playing clip that moves this slot now, or -1 */
{
  int c = VZ.cur_clip[t]; if (c < 0 || slot < 0 || !VZ.playing) return -1;
  const clip_t *cl = &SONG.clip[t][c];
  for (int k = 0; k < 2; k++) if (cl->aut_slot[k] == (uint32_t)slot + 1) {
    uint32_t h = AUT_HOLD[t]; if (h >> 8 == (AUT_LAUNCH[t] & 0xFFFFFFu) && (h >> k & 1)) return -1;
    return k; }
  return -1;
}
static int aut_take(int t, int slot)
{
  if (UI.rec) return 0;                           /* recording: the hand writes the lane instead */
  int k = aut_lane(t, slot); if (k < 0) return 0;
  uint32_t n = AUT_LAUNCH[t] & 0xFFFFFFu, h = AUT_HOLD[t], lanes = h >> 8 == n ? h & 3u : 0u;
  AUT_HOLD[t] = (lanes | 1u << k) | n << 8;
  return 1;
}
void ui_take_knob(int t, int slot) { demo_stop(); aut_take(t, slot); }   /* a knob moved from the stage: the hand wins too */
static void trick_pad(int pad, int down)
{
  if (down) { int any = 0; for (int t = 0; t < NT; t++) any |= aut_take(t, AUT_TRICKS); if (any) ui_toast("CLIP TRICKS PAUSED TILL IT STARTS AGAIN"); }
  int k = pad;
  if (down) {
    if (UI.shift) { UI.latched[pad] = !UI.latched[pad]; param_set(P_TR0 + k, UI.latched[pad] ? 1.0f : 0.0f); return; }
    UI.latched[pad] = 0; param_set(P_TR0 + k, 1);
    if (k == TR_FREEZE || k == TR_FREEZE_ALL) REQ.freeze_pitch = 0;
  } else if (!UI.latched[pad]) param_set(P_TR0 + k, 0);
}

void ui_play(int t, int note, int vel, int on)
{
  if (on) demo_stop();
  if ((REQ.trick >> TR_FREEZE & 1) || (REQ.trick >> TR_FREEZE_ALL & 1)) { if (on) REQ.freeze_pitch = (float)(note - 60); return; }
  live_push(t, note, vel, on);
  if (on && UI.rec && VZ.playing) { if (rec_note(t, note, vel, 0, (int)SONG.scale, (int)SONG.key) >= 0) UI.dirty = 1; }
}
void ui_trick(int k, int down) { if (down) demo_stop(); trick_pad(k, down); }
void ui_track(int t) { demo_stop(); track_set(t); }
void ui_wake(void) { demo_stop(); }
void ui_scene(int s) { demo_stop(); REQ.scene_req = ((REQ.scene_req >> 8) + 1) << 8 | (uint32_t)(s + 1); ui_toast(scene_name(s)); }

static void step_toggle(int st, float vel)
{
  clip_t *cl = cur_clip(); step_t *s = &cl->st[UI.row][st];
  undo_push(UI.track, UI.sel_clip);
  if (S_VEL(*s)) { s->a = s->b = 0; lock_clear(UI.track, UI.sel_clip, UI.row, st); }
  else { s->a = s_pack_a(clampi((int)(vel * 127.0f), 40, 127), 0, 0, 1, 0); s->b = s_pack_b(0, 100, C_ALWAYS, 0); }
  if (R_LEN(cl->row[UI.row]) <= st) {   /* a step past the end makes the row longer */
    cl->row[UI.row].a = r_pack_a(st + 1, R_RATE(cl->row[UI.row]), R_DIR(cl->row[UI.row]), R_SWING(cl->row[UI.row]));
    if (cl->length < (uint32_t)st + 1) cl->length = (uint32_t)st + 1;
  }
  cl->used = 1; UI.dirty = 1;
}

static void pad_event(int pad, int down, float vel)
{
  if (pad < 0 || pad > 15) return;
  UI.pads_held[pad] = down;
  if (!down && UI.held_step && UI.page != PG_SEQ && UI.held_step - 1 - UI.step_page * 16 == pad) { UI.held_step = 0; return; }
  if (UI.mind) {                                    /* MIND: hold a chord (top eight), the tracks' follow (bottom eight) */
    if (pad < 8) { if (down) { if (pad < MIND_N) { MIND_LIVE = pad; UI.mind_sel = pad; } } else if (MIND_LIVE == pad) MIND_LIVE = -1; return; }
    if (!down) return;
    { int t = pad - 8; SONG.trk[t].spare[0] = (SONG.trk[t].spare[0] & ~3u) | (uint32_t)((TRK_FOLLOW(t) + 1) % MF_COUNT); UI.dirty = 1;
      char b[24]; scpy(b, "TRACK "); char n2[4]; scat(b, vg_itoa(t + 1, n2)); scat(b, ": "); scat(b, MF_NAMES[TRK_FOLLOW(t)]); ui_toast(b); }
    return;
  }
  if (UI.clips) {                                   /* performing: the top eight launch scenes, the bottom eight mute */
    if (!down) return;
    if (pad < 8) { REQ.scene_req = ((REQ.scene_req >> 8) + 1) << 8 | (uint32_t)(pad + 1); ui_toast(scene_name(pad)); }
    else { int t = pad - 8; param_set(P_MIX0 + t * 4 + 2, SONG.trk[t].mute ? 0.0f : 1.0f); }
    return;
  }
  if (UI.layout == 2 && UI.page != PG_SEQ && UI.page != PG_MIX && UI.page != PG_FX && !is_drum()) {   /* SLICES: 16 places in the sound */
    track_t *tr = &SONG.trk[UI.track];
    if (down) {
      if (tr->engine == E_CANVAS) {                       /* top row: the column, then four lanes, then which emitter */
        int k = UI.bank[PG_SOUND] < NEM ? UI.bank[PG_SOUND] : 0;
        if (pad < 8) tr->p[CV_X[k]] = ((float)pad + 0.5f) / 8.0f;
        else if (pad < 12) tr->p[CV_Y[k]] = (float)(pad - 8) / 3.0f;
        else { UI.bank[PG_SOUND] = pad - 12; labels(); return; }
      }
      if (tr->engine == E_GRAIN) { tr->p[G_POS] = (float)pad / 15.0f; viz_touch(VT_OTHER, tr->p[G_POS], 1); }
      else if (tr->engine == E_WAVE || tr->engine == E_PAD || tr->engine == E_BASS) { tr->p[SL_A_POS] = (float)pad / 15.0f; viz_touch(VT_TABLE, tr->p[SL_A_POS], 1); }
      UI.dirty = 1;
    }
    play_note(scale_note((int)SONG.scale, (int)SONG.key, 0, 48 + UI.octave * 12), clampi((int)(vel * 127), 1, 127), down);
    return;
  }
  switch (UI.page) {
  case PG_SEQ: {                                   /* tap: on or off; hold and turn: edit that step */
    if (UI.layout == 1) {                          /* ROWS: the top eight are the rows (play, pick), the bottom eight steps of it */
      if (pad < 8) { if (down) { UI.row = pad; UI.held_step = 0; }
        int nt = is_drum() ? 60 + pad : R_NOTE(cur_clip()->row[pad]); play_note(nt, clampi((int)(vel * 127), 1, 127), down); return; }
      pad = UI.half * 8 + (pad - 8) - UI.step_page * 16;
    }
    int st = UI.step_page * 16 + pad;
    if (down) { UI.held_step = st + 1; UI.held_edit = 0; UI.cursor = st; return; }
    if (UI.held_step == st + 1) { if (!UI.held_edit) step_toggle(st, vel > 0 ? vel : 0.8f); UI.held_step = 0; }
    return; }
  case PG_MIX:
    if (!down) return;
    if (pad < 8) param_set(P_MIX0 + pad * 4 + 2, SONG.trk[pad].mute ? 0.0f : 1.0f);
    else param_set(P_MIX0 + (pad - 8) * 4 + 3, SONG.trk[pad - 8].solo ? 0.0f : 1.0f);
    return;
  case PG_FX: trick_pad(pad, down); return;
  default:
    if (is_drum()) { if (pad < 8) { if (down) UI.row = pad; play_note(60 + pad, clampi((int)(vel * 127), 1, 127), down); } else play_note(60 + pad - 8, clampi((int)(vel * 60), 1, 127), down); }
    else { int n = scale_note((int)SONG.scale, (int)SONG.key, pad < 8 ? pad : pad - 1, 48 + UI.octave * 12);
      play_note(n, clampi((int)(vel * 127), 1, 127), down); }
  }
}

/* a macro turned that moves nothing gets the obvious target: TONE the cutoff, DIRT the drive, MOTION the speed of
   LFO 1 (sent to the cutoff if it goes nowhere), SPACE the reverb send (audio.c adds it while it is unlinked) */
int mac_linked(const track_t *tr, int m)
{
  for (int k = 0; k < 8; k++) if (choice(tr->p[SL_MSRC0 + k], NMSRC) == 7 + m && choice(tr->p[SL_MDST0 + k], NMDST) && vd_absf(tr->p[SL_MAMT0 + k] * 2 - 1) > 0.02f) return k + 1;
  return 0;
}
static int mat_free(track_t *tr) { for (int k = 0; k < 8; k++) if (!choice(tr->p[SL_MSRC0 + k], NMSRC) || !choice(tr->p[SL_MDST0 + k], NMDST)) return k; return -1; }
static void mat_put(track_t *tr, int src, int dst, float amt) { int k = mat_free(tr); if (k < 0) return;
  tr->p[SL_MSRC0 + k] = choice_v(src, NMSRC); tr->p[SL_MDST0 + k] = choice_v(dst, NMDST); tr->p[SL_MAMT0 + k] = 0.5f + amt * 0.5f; }
void mac_route(track_t *tr, int m)
{
  if (tr->engine == E_DRUM || tr->engine == E_OBJ || m == 3 || mac_linked(tr, m)) return;
  static const int DST[3] = { D_CUT, D_DRIVE, D_L1R };
  if (m == 2) { int lf = 0; for (int k = 0; k < 8; k++) if (choice(tr->p[SL_MSRC0 + k], NMSRC) == 2 && choice(tr->p[SL_MDST0 + k], NMDST)) lf = 1;
    if (!lf) mat_put(tr, 2, D_CUT, 0.4f); }
  mat_put(tr, 7 + m, DST[m], m == 0 ? 0.7f : 0.8f);
}
const char *mac_target(const track_t *tr, int m)
{
  if (tr->engine == E_DRUM || tr->engine == E_OBJ) return "-";
  int k = mac_linked(tr, m); if (!k) return m == 3 ? "REVERB" : m == 0 ? "CUTOFF" : m == 1 ? "DRIVE" : "LFO1 RATE";
  int d = choice(tr->p[SL_MDST0 + k - 1], NMDST);
  if (d >= D_SLOT0) { const char *n = slot_name(d - D_SLOT0); return n ? n : "-"; }
  return MDST_NAMES[d];
}
static int PRE_AT[NT] = { -1, -1, -1, -1, -1, -1, -1, -1 }, PRE_ENG[NT];   /* the preset DATA last put on each track */
static void preset_turn(int d)
{
  track_t *tr = &SONG.trk[UI.track];
  undo_track(UI.track, 1, (uint32_t)UI.frame);      /* RETURN: back to the sound before you browsed */
  if (d == 99 || d == -99) {                        /* SHIFT + F1 / F2: the engine */
    d = d > 0 ? 1 : -1;
    int e = ((int)tr->engine + d + E_COUNT) % E_COUNT;
    track_engine(UI.track, e);
    int i = 0; for (; ENGINE_NAMES[e][i] && i < 11; i++) tr->name[i] = ENGINE_NAMES[e][i]; tr->name[i] = 0;
    labels(); ui_toast(ENGINE_NAMES[e]); return;
  }
  static int cur[NT];
  if (tr->engine == E_DRUM) { cur[UI.track] = (cur[UI.track] + d + NKIT) % NKIT; kit_apply(UI.track, cur[UI.track]); char b[24] = "KIT "; scat(b, KIT_NAMES[cur[UI.track]]); ui_toast(b); return; }
  int n = preset_count((int)tr->engine); if (!n) return;
  cur[UI.track] = (cur[UI.track] + d + n) % n;
  preset_apply(UI.track, cur[UI.track]);
  PRE_AT[UI.track] = cur[UI.track]; PRE_ENG[UI.track] = (int)tr->engine;
  ui_toast(preset_name((int)tr->engine, cur[UI.track]));
}

static void data_turn(int d)
{
  switch (UI.page) {
  case PG_SOUND: preset_turn(d); break;
  case PG_MOD: UI.mslot = (UI.mslot + d + 8) % 8; break;
  case PG_HOME: UI.sel_clip = (UI.sel_clip + d + NCLIP) % NCLIP; break;
  case PG_FX: {
    int b = UI.bank[PG_FX];
    if (b < 3) { fxslot_t *fs = &SONG.trk[UI.track].fx[b]; fs->type = (uint32_t)(((int)fs->type + d + FX_COUNT) % FX_COUNT);
      for (int i = 0; i < 4; i++) fs->p[i] = FX_DEF[fs->type][i];
      labels(); ui_toast(FX_NAMES[fs->type]); }
    break; }
  case PG_SEQ: {
    if (UI.bank[PG_SEQ] == 5) { UI.tool = (UI.tool + d + NTOOL) % NTOOL; UI.tool_live = 0; ui_toast(TOOLS[UI.tool].name); break; }
    int len = (int)cur_clip()->length; if (len < 16) len = 16;
    UI.cursor = (UI.cursor + d + len) % len; UI.step_page = UI.cursor / 16; break; }
  default: track_set(UI.track + d);
  }
}

/* recording automation: the sound's slot a knob moved */
static void rec_knob(const ctl *c)
{
  if (!UI.rec || !VZ.playing) return;
  int slot = c->kind == K_TP ? tp_slot(c) : c->kind == K_DP ? UI.row * DSLOTS + c->slot : -1;
  if (slot < 0) return;
  if (rec_auto(UI.track, slot, SONG.trk[UI.track].p[slot])) UI.dirty = 1;
}

static void next_demo(void)
{
  demo_song = (demo_song + 1) % NDEMO; demo_build(demo_song); params_from_song(); UI.help = 0;
  REQ.scene_req = ((REQ.scene_req >> 8) + 1) << 8 | 1u; if (!VZ.playing) REQ.play++;
  char t[32] = "DEMO: "; scat(t, DEMO_NAMES[demo_song]); ui_toast(t); UI.dirty = 1;
}

static void seq_shift_f(int k)
{
  int t = UI.track, c = UI.sel_clip;
  switch (k) {
  case 0: page_copy(t, c, UI.step_page); ui_toast("PAGE COPIED"); break;
  case 1: ui_toast(page_paste(t, c, UI.step_page) ? "PAGE PASTED" : "COPY A PAGE FIRST"); break;
  case 2: ui_toast(clip_double(t, c) ? "DOUBLE LOOP" : "TOO LONG"); break;
  case 3: { int d = row_duplicate(t, c, UI.row); if (d >= 0) { UI.row = d; ui_toast("ROW DUPLICATED"); } else ui_toast("NO EMPTY ROW"); break; }
  case 4: row_solo(t, c, UI.row); ui_toast(R_SOLO(cur_clip()->row[UI.row]) ? "ROW SOLO" : "SOLO OFF"); break;
  case 5: clip_clear(t, c); ui_toast("CLIP CLEARED"); break;
  }
  UI.dirty = 1;
}

/* SEQ: how many pages of 16 the row has (LEFT / RIGHT go round them) */
static int seq_pages(void) { int m = 1; clip_t *cl = cur_clip(); for (int r = 0; r < NROW; r++) if (R_LEN(cl->row[r]) > m) m = R_LEN(cl->row[r]); int n = (m + 15) / 16; return n < 1 ? 1 : n > 8 ? 8 : n; }
/* ENV / MOD: SHIFT + F puts that bank's four knobs back to the engine's defaults */
static void bank_reset(int k)
{
  if (is_drum()) { ui_toast("DRUMS: A KIT ON SOUND > DATA"); return; }
  track_t *tr = &SONG.trk[UI.track];
  int keep = UI.bank[UI.page]; UI.bank[UI.page] = k; const bank *b = cur_bank(0); UI.bank[UI.page] = keep;
  static float dp[NP]; engine_defaults(UI.track, (int)tr->engine, dp);
  for (int i = 0; i < 4; i++) { const ctl *c = &b->c[i];
    if (c->kind == K_TP) { int sl = tp_slot(c); tr->p[sl] = dp[sl]; if (sl >= SL_MAC0 && sl < SL_MAC0 + 4) vibe_param_set(P_MAC0 + UI.track * 4 + sl - SL_MAC0, dp[sl]); }
    else if (c->kind == K_LFOF) tr->spare[1] &= ~(255u << (8 * c->slot)); }
  char t[32]; scpy(t, b->name); scat(t, " RESET"); ui_toast(t); UI.dirty = 1;
}
/* ================================================================================================================ */
/* screens over the page: FILE (save, load, new), NAME (letters), the instruments                                    */
/* ================================================================================================================ */
static char SLOTN[NSLOT][12]; static int SLOTU[NSLOT];
static char SNDN[NSND][12]; static int SNDU[NSND];
static track_t BROWSE_BAK;
static const char NCH[41] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -.&";
static char *name_target(void) { return UI.browse_from ? SONG_NAME : SONG.trk[UI.track].name; }
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void over_open(int o)
{
  UI.over = o; UI.over_arm = 0;
  if (o == OV_BROWSE) undo_track(UI.track, 2, (uint32_t)UI.frame);   /* RETURN after a new instrument: the old one */
  if (o == OV_FILE) { for (int i = 0; i < NSLOT; i++) SLOTU[i] = song_peek(i, SLOTN[i], 12); UI.over_sel = UI.slot; }
  if (o == OV_NAME) { UI.over_sel = 0; UI.name_pos = slen(name_target()); UI.over_arm = 9; }
  if (o == OV_BROWSE) { BROWSE_BAK = SONG.trk[UI.track]; UI.over_sel = (int)SONG.trk[UI.track].engine; for (int i = 0; i < NSND; i++) SNDU[i] = sound_peek(i, SNDN[i], 12); }
  labels();
}
static void over_close(void) { UI.over = 0; UI.over_arm = 0; labels(); }
static void browse_pick(int e)                           /* hear it at once; the name follows unless you named the track */
{
  track_t *tr = &SONG.trk[UI.track]; int old = (int)tr->engine;
  e = (e + E_COUNT + NSND) % (E_COUNT + NSND); UI.over_sel = e; UI.over_arm = 0;
  if (e >= E_COUNT) {                                     /* one of MY SOUNDS: hear it, or say how to fill it */
    if (SNDU[e - E_COUNT]) { sound_load(e - E_COUNT, tr); params_from_song(); UI.dirty = 1; ui_toast(SNDN[e - E_COUNT][0] ? SNDN[e - E_COUNT] : "MY SOUND"); }
    else ui_toast("EMPTY: F1 SAVES THIS SOUND HERE");
    return; }
  if (e == old) return;
  int own = tr->name[0] && !streq_(tr->name, ENGINE_NAMES[old]);
  track_engine(UI.track, e);
  if (!own) { int i = 0; for (; ENGINE_NAMES[e][i] && i < 11; i++) tr->name[i] = ENGINE_NAMES[e][i]; tr->name[i] = 0; }
  UI.dirty = 1;
}
static void name_type(char c)
{
  char *s = name_target();
  if (UI.over_arm == 9) { UI.over_arm = 0; if (c != 8) s[0] = 0; }        /* the first letter writes a new name over the old one */
  int n = slen(s);
  if (c == 8) { if (n) s[n - 1] = 0; } else if (n < 11) { s[n] = c; s[n + 1] = 0; }
  UI.dirty = 1;
}
static void over_f(int k)
{
  if (UI.over == OV_FILE) {
    int s = UI.over_sel; char t[40], n[4];
    if (k == 0) {
      if (SLOTU[s] && UI.over_arm != 1) { UI.over_arm = 1; ui_toast("SAVE AGAIN TO WRITE OVER IT"); return; }
      song_save(s); UI.slot = s; SLOTU[s] = song_peek(s, SLOTN[s], 12); UI.over_arm = 0;
      scpy(t, "SAVED IN SLOT "); scat(t, vg_itoa(s + 1, n)); ui_toast(t); return; }
    if (k == 1) {
      if (!SLOTU[s]) { ui_toast("THAT SLOT IS EMPTY"); return; }
      if (UI.over_arm != 2) { UI.over_arm = 2; ui_toast("LOAD AGAIN: THE SONG NOW GOES"); return; }
      if (song_load(s)) { params_from_song(); UI.slot = s; over_close(); ui_toast("LOADED"); } return; }
    if (k == 2) { over_close(); start_open(); return; }
    if (k == 3) { if (io_recording()) { io_record(0); ui_toast("SAVED: MANTRIS TAKE.WAV"); } else ui_toast(io_record(1) ? "RECORDING THE MIX" : "NO CARD TO RECORD TO"); return; }
    if (k == 4) { UI.browse_from = 1; over_open(OV_NAME); return; }
    over_close(); return;
  }
  if (UI.over == OV_NAME) {
    if (k == 0) name_type(8); else if (k == 1) name_type(' '); else if (k == 2) { name_target()[0] = 0; UI.dirty = 1; }
    else if (k == 5) { int back = UI.browse_from; over_close(); if (back) over_open(OV_FILE); }
    return;
  }
  if (UI.over == OV_BROWSE) {
    if (k == 0) {                                         /* SAVE: into the MY SOUNDS slot picked, or the first empty one */
      int s = UI.over_sel >= E_COUNT ? UI.over_sel - E_COUNT : -1;
      if (s < 0) { for (s = 0; s < NSND && SNDU[s]; s++) ; if (s == NSND) { ui_toast("ALL FULL: PICK ONE TO WRITE OVER"); return; } }
      if (SNDU[s] && UI.over_arm != 3) { UI.over_arm = 3; UI.over_sel = E_COUNT + s; ui_toast("F1 AGAIN: WRITE OVER IT"); return; }
      sound_save(s, &SONG.trk[UI.track]); SNDU[s] = sound_peek(s, SNDN[s], 12); UI.over_arm = 0; UI.over_sel = E_COUNT + s;
      BROWSE_BAK = SONG.trk[UI.track]; ui_toast("SAVED TO MY SOUNDS"); return; }
    if (k == 4) { over_close(); ui_toast(ENGINE_NAMES[SONG.trk[UI.track].engine]); }
    else if (k == 5) { SONG.trk[UI.track] = BROWSE_BAK; over_close(); ui_toast("AS IT WAS"); }
  }
}
static void over_data(int d)
{
  if (UI.over == OV_FILE) { UI.over_sel = (UI.over_sel + d + NSLOT) % NSLOT; UI.over_arm = 0; }
  else if (UI.over == OV_NAME) UI.over_sel = (UI.over_sel + d + 40) % 40;
  else if (UI.over == OV_BROWSE) browse_pick(UI.over_sel + d);
}
static void over_push(void)
{
  if (UI.over == OV_NAME) name_type(NCH[UI.over_sel]);
  else if (UI.over == OV_BROWSE) over_f(4);
  else if (UI.over == OV_FILE) ui_toast("F1 SAVES HERE, F2 LOADS IT");
}
static void over_touch(int x, int y)
{
  if (UI.over == OV_FILE) { if (y >= 104 && y < 104 + 4 * 34) { int s = (y - 104) / 34 + (x >= 240 ? 4 : 0); if (s != UI.over_sel) UI.over_arm = 0; UI.over_sel = s; } return; }
  if (UI.over == OV_NAME) { if (y >= 116 && y < 116 + 4 * 32 && x >= 10 && x < 470) { int c = (y - 116) / 32 * 10 + (x - 10) / 46; if (c >= 0 && c < 40) { UI.over_sel = c; name_type(NCH[c]); } } return; }
  if (UI.over == OV_BROWSE) {
    int e = -1;
    if (y >= BR_Y && y < BR_Y + 6 * BR_H) e = (y - BR_Y) / BR_H * 5 + clampi(x / 96, 0, 4);
    else if (y >= MS_Y && y < MS_Y + 22) e = E_COUNT + clampi(x / 60, 0, NSND - 1);
    if (e >= 0 && (e < E_COUNT || e >= E_COUNT)) { if (e == UI.over_sel && (e < E_COUNT || SNDU[e - E_COUNT])) over_f(4); else browse_pick(e); } }
}

/* ---- touching the page ------------------------------------------------------------------------------------------ */
static int seq_row_at(int y) { int i = (y - SQ_Y) / SQ_H; if (y < SQ_Y || i >= NROW) return -1; return is_drum() ? i : NROW - 1 - i; }
static void page_touch(int x, int y)
{
  if (UI.page == PG_HOME) {
    if (y >= 72 && y < 100 && x >= HT_X) { int t = (x - HT_X) / HT_W; if (t >= NT) return;
      if (t == UI.track) { UI.browse_from = 0; over_open(OV_NAME); } else track_set(t); return; }
    if (y >= HS_Y && y < HS_Y + NCLIP * HS_H) { int r = (y - HS_Y) / HS_H;
      if (x < HT_X) { UI.sel_clip = r; ui_scene(r); if (!(REQ.play & 1)) REQ.play++; return; }
      int t = (x - HT_X) / HT_W; if (t >= NT) return;
      if (t == UI.track && r == UI.sel_clip) {          /* the clip you edit, tapped again: play it */
        REQ.clip_req[t] = ((REQ.clip_req[t] >> 8) + 1) << 8 | (uint32_t)(r + 1); if (!(REQ.play & 1)) REQ.play++; return; }
      if (t != UI.track) track_set(t);
      UI.sel_clip = r; UI.step_page = 0; UI.cursor = 0; UI.held_step = 0;
      char b[32]; scpy(b, "EDIT "); scat(b, SONG.trk[t].name[0] ? SONG.trk[t].name : ENGINE_NAMES[SONG.trk[t].engine]); scat(b, " / "); scat(b, scene_name(r)); ui_toast(b); return; }
    if (y >= HB_Y && y < HB_Y + 16) { int k = x / 96, t = UI.track, c = UI.sel_clip;     /* the clip buttons */
      if (k == 0) { clip_copy(t, c); ui_toast("CLIP COPIED"); }
      else if (k == 1) ui_toast(clip_paste(t, c) ? "CLIP PASTED" : "COPY A CLIP FIRST");
      else if (k == 2) { clip_clear(t, c); ui_toast("CLIP CLEARED"); }
      else if (k == 3) ui_toast(clip_double(t, c) ? "TWICE AS LONG" : "TOO LONG");
      else { REQ.clip_req[t] = 0x100u * ((REQ.clip_req[t] >> 8) + 1); ui_toast("TRACK STOPPED"); }
      UI.dirty = 1; }
    return;
  }
  if (UI.page == PG_SEQ) {
    int r = seq_row_at(y);
    if (r >= 0 && x < SQ_X) { UI.row = r; UI.tool_live = 0; int nt = is_drum() ? 60 + r : R_NOTE(cur_clip()->row[r]); play_note(nt, 100, 1); play_note(nt, 0, 0); return; }
    if (r >= 0 && x >= SQ_X && x < SQ_X + 16 * SQ_W) { UI.row = r; int st = UI.step_page * 16 + (x - SQ_X) / SQ_W; UI.cursor = st; step_toggle(st, 0.8f); return; }
    if (y >= 234 && y < 246) { int np = seq_pages(), i = np - 1 - (470 - x) / 24; if (x <= 470 && i >= 0 && i < np) { UI.step_page = i; UI.cursor = i * 16 + (UI.cursor & 15); } }
    return;
  }
  if (UI.page == PG_SOUND && is_drum()) {
    if (y < 92 && x > 300) { over_open(OV_BROWSE); return; }
    if (y >= 95 && y < 95 + 2 * 77) { int r = (y - 95) / 77 * 4 + clampi((x - 4) / 119, 0, 3); if (r < NROW) { UI.row = r; play_note(60 + r, 110, 1); play_note(60 + r, 0, 0); } }
    return;
  }
  if (UI.page == PG_SOUND && y < 92 && x > 300) { over_open(OV_BROWSE); return; }
}

void ui_event(const vibe_event *e)
{
  UI.last_touch = UI.frame;
  if (UI.start && e->type != VIBE_EV_PARAM) { start_event(e); return; }
  int id, r = vf_event(e, &id);
  if (r != VF_NO) { if (r == VF_CHANGED) UI.dirty = 1; return; }
  if (e->type == VIBE_EV_TRANSPORT) return;
  if (UI.over) {                                            /* a screen over the page takes DATA, ENTER, RETURN and the touch */
    if (e->type == VIBE_EV_ENCODER && e->id == VE_DATA) { over_data(e->value > 0 ? 1 : -1); return; }
    if (e->type == VIBE_EV_BUTTON && e->down && (e->id == VB_ENTER || e->id == VB_DATA_PUSH)) { over_push(); return; }
    if (e->type == VIBE_EV_BUTTON && e->down && e->id == VB_RETURN) { if (UI.over == OV_BROWSE) over_f(5); else over_close(); return; }
    if (e->type == VIBE_EV_TOUCH && e->id == VIBE_TOUCH_DOWN) { int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e); if (y >= 70 && y < 258) { over_touch(x, y); return; } }
  }
  if (e->type == VIBE_EV_PAD) { if (e->down) demo_stop(); pad_event(e->id, e->down, e->value); return; }
  if (e->type == VIBE_EV_KEY) {
    if (e->down) demo_stop();
    int note = 48 + UI.octave * 12 + e->id;
    if (is_drum() && e->down) UI.row = (e->id % 12) < 8 ? e->id % 12 : UI.row;
    play_note(note, clampi((int)(e->value * 127), 1, 127), e->down);
    return;
  }
  if (e->type == VIBE_EV_TOUCH) {                           /* a tap: the page tabs, the track in the header */
    int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e);
    if (canvas_touch(e->id, x, y)) { demo_stop(); return; }
    if (UI.page == PG_FX && UI.bank[PG_FX] == 5 && !UI.over && e->id != VIBE_TOUCH_UP && y >= 70 && y < 244) { demo_stop(); gate_touch(x, y, e->id == VIBE_TOUCH_DOWN); return; }
    if (e->id != VIBE_TOUCH_DOWN) return;
    demo_stop();
    if (y < 36 && x >= 96 && x < 228) { track_set((UI.track + 1) % NT); return; }
    if (y < 36 && x >= 440) { REQ.play++; ui_toast(REQ.play & 1 ? "PLAY" : "STOP"); return; }   /* the play mark in the corner: play / stop */
    if (y >= 40 && y < 68 && !UI.lab && !UI.mind && !UI.clips) { UI.over = 0; page_set(KPG[clampi(x * 6 / 480, 0, 5)]); return; }
    if (!UI.lab && !UI.mind && !UI.clips) page_touch(x, y);
    return;
  }
  if (e->type == VIBE_EV_NOTE) { if (e->down) demo_stop(); play_note(e->id, clampi((int)(e->value * 127), 1, 127), e->down); return; }
  if (e->type == VIBE_EV_ENCODER) {
    demo_stop();
    float d = e->value; int id2 = d > 0 ? 1 : -1;
    if (e->id <= VE_4) {
      if (UI.page == PG_SEQ && UI.held_step) {          /* a held step: its values, whatever bank */
        int keep = UI.cursor; UI.cursor = UI.held_step - 1; UI.held_edit = 1;
        const bank *b = cur_bank(0); if (b->c[e->id].kind == K_STEP) ctl_turn(&b->c[e->id], d); else step_edit(e->id, id2);
        UI.cursor = keep == UI.held_step - 1 ? keep : UI.held_step - 1; return;
      }
      const bank *b = cur_bank(0);
      if (UI.held_step && UI.page != PG_SEQ && (b->c[e->id].kind == K_TP || b->c[e->id].kind == K_DP)) { lock_turn(&b->c[e->id], d); return; }
      if (UI.page != PG_SEQ) undo_track(UI.track, UI.page << 8 | UI.bank[UI.page] << 3 | e->id, (uint32_t)UI.frame);
      ctl_turn(&b->c[e->id], d); rec_knob(&b->c[e->id]);
      if (aut_take(UI.track, ctl_aut_slot(&b->c[e->id]))) ui_toast("AUTOMATION PAUSED TILL THE CLIP STARTS AGAIN");
      return;
    }
    if (e->id == VE_A) { track_set(UI.track + id2); return; }
    if (e->id == VE_B) {
      if (UI.page == PG_MOD && !is_drum()) UI.mslot = (UI.mslot + id2 + 8) % 8;
      else { UI.row = (UI.row + id2 + NROW) % NROW; UI.tool_live = 0; }
      return;
    }
    if (UI.lab && e->id == VE_DATA) { UI.lab_u = (UI.lab_u + id2 + NLAB) % NLAB; char b[8] = "LAB "; b[4] = (char)('1' + UI.lab_u); b[5] = 0; ui_toast(b); return; }
    if (UI.mind && e->id == VE_DATA) { int st = (MIND_STYLE + id2 + NMSTYLE) % NMSTYLE; mind_style(st); UI.mind_sel = 0; UI.dirty = 1; ui_toast(MSTYLE_NAMES[st]); return; }
    if (UI.mind && e->id == VE_B) { mind_set((int)MIND_ON, MIND_LEN, clampi(MIND_N + id2, 1, 8)); if (UI.mind_sel >= MIND_N) UI.mind_sel = MIND_N - 1; UI.dirty = 1; return; }
    if (e->id == VE_DATA) { if (UI.clips) { UI.sel_clip = (UI.sel_clip + id2 + NCLIP) % NCLIP; return; } data_turn(id2); }
    return;
  }
  if (e->type != VIBE_EV_BUTTON) return;
  int b = e->id;
  /* the Web Player turns a click low on the display (y 282 and down) into an F key, 80 px each (value 0.9, a real key
     sends 0). There our knobs' values and bars sit: a click there is meant for the knob above it, not the bank key */
  if (b >= VB_F1 && b <= VB_F6 && e->value > 0.5f) {
    if (e->down) { int col = clampi(((b - VB_F1) * 80 + 40 - 6) / 118, 0, 3);
      vibe_event k = { VIBE_EV_TOUCH, VIBE_TOUCH_DOWN, 1, { 0, 0, 0 }, (float)(285 * 512 + 6 + col * 118 + 56) }; ui_event(&k);
      k.id = VIBE_TOUCH_UP; k.down = 0; ui_event(&k); }
    return;
  }
  if (b == VB_SHIFT) { UI.shift = e->down; return; }
  if (!e->down) return;
  demo_stop();
  if (b == VB_HOME && UI.shift) { start_open(); return; }   /* (the host usually takes SHIFT + HOME for its library: MIX SHIFT + F6) */
  if (b == VB_HOME) { UI.help = !UI.help; return; }
  if (UI.help && (b == VB_RETURN)) { UI.help = 0; return; }
  if (b >= VB_K1 && b <= VB_K6) {                        /* a page; its key again: back to its first bank */
    if (UI.shift && b == VB_K2) { static const char *const LN[3] = { "PADS: STEPS", "PADS: ROWS", "PADS: SLICES" }; UI.layout = (UI.layout + 1) % 3; UI.half = UI.step_page * 2; ui_toast(LN[UI.layout]); return; }
    int pg = KPG[b - VB_K1], again = tab_of(UI.page) == b - VB_K1 && !UI.clips && !UI.mind && !UI.lab && !UI.over;
    UI.clips = 0; UI.mind = 0; UI.lab = 0; UI.over = 0; MIND_LIVE = -1;
    static int last_mod = PG_ENV;                     /* MOD opens where you left it, the amp envelope the first time */
    if (UI.page == PG_ENV || UI.page == PG_MOD) last_mod = UI.page;
    if (pg == PG_MOD && !again) pg = last_mod;
    if (pg == PG_MOD && again) { pg = PG_ENV; UI.bank[PG_ENV] = 0; }
    page_set(pg);
    if (again && UI.bank[pg]) { UI.bank[pg] = 0; UI.tool_live = 0; labels(); }
    return; }
  if (b >= VB_F1 && b <= VB_F6) {
    int k = b - VB_F1;
    if (UI.clips) { UI.sel_clip = k; { char t[12] = "CLIP "; t[5] = (char)('1' + k); t[6] = 0; ui_toast(t); } return; }
    if (UI.mind) {
      if (k == 0) { mind_set(!MIND_ON, MIND_LEN, MIND_N); ui_toast(MIND_ON ? "MIND ON" : "MIND OFF"); }
      else if (k == 1) { int t = UI.track; SONG.trk[t].spare[0] = (SONG.trk[t].spare[0] & ~3u) | (uint32_t)((TRK_FOLLOW(t) + 1) % MF_COUNT); ui_toast(MF_NAMES[TRK_FOLLOW(t)]); }
      else if (k == 3) { mind_dice(UI.frame * 7919u + (uint32_t)VZ.bar); if (!MIND_ON) mind_set(1, MIND_LEN, MIND_N); UI.mind_sel = 0; ui_toast("NEW CHORDS"); }
      else if (k == 4) { int st = (MIND_STYLE + 1) % NMSTYLE; mind_style(st); UI.mind_sel = 0; ui_toast(MSTYLE_NAMES[st]); }
      else if (k == 5) { UI.mind = 0; MIND_LIVE = -1; return; }
      else if (k == 2) { for (int t = 0; t < NT; t++) if (SONG.trk[t].engine != E_DRUM && SONG.trk[t].engine != E_OBJ) SONG.trk[t].spare[0] = (SONG.trk[t].spare[0] & ~3u) | (uint32_t)(TRK_FOLLOW(t) ? MF_OFF : MF_MOVE); ui_toast("ALL TRACKS"); }
      UI.dirty = 1; return;
    }
    if (UI.lab) {
      track_t *tr = &SONG.trk[UI.track];
      if (k < 3) UI.lab_bank = k;
      else if (k < 5) { tr->p[k == 3 ? SL_A_TAB : SL_B_TAB] = choice_v(T_LAB + UI.lab_u, NTAB); if (k == 4 && tr->p[SL_B_LVL] < 0.05f) tr->p[SL_B_LVL] = 0.5f; ui_toast(k == 3 ? "ON OSC A" : "ON OSC B"); }
      else { lab_reset(UI.lab_u); ui_toast("RECIPE RESET"); }
      UI.dirty = 1; labels(); return;
    }
    if (UI.over) { over_f(k); return; }
    if ((UI.page == PG_ENV || UI.page == PG_MOD) && !UI.shift) {
      int pg, bk; if (!modf(k, &pg, &bk)) return;
      UI.page = pg; UI.bank[pg] = bk; UI.tool_live = 0; labels(); return; }
    if ((UI.page == PG_ENV || UI.page == PG_MOD) && UI.shift) { int pg, bk; if (!modf(k, &pg, &bk)) return; UI.page = pg; bank_reset(bk); labels(); return; }
    if (UI.page == PG_HOME) {
      if (k == 4) { over_open(OV_FILE); return; }
      if (k == 5) { UI.mind = 1; labels(); return; }
      UI.bank[PG_HOME] = k; labels(); return; }
    if (UI.page == PG_SOUND && UI.shift && k == 2 && SONG.trk[UI.track].engine == E_WAVE) {   /* LAB */
      UI.lab = 1; UI.lab_bank = 0; int ta = choice(SONG.trk[UI.track].p[SL_A_TAB], NTAB); if (ta >= T_LAB) UI.lab_u = ta - T_LAB;
      labels(); return;
    }
    if (UI.page == PG_SEQ && UI.shift) { seq_shift_f(k); return; }
    if (UI.page == PG_SOUND && UI.shift && k < 2) { preset_turn(k ? 99 : -99); return; }
    if (UI.page == PG_SOUND && UI.shift && k == 5) {     /* RESAMPLE: four bars of the master into this track's grains */
      track_t *tr = &SONG.trk[UI.track];
      int inp = tr->engine == E_CHOP && choice(tr->p[XQ_SRC], NQSRC) == 4;
      if (tr->engine == E_CHOP) { if (!inp) tr->p[XQ_SRC] = choice_v(3, NQSRC); }
      else { if (tr->engine != E_GRAIN) { track_engine(UI.track, E_GRAIN); labels(); } tr->p[G_SRC] = 1.0f; }
      REQ.resample = ((REQ.resample >> 8) + 1) << 8 | (uint32_t)(inp ? 8 : 0) | (uint32_t)UI.track; UI.resampling = (int)VZ.resampled + 1;
      if (!(REQ.play & 1)) REQ.play++;
      ui_toast(inp ? "RECORDING THE INPUT, 4 BARS" : "RESAMPLING 4 BARS"); return;
    }
    if (k >= nbanks(UI.page)) return;                      /* a blank F key: nothing here */
    if (k < nbanks(UI.page)) {                              /* the same F again: its second page, if it has one */
      int cur = UI.bank[UI.page];
      UI.bank[UI.page] = (cur == k && alt_bank(k)) ? 6 + k : k;
      UI.tool_live = 0; labels(); ui_toast(cur_bank(0)->name); }
    return;
  }
  switch (b) {
  case VB_PLAY:
    if (UI.shift) { REQ.fill = !REQ.fill; ui_toast(REQ.fill ? "FILL" : "FILL OFF"); break; }
    if (!(REQ.play & 1)) REQ.play++;
    else REQ.scene_req = ((REQ.scene_req >> 8) + 1) << 8 | 1u;   /* playing: PLAY again restarts at scene 1 */
    break;
  case VB_STOP:
    if (UI.shift) { REQ.drop_req++; ui_toast("DROP"); break; }
    if (REQ.play & 1) REQ.play++;
    else { REQ.scene_req = ((REQ.scene_req >> 8) + 1) << 8 | 1u; { char b[24]; scpy(b, "BACK TO "); scat(b, scene_name(0)); ui_toast(b); } }
    UI.rec = 0;
    break;
  case VB_REC:
    if (UI.shift) {
      if (VZ.build_on) { REQ.cancel_req++; ui_toast("BUILD OFF"); }
      else { REQ.build_req++; UI.builds++; char t[32] = "BUILD"; char n[8]; if (UI.builds > 1) { scpy(t, "ONE MORE BUILD x"); scat(t, vg_itoa(UI.builds, n)); } if (UI.builds == 5) scpy(t, "THE CAT IS CONCERNED"); if (UI.builds >= 7) scpy(t, "JUST DROP IT"); ui_toast(t); }
      break;
    }
    UI.rec = !UI.rec;
    if (UI.rec && !(REQ.play & 1)) REQ.play++;
    ui_toast(UI.rec ? "RECORDING" : "REC OFF");
    break;
  case VB_OCT_DOWN: if (UI.shift) { UI.fold = !UI.fold; ui_toast(UI.fold ? "FOLD TO SCALE" : "ALL NOTES"); break; } UI.octave = clampi(UI.octave - 1, -3, 3); break;
  case VB_OCT_UP: UI.octave = clampi(UI.octave + 1, -3, 3); break;
  case VB_LEFT: if (UI.page == PG_SEQ && UI.layout == 1) { UI.half = clampi(UI.half - 1, 0, 15); UI.step_page = UI.half / 2; break; }
    if (UI.page == PG_SEQ) { int np = seq_pages(); if (np == 1) ui_toast("ONE PAGE: F2 ROW, LENGTH"); UI.step_page = (UI.step_page - 1 + np) % np; UI.cursor = UI.step_page * 16 + (UI.cursor & 15); } else page_set(KPG[(tab_of(UI.page) + 5) % 6]); break;
  case VB_RIGHT: if (UI.page == PG_SEQ && UI.layout == 1) { UI.half = clampi(UI.half + 1, 0, 15); UI.step_page = UI.half / 2; break; }
    if (UI.page == PG_SEQ) { int np = seq_pages(); if (np == 1) ui_toast("ONE PAGE: F2 ROW, LENGTH"); UI.step_page = (UI.step_page + 1) % np; UI.cursor = UI.step_page * 16 + (UI.cursor & 15); } else page_set(KPG[(tab_of(UI.page) + 1) % 6]); break;
  case VB_MENU:
    if (UI.shift) { static const char *const LN[3] = { "PADS: STEPS", "PADS: ROWS", "PADS: SLICES" }; UI.layout = (UI.layout + 1) % 3; UI.half = UI.step_page * 2; ui_toast(LN[UI.layout]); break; }
    if (UI.mind) { UI.mind = 0; MIND_LIVE = -1; break; }        /* MENU: CLIPS, again: MIND, again: back */
    UI.over = 0; page_set(PG_HOME); break;              /* MENU: the song (it used to be CLIPS; HOME has them now) */
  case VB_RETURN:
    if (UI.lab) { UI.lab = 0; labels(); break; }
    if (UI.mind) { UI.mind = 0; MIND_LIVE = -1; break; }
    if (UI.clips) { UI.clips = 0; break; }
    if (UI.held_step) { undo_push(UI.track, UI.sel_clip); lock_clear(UI.track, UI.sel_clip, UI.row, UI.held_step - 1); UI.held_edit = 1; ui_toast("LOCKS CLEARED"); break; }
    if (UI.shift) { auto_clear(UI.track, UI.sel_clip); ui_toast("AUTOMATION CLEARED"); break; }
    /* something changed on this page since you came: take it back. Else: back to the page before */
    if (undo_top() > page_seq) { int k = undo_pop(); ui_toast(k == 2 ? "UNDO: THE SOUND IS BACK" : "UNDO"); UI.tool_live = 0; UI.dirty = 1; labels(); break; }
    if (back_n) { static int armed = -1000;                /* once "nothing more here", then back: undoing many is never a surprise jump */
      if (UI.frame - armed > 180) { armed = UI.frame; ui_toast("NOTHING MORE TO UNDO HERE. RETURN AGAIN: BACK"); break; }
      armed = -1000; going_back = 1; UI.over = 0; page_set(back_pg[--back_n]); going_back = 0; page_seq = UNDO_SEQ; break; }
    ui_toast(undo_pop() ? "UNDO" : "NOTHING TO UNDO"); UI.tool_live = 0;
    break;
  case VB_ENTER: case VB_DATA_PUSH:
    if (UI.lab) { track_t *tr = &SONG.trk[UI.track]; tr->p[SL_A_TAB] = choice_v(T_LAB + UI.lab_u, NTAB); UI.dirty = 1; ui_toast("ON OSC A"); break; }
    if (UI.mind) { mind_dice(UI.frame * 7919u + (uint32_t)VZ.bar); if (!MIND_ON) mind_set(1, MIND_LEN, MIND_N); UI.mind_sel = 0; UI.dirty = 1; ui_toast("NEW CHORDS"); break; }
    if (UI.clips) {
      if (UI.shift) REQ.scene_req = ((REQ.scene_req >> 8) + 1) << 8 | (uint32_t)(UI.sel_clip + 1);
      else REQ.clip_req[UI.track] = ((REQ.clip_req[UI.track] >> 8) + 1) << 8 | (uint32_t)(UI.sel_clip + 1);
      break;
    }
    if (UI.page == PG_SEQ) {
      if (UI.bank[PG_SEQ] == 5) {                    /* TOOLS: apply (or keep the preview) */
        if (UI.tool_live) { UI.tool_live = 0; ui_toast("KEPT"); break; }
        if (tool_apply(UI.track, UI.sel_clip, UI.row, UI.tool, UI.tool_p[UI.tool])) { UI.tool_live = 1; ui_toast(TOOLS[UI.tool].name); } else ui_toast("NOT FOR DRUMS");
        UI.dirty = 1; break;
      }
      if (UI.shift) { row_clear(UI.track, UI.sel_clip, UI.row); ui_toast("ROW CLEARED"); break; }
      step_toggle(UI.cursor, 0.8f); break;
    }
    if (UI.page == PG_SOUND && !UI.shift) { over_open(OV_BROWSE); break; }   /* SOUND: the instruments */
    if (UI.page == PG_HOME && !UI.shift) { ui_scene(UI.sel_clip); break; }    /* HOME: play the scene picked */
    if (UI.shift) { song_save(UI.slot); char t[24] = "SAVED IN SLOT "; char n[4]; scat(t, vg_itoa(UI.slot + 1, n)); ui_toast(t); break; }   /* SHIFT + push: quick save */
    over_open(OV_FILE);
    break;
  }
}

/* ================================================================================================================ */
/* drawing                                                                                                           */
/* ================================================================================================================ */
#define C_BG 0x0B0A10
#define C_INK 0xF2ECE4
#define C_DIM 0x8A8296
#define C_MAG 0xFF2E88
#define C_LIME 0xB8FF3C
#define C_CYAN 0x38E8FF
#define C_AMBER 0xFFB020
static const uint32_t TCOL[NT] = { 0xFF2E88, 0xFFB020, 0xB8FF3C, 0x38E8FF, 0xA070FF, 0xFF6040, 0x40FFB0, 0xF0F0F0 };
static const char *const HELP[PG_COUNT + 2][26] = {
  { "K1-K6", "HOME, SEQ, SOUND, MOD, FX, MIX (or tap the tabs)", "PUSH / TAP NAME", "pick the instrument, or one of MY SOUNDS",
    "DATA", "the instrument's presets (drums: kits)", "F1-F6", "banks of four knobs", "ENC 1-4", "the four values below",
    "DRUMS", "tap a sound or pads 1-8; F1 TYPE: any sound in any slot", "ENC A / B", "track / drum sound",
    "SHIFT + F6", "resample 4 bars of the mix into grains", "SHIFT + F3", "WAVE: LAB, a table made of two",
    "SHIFT + PUSH", "quick save", "RETURN", "undo (SHIFT: clear automation)", "SHIFT + REC / STOP", "build / drop" },
  { "F1 / F2", "amp envelope / env 2 (again: response)", "F3 / F4", "LFO 1 / LFO 2", "F5", "matrix: DATA picks a row",
    "F6", "four macros", "DRUMS", "F1-F4 decay, level, tune, pan: again for sounds 5-8", "SHIFT + F", "that bank back to the engine's own",
    "STAGE > DRAW", "draw the LFO shapes", "RETURN", "undo (SHIFT: clear automation)" },
  { "F1 / F2", "amp envelope / env 2 (again: response)", "F3 / F4", "LFO 1 / LFO 2", "F5", "matrix: DATA picks a row",
    "F6", "four macros", "DRUMS", "F1-F4 decay, level, tune, pan: again for sounds 5-8", "SHIFT + F", "that bank back to the engine's own",
    "STAGE > DRAW", "draw the LFO shapes", "RETURN", "undo (SHIFT: clear automation)" },
  { "F1 / F2", "levels of tracks 1-4 / 5-8", "F3", "this track: level, pan, delay, reverb", "F4", "master: wide, push, drive, level",
    "PADS 1-8 / 9-16", "mute / solo tracks", "DATA", "track", "RETURN", "undo" },
  { "F1-F3", "the track's three inserts: DATA picks the effect", "F4", "tricks: gate depth, grains, the DROP", "F5", "delay and reverb (again: more)",
    "F6 GATES", "draw the four gates; PUT ON TRACK adds one as an insert", "PADS", "hold a trick (SHIFT: latch it)",
    "REC + PADS", "record the trick into the clip", "SHIFT + REC / STOP", "build / drop", "ENC A", "track" },
  { "ROWS ON THE LEFT", "tap one: the pads are its steps", "PADS / TAP A CELL", "a step on or off", "HOLD A PAD + ENC", "edit that step; on SOUND, MOD: a lock",
    "DATA / PUSH", "move the cursor / step on or off", "F1-F4", "step, row (length, rate), timing, logic", "F5 / F6", "more / TOOLS (DATA picks, PUSH tries)",
    "PAGE BOXES", "tap to see steps 17-32 ...", "SHIFT + F1-F6", "copy, paste, double, dup row, solo row, clear", "SHIFT + SEQ", "pads: steps, rows or slices",
    "REC", "record keys and knobs", "SHIFT + PUSH", "clear the row", "RETURN", "undo" },
  { "TAP A CELL", "edit that clip (the pages show it); again: play it", "TAP A SCENE", "play the whole row", "TAP A TRACK", "pick it; again: name it",
    "COPY PASTE CLEAR", "the clip you edit", "DOUBLE / STOP", "twice as long / stop the track", "F1", "tempo, swing, key, scale",
    "F2", "the scene: then, after, empty tracks, name", "F3 / F4", "tuning, meter, keys / MIDI, CV, pedal, outputs",
    "F5 FILE", "save, load, new, demos, record, song name", "F6 MIND", "the song's chords", "PADS", "1-8 scenes, 9-16 mutes" },
  { "PADS 1-8", "launch scenes 1-8", "PADS 9-16", "mute tracks 1-8", "RETURN", "back to the page" },
  { "F1", "MIND on or off", "ENC 1-4", "chord, its degree, colour, how long each", "ENC B", "how many chords (1-8)",
    "DATA", "a style: drone, lament, lift, hope ...", "PUSH", "dice new chords that make sense", "PADS 1-8", "hold: that chord now",
    "PADS 9-16", "track 1-8 follows: off, move, chord, bass", "F2 / F3", "this track's follow / all tracks", "F4 / F5", "dice / next style",
    "RETURN", "back to the page" },
};
static int help_n(int pg) { int n = 0; while (n < 13 && HELP[pg][n * 2]) n++; return n; }
static void draw_help(void)
{
  int pg = UI.mind ? PG_COUNT + 1 : UI.clips ? PG_COUNT : UI.page, n = help_n(pg);
  if (UI.over == OV_BROWSE) pg = PG_SOUND, n = help_n(pg);
  vg_clear(C_BG);
  vg_rect(0, 0, 480, 34, 0x14121C);
  cat_header(18, 18);
  char t[40]; scpy(t, UI.mind ? "MIND" : UI.clips ? "CLIPS" : KNAME[tab_of(UI.page)]); scat(t, ": CONTROLS");
  vg_text(t, 38, 9, VG_BOLD, C_MAG, 0);
  vg_text("HOME or RETURN closes", 472, 10, VG_SMALL, C_DIM, 2);
  int rh = n > 12 ? 21 : 22;
  for (int i = 0; i < n; i++) {
    int y = 40 + i * rh;
    if (i & 1) vg_rect(6, y - 2, 468, rh, 0x15131D);
    vg_text(HELP[pg][i * 2], 14, y, VG_BOLD, C_AMBER, 0);
    vg_text(HELP[pg][i * 2 + 1], 160, y, VG_SMALL, C_INK, 0);
  }
}

static void draw_header(void)
{
  vg_rect(0, 0, 480, 38, 0x14121C);
  cat_header(20, 21);
  { char sn[10]; int i = 0; for (; i < 8 && SONG_NAME[i]; i++) sn[i] = SONG_NAME[i]; sn[i] = 0; vg_text(i ? sn : "MANTRIS", 38, 12, VG_SMALL, C_MAG, 0); }
  char b[48], n[12];
  track_t *tr = &SONG.trk[UI.track];
  scpy(b, vg_itoa(UI.track + 1, n)); scat(b, " "); scat(b, tr->name[0] ? tr->name : ENGINE_NAMES[tr->engine]);
  vg_round(96, 6, 132, 26, 6, TCOL[UI.track]);
  vg_text(b, 104, 10, VG_BOLD, 0x0B0A10, 0);
  scpy(b, vg_itoa((int)(SONG.bpm + 0.5f), n)); scat(b, " BPM");
  vg_text(b, 240, 10, VG_BOLD, C_INK, 0);
  if (io_recording()) {                                     /* recording to the card: a red dot and the seconds */
    int s = (int)io_record_secs();
    vg_rect(318, 8, 118, 22, 0x3A0A12); vg_circle(330, 19, 6, (UI.frame / 20) & 1 ? 0xFF2A4A : 0x8A1A2A);
    scpy(b, "REC "); scat(b, vg_itoa(s / 60, n)); scat(b, (s % 60) < 10 ? ":0" : ":"); scat(b, vg_itoa(s % 60, n));
    vg_text(b, 342, 12, VG_SMALL, C_INK, 0);
  } else {
  scpy(b, KEY_NAMES[SONG.key % 12]); scat(b, " "); scat(b, SCALE_NAMES[SONG.scale % NSCALE]);
  vg_text(b, 320, 12, VG_SMALL, C_DIM, 0);
  }
  int pl = VZ.playing;
  if (pl) vg_tri(456, 10, 456, 28, 472, 19, C_LIME); else vg_rect(457, 11, 15, 15, C_DIM);
  if (pl) { int bt = VZ.beat16 / 4, nb = (bar16() + 3) / 4, w = nb > 4 ? 32 / nb : 8; for (int i = 0; i < nb; i++) vg_rect(418 + i * w, 26, w - 2, 4, i == bt ? C_LIME : 0x3A3448); }
}
static inline float ease(float x) { x = clampf(x, 0, 1); return 1.0f - (1.0f - x) * (1.0f - x) * (1.0f - x); }
/* the tabs: the lit pill slides to the page, stretching as it goes */
static void draw_tabs(void)
{
  static float px = 4, pv;
  float tx = (float)(4 + tab_of(UI.page) * 79);
  float d = tx - px; pv = pv * 0.42f + d * 0.24f; px += pv; if (vd_absf(d) < 0.5f && vd_absf(pv) < 0.5f) { px = tx; pv = 0; }
  for (int i = 0; i < 6; i++) vg_round(4 + i * 79, 42, 75, 22, 5, 0x1E1A28);
  if (!UI.clips) { float st = vd_absf(pv) * 1.5f; vg_round((int)(px - (pv > 0 ? st : 0)), 42, (int)(75 + st), 22, 5, C_INK); }
  for (int i = 0; i < 6; i++) {
    int x = 4 + i * 79; float cover = UI.clips ? 0 : clampf(1.0f - vd_absf((float)x - px) / 75.0f, 0, 1);
    vg_text(KNAME[i], x + 37, 46, VG_BOLD, vg_mix(C_DIM, C_BG, cover), 1);
  }
}
/* a new page or overlay comes in behind a wipe: a bright edge sweeps across, the old dark falls away */
static void draw_wipe(void)
{
  static int view = -1, from = 0, at = -100;
  int v = UI.lab ? 100 : UI.mind ? 101 : UI.clips ? 102 : UI.over ? 103 + UI.over : tab_of(UI.page);
  if (v != view) { from = view; view = v; at = UI.frame; }
  float x = (float)(UI.frame - at) / 9.0f; if (x >= 1 || from < 0) return;
  float e = ease(x); int dir = v >= 100 || from >= 100 ? 0 : (v > from ? 1 : -1);
  int y0 = 68, h = 190;
  if (dir == 0) {                                   /* an overlay: it opens from the middle */
    int half = (int)(240.0f * e);
    vg_rect_a(0, y0, 240 - half, h, C_BG, 1.0f - e * 0.5f); vg_rect_a(240 + half, y0, 240 - half, h, C_BG, 1.0f - e * 0.5f);
    vg_rect(240 - half - 1, y0, 2, h, TCOL[UI.track]); vg_rect(240 + half - 1, y0, 2, h, TCOL[UI.track]);
  } else {
    int edge = dir > 0 ? (int)(480.0f * e) : (int)(480.0f * (1.0f - e));
    if (dir > 0) vg_rect_a(edge, y0, 480 - edge, h, C_BG, 0.85f * (1.0f - e)); else vg_rect_a(0, y0, edge, h, C_BG, 0.85f * (1.0f - e));
    vg_rect(edge - 2, y0, 3, h, vg_mix(C_BG, TCOL[UI.track], 1.0f - e * 0.6f));
  }
}

static void draw_encoders(void)
{
  const bank *b = cur_bank(0);
  static const bank *lastb; static int bank_at, val_at[4] = { -99, -99, -99, -99 }, lastt; static float shown[4];
  if (b != lastb || UI.track != lastt) { lastb = b; lastt = UI.track; bank_at = UI.frame; for (int i = 0; i < 4; i++) val_at[i] = -99; }
  int y = 262;
  vg_rect(0, y - 4, 480, 62, 0x14121C);
  vf_begin();
  for (int i = 0; i < 4; i++) {
    const ctl *c = &b->c[i];
    int x = 6 + i * 118;
    const char *nm = c->kind == K_TOOL ? TOOLS[UI.tool].param[c->slot] : c->name;
    if (!nm || !nm[0]) continue;
    char v[24]; ctl_text(c, v);
    float lk; int locked = held_lock(c, &lk);
    float in = ease((float)(UI.frame - bank_at) / 8.0f); int dy = (int)((1.0f - in) * 10.0f);
    float hot = clampf(1.0f - (float)(UI.frame - val_at[i]) / 20.0f, 0, 1);     /* a value just turned glows */
    vg_text(nm, x + 4, y + dy, VG_SMALL, vg_mix(C_BG, locked ? C_AMBER : vg_mix(C_DIM, TCOL[UI.track], hot), in), 0);
    vg_text(v, x + 4, y + 16 + dy, VG_MED, vg_mix(C_BG, locked ? C_AMBER : C_INK, in), 0);
    int al = (c->kind == K_TP || c->kind == K_DP) && !locked ? aut_lane(UI.track, ctl_aut_slot(c)) : -1;
    if (locked) vg_text("LOCK", x + 108, y, VG_SMALL, C_AMBER, 2);
    else if (al >= 0) vg_text("AUTO", x + 108, y, VG_SMALL, C_CYAN, 2);
    if (c->kind == K_TP || c->kind == K_DP || c->kind == K_MAS || c->kind == K_TRK || c->kind == K_FX) {
      float f = ctl_get(c);
      if (al >= 0 && AUT_S[UI.track][al] == ctl_aut_slot(c)) f = AUT_V[UI.track][al];   /* the lane moves it: show where it is */
      if (vd_absf(f - shown[i]) > 0.001f && UI.frame - bank_at > 1) val_at[i] = UI.frame;
      shown[i] += (f - shown[i]) * (UI.frame - bank_at < 2 ? 1.0f : 0.35f);       /* the bar catches up, it does not jump */
      vg_rect(x + 4, y + 44, 104, 4, 0x2A2436);
      vg_rect(x + 4, y + 43 - (int)(hot * 1.5f), (int)(104 * clampf(shown[i], 0, 1)), 4 + (int)(hot * 3.0f), vg_mix(TCOL[UI.track], C_INK, hot * 0.5f));
      vibe_led_ring(i, f, c->fmt == F_BIP);
    }
    vf_encoder(VE_1 + i, x, y - 2, 112, 54);
  }
  vf_end(C_LIME);
  /* the bank's name over the values */
  if (!UI.mind && !UI.lab && !UI.clips && !UI.over && UI.page != PG_HOME && UI.page != PG_SEQ && UI.page != PG_SOUND && !(UI.page == PG_FX && UI.bank[PG_FX] == 5)) vg_text(b->name, 474, 70, VG_SMALL, C_DIM, 2);
}

static int streq_(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

/* ================================================================================================================ */
/* pictures of the sound: what the knobs under the finger do, drawn                                                  */
/* ================================================================================================================ */
#define PX0 14
#define PY0 96
#define PW 452
static int PH = 150;     /* the picture's height: 104 on the SOUND page, where the sound-now strip takes the bottom */
static void pic_frame(const char *title)
{
  vg_rect_a(PX0, PY0, PW, PH, 0x100E16, 0.72f); vg_frame(PX0, PY0, PW, PH, 1, 0x2E2838);
  if (title) vg_text(title, PX0 + 8, PY0 + 6, VG_SMALL, C_DIM, 0);
}
static float table_at(int tab, float pos, float x)
{
  float fp = clampf(pos, 0, 1) * (float)(NF - 1); int f0 = (int)fp; if (f0 > NF - 2) f0 = NF - 2; float m = fp - (float)f0;
  int i = (int)(x * (float)TL) & (TL - 1);
  return WT[tab][f0][0][i] * (1 - m) + WT[tab][f0 + 1][0][i] * m;
}
/* what the track sounds like right now: its own output, a couple of periods of the note, from the audio */
static void pic_now(int x, int y, int w, int h)
{
  int t = UI.track; uint32_t col = TCOL[t];
  vg_rect_a(x, y, w, h, 0x0A0810, 0.85f); vg_frame(x, y, w, h, 1, 0x2E2838);
  float cy = (float)y + (float)h * 0.5f;
  if (SIG.env[t] < 0.004f) { vg_line((float)x + 4, cy, (float)(x + w - 4), cy, 1, 0x3A3448); return; }
  float hz = vd_mtof((float)VZ.last_note[t]); if (hz < 20) hz = 20;
  int per = (int)(48000.0f / hz), win = per * 2; if (win < 96) win = 96; if (win > 1400) win = 1400;
  uint32_t end = VZ.ring_w - 64, st = end - (uint32_t)win - (uint32_t)per;
  int sh = 0; for (int i = 0; i < per && i < 1000; i++) { float a = TRING[t][(st + (uint32_t)i) & (TRN - 1)], b = TRING[t][(st + (uint32_t)i + 1) & (TRN - 1)]; if (a <= 0 && b > 0) { sh = i; break; } }
  st += (uint32_t)sh;
  float pk = 0.02f; for (int i = 0; i < win; i++) { float a = vd_absf(TRING[t][(st + (uint32_t)i) & (TRN - 1)]); if (a > pk) pk = a; }
  int n = w - 8; float lx = 0, ly = 0;
  for (int i = 0; i <= n; i += 2) { float v = TRING[t][(st + (uint32_t)(i * win / n)) & (TRN - 1)] / pk;
    float px = (float)(x + 4 + i), py = cy - v * ((float)h * 0.42f); if (i) vg_line(lx, ly, px, py, 2, col); lx = px; ly = py; }
}
/* ---- the sound now, for every instrument: the wave as it comes out (two periods of the note, held still) and its
   spectrum, 50 Hz .. 16 kHz, with the filter as it is right now (envelope, LFO, matrix and all) drawn over it ---------- */
static float filt_h2(int ty, float f, float fc, float res)
{
  float q = 0.6f + res * res * 12.0f, x = f / fc, d = (1 - x * x) * (1 - x * x) + (x / q) * (x / q);
  switch (ty) {
  case 0: return 1 / d; case 1: case 6: return 1 / (d * d); case 2: return (x / q) * (x / q) / d;
  case 3: return x * x * x * x / d; case 4: { float h = x * x * x * x / d; return h * h; } case 5: return (1 - x * x) * (1 - x * x) / d;
  case 7: case 8: { float g = 0.3f + res * 0.65f, c = vd_sin(f / fc + 0.25f); return (1 + g * g + (ty == 7 ? 2 : -2) * g * c) / ((1 + g) * (1 + g)); }
  case 9: { float a = f / (fc * 0.7f), b = f / (fc * 1.8f); float da = (1 - a * a) * (1 - a * a) + a * a / 36, db = (1 - b * b) * (1 - b * b) + b * b / 36; return (a * a / 36) / da + (b * b / 36) / db * 0.6f; }
  default: return 1;
  }
}
#define NSB 36
static float SPEC[NSB], SPECS[NSB];
static void spec_now(int t)                 /* SPECS: 36 log bands, 50 Hz .. 16 kHz, of the last 2048 samples: 0 .. 1 over the
                                               top 54 dB of this sound, so a quiet note shows its shape as well as a loud one */
{
  enum { N = 2048 }; static float re[N], im[N]; uint32_t st = VZ.ring_w - 64u - (uint32_t)N;
  for (int i = 0; i < N; i++) { float w = 0.5f - 0.5f * vd_sin((float)i / (float)N + 0.25f); re[i] = TRING[t][(st + (uint32_t)i) & (TRN - 1)] * w; im[i] = 0; }
  for (int i = 1, j = 0; i < N; i++) { int bit = N / 2; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { float a = re[i]; re[i] = re[j]; re[j] = a; } }
  for (int len = 2; len <= N; len <<= 1) { float wr = vd_sin(-1.0f / (float)len + 0.25f), wi = vd_sin(-1.0f / (float)len);
    for (int i = 0; i < N; i += len) { float cr = 1, ci = 0; for (int j = 0; j < len / 2; j++) { int a = i + j, b = a + len / 2;
        float vr = re[b] * cr - im[b] * ci, vi = re[b] * ci + im[b] * cr; re[b] = re[a] - vr; im[b] = im[a] - vi; re[a] += vr; im[a] += vi;
        float tq = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = tq; } } }
  float top = 1e-12f;
  for (int b = 0; b < NSB; b++) {     /* each band: the strongest bin between its edges, or the one nearest its middle */
    float f0 = 50.0f * vd_exp2((float)b / (float)NSB * 8.32f), f1 = 50.0f * vd_exp2((float)(b + 1) / (float)NSB * 8.32f);
    int k0 = (int)(f0 * (float)N / 48000.0f), k1 = (int)(f1 * (float)N / 48000.0f); if (k1 < k0) k1 = k0; if (k0 < 1) k0 = 1;
    float pw = 0; for (int k = k0; k <= k1 && k < N / 2; k++) { float q = re[k] * re[k] + im[k] * im[k]; if (q > pw) pw = q; }
    SPEC[b] = pw; if (pw > top) top = pw; }
  for (int b = 0; b < NSB; b++) { float db = clampf((vd_log2(SPEC[b] / top + 1e-12f) * 3.01f + 54.0f) / 54.0f, 0, 1); SPECS[b] += (db - SPECS[b]) * (db > SPECS[b] ? 0.7f : 0.2f); }
}
static void pic_spectrum(int t, int x, int y, int w, int h, int filt, int fty, float fc, float fres)   /* filt: draw this filter over it */
{
  vg_rect_a(x, y, w, h, 0x0A0810, 0.85f); vg_frame(x, y, w, h, 1, 0x2E2838);
  int on = SIG.env[t] > 0.003f; uint32_t col = TCOL[t];
  if (on) spec_now(t); else for (int b = 0; b < NSB; b++) SPECS[b] *= 0.85f;
  float bw = (float)(w - 4) / (float)NSB;
  for (int b = 0; b < NSB; b++) { int hh = (int)(SPECS[b] * (float)(h - 6)); vg_rect(x + 2 + (int)((float)b * bw), y + h - 3 - hh, (int)bw - 1, hh, vg_mix(0x100E16, col, 0.35f + 0.5f * SPECS[b])); }
  if (on) { float f0 = vd_mtof((float)VZ.last_note[t]); float fx = (float)x + 2 + clampf(vd_log2(f0 / 50.0f) / 8.32f, 0, 1) * (float)(w - 4);
    vg_tri((int)fx - 3, y + h - 1, (int)fx + 3, y + h - 1, (int)fx, y + h - 6, C_INK); }
  if (filt && fty != 10) { float lx = 0, ly = 0;
    for (int i = 0; i <= 48; i++) { float f = 50.0f * vd_exp2((float)i / 48.0f * 8.32f), db = clampf(vd_log2(filt_h2(fty, f, fc, fres) + 1e-9f) * 3.01f, -36, 12);
      float px = (float)x + 2 + (float)i * (float)(w - 4) / 48.0f, py = (float)y + 3 + (12.0f - db) / 48.0f * (float)(h - 6);
      if (i) vg_line(lx, ly, px, py, 2, C_INK); lx = px; ly = py; }
    char b[24]; scpy(b, FTYPE_NAMES[fty]); scat(b, " "); if (fc >= 1000) { scat(b, vg_itoa((int)(fc / 1000.0f), (char[8]){0})); scat(b, "."); scat(b, vg_itoa((int)(fc / 100.0f) % 10, (char[8]){0})); scat(b, "K"); } else scat(b, vg_itoa((int)fc, (char[8]){0}));
    vg_text(b, x + w - 4, y + 3, VG_SMALL, C_INK, 2); }
  if (h < 60) { const char *l = on ? "SPECTRUM" : "SPECTRUM: PLAY A NOTE"; vg_rect_a(x + 2, y + 2, vg_text_width(l, VG_SMALL) + 4, 13, 0x0A0810, 0.8f); vg_text(l, x + 4, y + 2, VG_SMALL, C_DIM, 0); }
}
/* the period of what a track plays, read from the sound itself (the first strong peak of its autocorrelation), so the
   scope holds two periods still whatever the octave, the engine or the transpose. Falls back on the note */
int sig_period(int t)
{
  static int cache_f[NT] = { -1, -1, -1, -1, -1, -1, -1, -1 }, cache_p[NT];
  if (cache_f[t] == UI.frame) return cache_p[t];
  enum { N = 1024 }; static float x[N]; uint32_t st = VZ.ring_w - 64u - (uint32_t)N - 1600u;
  for (int i = 0; i < N + 1600; i += 1) { if (i < N) x[i] = TRING[t][(st + (uint32_t)i) & (TRN - 1)]; }
  float e0 = 1e-9f; for (int i = 0; i < N; i += 2) e0 += x[i] * x[i];
  static float ac[1600]; float best = 0; int bl = 0;
  for (int l = 24; l < 1500; l++) { float c = 0, e1 = 1e-9f; uint32_t b = st + (uint32_t)l;
    for (int i = 0; i < N; i += 4) { float y = TRING[t][(b + (uint32_t)i) & (TRN - 1)]; c += x[i] * y; e1 += y * y; }
    ac[l] = c / vd_sqrt(e0 * 0.5f * e1 + 1e-12f); if (ac[l] > best) { best = ac[l]; bl = l; } }
  int per = 0;
  if (best > 0.3f) for (int l = 25; l < 1499; l++) if (ac[l] > best * 0.85f && ac[l] >= ac[l - 1] && ac[l] >= ac[l + 1]) { per = l; break; }
  if (!per) { float hz = vd_mtof((float)VZ.last_note[t]); if (hz < 20) hz = 20; per = (int)(48000.0f / hz); } (void)bl;
  cache_f[t] = UI.frame; cache_p[t] = per; return per;
}
static void pic_scope(int t, int x, int y, int w, int h, const char *lbl)  /* the wave now: two periods of the note, still */
{
  vg_rect_a(x, y, w, h, 0x0A0810, 0.85f); vg_frame(x, y, w, h, 1, 0x2E2838);
  float cy = (float)y + (float)h * 0.55f; uint32_t col = TCOL[t];
  if (SIG.env[t] < 0.003f) { vg_line((float)x + 4, cy, (float)(x + w - 4), cy, 1, 0x3A3448); vg_text(lbl, x + 4, y + 2, VG_SMALL, C_DIM, 0); return; }
  int per = sig_period(t), win = per * 2; if (win < 96) win = 96; if (win > 2800) win = 2800;
  uint32_t st = VZ.ring_w - 64u - (uint32_t)win - (uint32_t)per;
  for (int i = 0; i < per && i < 1500; i++) { if (TRING[t][(st + (uint32_t)i) & (TRN - 1)] <= 0 && TRING[t][(st + (uint32_t)i + 1) & (TRN - 1)] > 0) { st += (uint32_t)i; break; } }
  float pk = 0.02f; for (int i = 0; i < win; i++) { float a = vd_absf(TRING[t][(st + (uint32_t)i) & (TRN - 1)]); if (a > pk) pk = a; }
  int n = w - 8; float lx = 0, ly = 0;
  for (int i = 0; i <= n; i += 2) { float v = TRING[t][(st + (uint32_t)(i * win / n)) & (TRN - 1)] / pk, px = (float)(x + 4 + i), py = cy - v * ((float)h * 0.38f);
    if (i) vg_line(lx, ly, px, py, 2, col); lx = px; ly = py; }
  vg_rect_a(x + 2, y + 2, vg_text_width(lbl, VG_SMALL) + 4, 13, 0x0A0810, 0.8f); vg_text(lbl, x + 4, y + 2, VG_SMALL, C_DIM, 0);
}
static void pic_wave(const track_t *tr, int uni)
{
  pic_frame(TABLE_NAMES[choice(tr->p[SL_A_TAB], NTAB)]);
  int ta = choice(tr->p[SL_A_TAB], NTAB), tb = choice(tr->p[SL_B_TAB], NTAB);
  float cy = PY0 + PH * 0.55f, amp = PH * 0.36f;
  /* the frames behind, faint: the way the position travels */
  for (int f = 0; f < NF; f++) { float lx = 0, ly = 0; float dx = (float)(f - NF / 2) * 6.0f, dy = (float)(f - NF / 2) * -4.0f;
    for (int i = 0; i <= 64; i++) { float v = WT[ta][f][0][(i * TL / 64) & (TL - 1)]; float x = PX0 + 40 + dx + (float)i * (PW - 80) / 64.0f, y = cy + dy - v * amp * 0.7f;
      if (i) vg_line(lx, ly, x, y, 1, 0x2A2436); lx = x; ly = y; } }
  float lvb = tr->p[SL_B_LVL];
  if (lvb > 0.02f) { float lx = 0, ly = 0; for (int i = 0; i <= 96; i++) { float v = table_at(tb, tr->p[SL_B_POS], (float)i / 96.0f);
      float x = PX0 + 40 + (float)i * (PW - 80) / 96.0f, y = cy - v * amp * lvb; if (i) vg_line(lx, ly, x, y, 2, vg_mix(0x100E16, C_CYAN, 0.6f)); lx = x; ly = y; } }
  int n = uni ? 1 + choice(tr->p[SL_UNI], 7) : 1; float det = tr->p[SL_DETUNE];
  for (int u = 0; u < n; u++) { float off = n > 1 ? ((float)u / (float)(n - 1) - 0.5f) * det * 0.25f : 0; float lx = 0, ly = 0;
    uint32_t col = u == n / 2 ? TCOL[UI.track] : vg_mix(0x100E16, TCOL[UI.track], 0.5f);
    for (int i = 0; i <= 96; i++) { float ph = (float)i / 96.0f + off; ph -= (float)(int)ph; if (ph < 0) ph += 1; float v = table_at(ta, tr->p[SL_A_POS], ph);
      float x = PX0 + 40 + (float)i * (PW - 80) / 96.0f, y = cy - v * amp + (float)(u - n / 2) * 3.0f; if (i) vg_line(lx, ly, x, y, u == n / 2 ? 3 : 1, col); lx = x; ly = y; } }
}
/* BASS, SAW7 and PAD: a saw that turns into a pulse; PAD's pulse width breathes (PWM), its ensemble wobbles; SAW7 and
   PAD show every unison voice fanned by the detune; the second oscillator faint behind */
static float saw_sq(float ph, float shape, float pw) { float saw = 1 - 2 * ph, q = ph + pw; if (q >= 1) q -= 1; return saw * (1 - shape) + (saw - (1 - 2 * q)) * 0.5f * shape; }
static void pic_shape(const track_t *tr, int uni)
{
  int e = tr->engine, pad = e == E_PAD; const float *p = tr->p;
  float sa = p[SL_A_POS], sb = e == E_SAW7 || pad ? p[SL_B_POS] : 0, lvb = p[SL_B_LVL];
  float pwm = pad ? p[PD_PWM] : 0, ens = pad ? p[PD_ENS] : 0, ensr = pad ? 0.2f + p[PD_ENSR] * 5.0f : 0;
  char ttl[40]; scpy(ttl, sa < 0.1f ? "SAW" : sa > 0.9f ? (pwm > 0.05f ? "PULSE, PWM" : "SQUARE") : "SAW > PULSE");
  if (pad && ens > 0.05f) scat(ttl, " + ENSEMBLE");
  if (e != E_BASS) { char n[6]; scat(ttl, "  x"); scat(ttl, vg_itoa(1 + choice(p[SL_UNI], 7), n)); }
  pic_frame(ttl);
  float lv = clampf(SIG.env[UI.track] * 2.5f, 0, 1);                 /* it breathes with the notes: still and small when quiet */
  float cy = PY0 + PH * 0.58f, amp = PH * 0.28f * (0.35f + 0.65f * lv);
  if (lvb > 0.02f) { float lx = 0, ly = 0; for (int i = 0; i <= 96; i++) { float v = saw_sq((float)i / 96.0f, sb, 0.5f);
      float x = PX0 + 40 + (float)i * (PW - 80) / 96.0f, y = cy - v * amp * lvb; if (i) vg_line(lx, ly, x, y, 2, vg_mix(0x100E16, C_CYAN, 0.6f)); lx = x; ly = y; } }
  int n = e == E_BASS ? 1 : 1 + choice(p[SL_UNI], 7); float det = p[SL_DETUNE];
  float hc = 20.0f * vd_exp2(p[SL_CUT] * 10.0f) / 130.0f, cf = 1.0f - vd_exp2(-6.2832f * hc / 96.0f * 1.4427f);   /* the cutoff, in harmonics */
  if (cf > 0.999f) cf = 1;
  for (int u = 0; u < n; u++) {
    float off = n > 1 ? ((float)u / (float)(n - 1) - 0.5f) * det * 0.6f : 0, lx = 0, ly = 0;
    float pw = 0.5f + 0.4f * pwm * vd_sin(PADPW[UI.track] + (float)u * 0.13f);                  /* where the voice's PWM is */
    float wob = ens * 0.05f * lv * vd_sin(SIG.tt[UI.track] * ensr + (float)u * 0.37f);
    uint32_t col = u == n / 2 ? TCOL[UI.track] : vg_mix(0x100E16, TCOL[UI.track], 0.45f);
    float z = 0; for (int i = 0; i < 96; i++) { float ph = (float)i / 96.0f + off + wob; ph -= (float)(int)ph; if (ph < 0) ph += 1; z += (saw_sq(ph, sa, pw) - z) * cf; }
    for (int i = 0; i <= 96; i++) { float ph = (float)i / 96.0f + off + wob; ph -= (float)(int)ph; if (ph < 0) ph += 1;
      z += (saw_sq(ph, sa, pw) - z) * cf;
      float x = PX0 + 40 + (float)i * (PW - 80) / 96.0f, y = cy - z * amp * (1.0f + (1.0f - cf) * 0.8f) + (float)(u - n / 2) * (2.0f + det * 6.0f);
      if (i) vg_line(lx, ly, x, y, u == n / 2 ? 3 : 1, col); lx = x; ly = y; }
  }
  if (pad && pwm > 0.05f) { float pw = 0.5f + 0.4f * pwm * vd_sin(PADPW[UI.track]); int xx = PX0 + 40 + (int)(pw * (float)(PW - 80));
    vg_rect(xx, PY0 + PH - 14, 2, 8, C_AMBER); vg_text("PW", xx + 5, PY0 + PH - 18, VG_SMALL, C_AMBER, 0); }
}
static void pic_filter(const track_t *tr)
{
  int t = UI.track, ty = choice(tr->p[SL_FTYPE], NFTYPE), on = SIG.env[t] > 0.003f;
  pic_frame(FTYPE_NAMES[ty]);
  /* bars: what the sound has right now, 50 Hz .. 16 kHz. The amber line: the filter as it is this moment, with the
     envelope, the LFOs and the matrix in it, so you see it open and close on each note. Quiet: where the knobs put it */
  float fc = on ? VFCUT[t] : 20.0f * vd_exp2(tr->p[SL_CUT] * 10.0f), r = on ? VFRES[t] : tr->p[SL_RES];
  pic_spectrum(t, PX0 + 8, PY0 + 20, PW - 16, PH - 26, 1, on ? VFTYPE[t] : ty, fc, r);
  vg_text(on ? "BARS: THE SOUND NOW. LINE: THE FILTER NOW" : "PLAY A NOTE: SEE WHAT THE FILTER TAKES AWAY", PX0 + PW / 2, PY0 + 3, VG_SMALL, C_DIM, 1);
}
static const float VOWEL_F[5][2] = { { 800, 1150 }, { 400, 1700 }, { 300, 2200 }, { 450, 800 }, { 325, 700 } };
static void pic_voice(const track_t *tr)
{
  pic_frame("THROAT");
  int a = choice(tr->p[V_VOWA], 5), b = choice(tr->p[V_VOWB], 5); float m = SIG.env[UI.track] > 0.003f ? VMORPH[UI.track] : tr->p[V_MORPH], sh = 0.7f + tr->p[V_SHIFT] * 0.9f;
  float f1 = (VOWEL_F[a][0] * (1 - m) + VOWEL_F[b][0] * m) * sh, f2 = (VOWEL_F[a][1] * (1 - m) + VOWEL_F[b][1] * m) * sh;
  float lx = 0, ly = 0;
  for (int i = 0; i <= 120; i++) { float f = 80.0f * vd_exp2((float)i / 120.0f * 6.0f);
    float x1 = f / f1, x2 = f / f2, h = 1.0f / ((1 - x1 * x1) * (1 - x1 * x1) * 30 + 1) + 0.7f / ((1 - x2 * x2) * (1 - x2 * x2) * 30 + 1) + tr->p[V_BREATH] * 0.15f;
    float px = PX0 + 20 + (float)i * (PW - 40) / 120.0f, py = PY0 + PH - 10 - clampf(h, 0, 1.2f) * (PH - 40);
    if (i) { vg_line(lx, ly, px, py, 3, TCOL[UI.track]); vg_line(px, py, px, (float)(PY0 + PH - 8), 1, vg_mix(0x100E16, TCOL[UI.track], 0.3f)); } lx = px; ly = py; }
  /* the mouth: open by the first formant, wide by the second */
  float ox = PX0 + PW - 70, oy = PY0 + 50, w = 10 + (f2 - 600) / 60.0f, hgt = 4 + (f1 - 250) / 25.0f;
  for (int k = 0; k < 24; k++) { float t0 = (float)k / 24.0f, t1 = (float)(k + 1) / 24.0f; vg_line(ox + vd_sin(t0 + 0.25f) * w, oy + vd_sin(t0) * hgt, ox + vd_sin(t1 + 0.25f) * w, oy + vd_sin(t1) * hgt, 3, C_INK); }
}
static void pic_fm(const track_t *tr)
{
  /* the algorithm as it is wired: OUT at the left, the carriers next to it, each modulator to the right of what it
     bends, a line for every connection. Each operator: its ratio, its wave, and how hard it works right now (it glows
     with its level, a modulator's line thickens as it bends) */
  int t = UI.track, alg = choice(tr->p[SL_EA], 11); uint32_t col = TCOL[t]; float on = SIG.env[t] > 0.003f ? 1.0f : 0.0f;
  char ttl[32]; scpy(ttl, "ALGORITHM: "); scat(ttl, ALGO_NAMES[alg]); pic_frame(ttl);
  static const float R[16] = { 0.5f, 1, 1.5f, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16 };
  int dep[4], row[4], nrow[4] = { 0, 0, 0, 0 };
  for (int k = 0; k < 4; k++) dep[k] = fm_carrier(alg, k) ? 0 : -1;
  for (int it = 0; it < 4; it++) for (int k = 0; k < 4; k++) for (int j = 0; j < 4; j++) if ((fm_mods(alg, k) >> j & 1) && dep[k] >= 0 && dep[j] < dep[k] + 1) dep[j] = dep[k] + 1;
  for (int k = 0; k < 4; k++) { if (dep[k] < 0) dep[k] = 0; if (dep[k] > 3) dep[k] = 3; }
  for (int k = 0; k < 4; k++) row[k] = nrow[dep[k]]++;
  float NX[4], NY[4]; int nw = 84, nh = 30, top = PY0 + 22, ht = PH - 26;
  for (int k = 0; k < 4; k++) { NX[k] = (float)(PX0 + 70 + dep[k] * 96); NY[k] = (float)top + ((float)row[k] + 0.5f) * (float)ht / (float)nrow[dep[k]] - (float)nh / 2; }
  float oy = (float)top + (float)ht / 2;
  vg_round(PX0 + 8, (int)oy - 12, 44, 24, 5, vg_mix(0x1A1722, col, 0.2f + 0.6f * SIG.env[t])); vg_text("OUT", PX0 + 30, (int)oy - 7, VG_SMALL, C_INK, 1);
  for (int k = 0; k < 4; k++) {          /* the wires */
    float a = FMAMP[t][k] * on;
    if (fm_carrier(alg, k)) vg_line((float)PX0 + 52, oy, NX[k], NY[k] + nh / 2, 1 + a * 3, vg_mix(0x3A3448, col, clampf(0.3f + 0.7f * a, 0, 1)));
    for (int j = 0; j < 4; j++) if (fm_mods(alg, k) >> j & 1) { float aj = FMAMP[t][j] * on;
      vg_line(NX[k] + (float)nw, NY[k] + nh / 2, NX[j], NY[j] + nh / 2, 1 + aj * 4, vg_mix(0x3A3448, C_AMBER, 0.3f + 0.7f * clampf(aj, 0, 1))); }
  }
  float fb = tr->p[SL_EB];
  for (int k = 0; k < 4; k++) {          /* the operators */
    float a = clampf(FMAMP[t][k] * on, 0, 1), lv = tr->p[FM_L1 + k]; int x = (int)NX[k], y = (int)NY[k], car = fm_carrier(alg, k);
    vg_round(x, y, nw, nh, 6, vg_mix(0x1A1722, car ? col : C_AMBER, clampf(0.12f + 0.25f * lv + 0.5f * a, 0, 1)));
    float rr = R[choice(tr->p[FM_R1 + k], 16)], lx = 0, ly = 0;
    for (int i = 0; i <= 24; i++) { float u = (float)i / 24.0f, yy = (float)y + nh / 2 - vd_sin(u * rr) * 9.0f * (0.3f + 0.7f * lv), xx = (float)x + 30 + u * 50; if (i) vg_line(lx, ly, xx, yy, 1, C_INK); lx = xx; ly = yy; }
    char b[12]; b[0] = (char)('1' + k); b[1] = 0; vg_text(b, x + 5, y + 2, VG_BOLD, C_INK, 0);
    b[0] = 'x'; vg_ftoa(rr, 1, b + 1); vg_text(b, x + 5, y + 17, VG_SMALL, C_DIM, 0);
    if (k == 3 && fb > 0.02f) { vg_frame(x - 2, y - 2, nw + 4, nh + 4, 1 + (int)(fb * 3), C_AMBER); vg_text("FEEDBACK", x + nw / 2, y - 14, VG_SMALL, C_AMBER, 1); }
  }
  vg_text("LEFT: HEARD. RIGHT: BENDS IT", PX0 + PW - 8, PY0 + 4, VG_SMALL, C_DIM, 2);
}
static void pic_pluck(const track_t *tr)
{
  int mode = choice(tr->p[PL_MODE], 7);
  pic_frame(mode < 2 ? "STRING" : "MODES");
  float pos = 0.05f + tr->p[PL_POS] * 0.45f, br = tr->p[PL_BRIGHT];
  if (mode < 2) {
    float lx = 0, ly = 0, ph = SIG.tt[UI.track] * 3.0f, a = 20.0f + SIG.env[UI.track] * 40.0f;
    for (int i = 0; i <= 80; i++) { float x = (float)i / 80.0f, s = 0; for (int k = 1; k <= 6; k++) s += vd_sin(x * (float)k * 0.5f) * vd_sin((float)k * pos * 0.5f) / (float)(k * k) * (k == 1 ? 1 : br) * vd_sin(ph * (float)k);
      float px = PX0 + 30 + x * (PW - 60), py = PY0 + PH * 0.55f - s * a; if (i) vg_line(lx, ly, px, py, 3, TCOL[UI.track]); lx = px; ly = py; }
    vg_circle(PX0 + 30 + pos * (PW - 60), PY0 + PH * 0.55f, 5, C_AMBER);
  } else {
    static const float MR[5][6] = { { 1, 3.93f, 9.2f, 16.4f, 25.6f, 36.1f }, { 0.5f, 1, 1.183f, 1.506f, 2.0f, 2.662f }, { 1, 2.57f, 4.18f, 5.66f, 7.3f, 9.1f }, { 1, 2.32f, 4.25f, 6.63f, 9.38f, 12.5f }, { 1, 2.0f, 2.98f, 4.2f, 5.43f, 6.8f } };
    for (int k = 0; k < 6; k++) { float r = MR[mode - 2][k], x = PX0 + 30 + clampf(vd_log2(r * 2.0f) / 5.5f, 0, 1) * (PW - 60);
      float g = vd_absf(vd_sin(((float)k + 1.0f) * pos)) / (1.0f + (float)k * (1.2f - br)), h = g * (PH - 50);
      vg_rect((int)x - 3, (int)(PY0 + PH - 10 - h), 6, (int)h, TCOL[UI.track]); }
  }
}
static void pic_grain(const track_t *tr)
{
  /* the source the grains are cut from, the window POSITION and SPRAY give them, and each grain that sounds right now:
     a bar at its place in the source, as long as SIZE, bright as it sounds (they swell and fade), the reversed ones lower */
  pic_frame("SOURCE");
  int t = UI.track, n = GLEN[t] > 0 ? GLEN[t] : 1;
  int x0 = PX0 + 10, w = PW - 20, cy = PY0 + PH / 2 + 8, hh = (PH - 36) / 2;
  static float col[240]; float top = 1e-4f;
  for (int i = 0; i < w && i / 2 < 240; i += 2) { int a = (int)((float)i / (float)w * (float)n), b = (int)((float)(i + 2) / (float)w * (float)n); float e = 0; int c = 0;
    for (int k = a; k < b && k < GMAX; k += 4) { e += GSRC[t][k] * GSRC[t][k]; c++; }
    col[i / 2] = c ? vd_sqrt(e / (float)c) : 0; if (col[i / 2] > top) top = col[i / 2]; }
  for (int i = 0; i < w && i / 2 < 240; i += 2) { int h = (int)(col[i / 2] / top * (float)hh); vg_rect(x0 + i, cy - h, 2, h * 2 + 1, vg_mix(0x100E16, TCOL[t], 0.35f)); }
  float pos = tr->p[G_POS], spray = tr->p[G_SPRAY], size = tr->p[G_SIZE];
  int px = x0 + (int)(pos * (float)w), sw = (int)(spray * (float)w * 0.5f) + 2;
  vg_rect_a(px - sw, cy - hh, sw * 2, hh * 2, 0xFFFFFF, 0.07f);
  vg_rect(px, cy - hh, 2, hh * 2, C_DIM);
  int gl = 2 + (int)((0.01f + size * size * 0.5f) * 48000.0f / (float)n * (float)w), live = 0;
  for (int k = 0; k < GVN; k++) { float g = GVIS[t][k]; if (g < 0) continue; live++;
    float a = GVAMP[t][k]; int gx = x0 + (int)(clampf(g, 0, 1) * (float)w), gy = cy - hh + 4 + (k * 7) % (hh * 2 - 8);
    vg_rect(gx - gl / 2, gy, gl, 4, vg_mix(0x100E16, C_INK, 0.25f + 0.75f * a)); }
  char b[24]; scpy(b, "GRAINS NOW: "); scat(b, vg_itoa(live, (char[8]){0})); vg_text(b, PX0 + PW - 8, PY0 + 4, VG_SMALL, live ? TCOL[t] : C_DIM, 2);
}
static void env_shape(float x, float y, float w, float h, float a, float d, float s, float r, uint32_t col, const char *name, int live, int stg, float lev)
{
  float ta = 0.02f + a * a, td = 0.04f + d * d, ts = 0.25f, tr = 0.04f + r * r, tot = ta + td + ts + tr;
  float x1 = x + ta / tot * w, x2 = x1 + td / tot * w, x3 = x2 + ts / tot * w, x4 = x + w;
  vg_line(x, y + h, x1, y, 3, col); 
  float px = x1, py = y; for (int i = 1; i <= 16; i++) { float k = (float)i / 16.0f, v = s + (1 - s) * vd_exp2(-k * 5.0f); float nx = x1 + (x2 - x1) * k, ny = y + (1 - v) * h; vg_line(px, py, nx, ny, 3, col); px = nx; py = ny; }
  vg_line(x2, y + (1 - s) * h, x3, y + (1 - s) * h, 3, col);
  px = x3; py = y + (1 - s) * h; for (int i = 1; i <= 16; i++) { float k = (float)i / 16.0f, v = s * vd_exp2(-k * 5.0f); float nx = x3 + (x4 - x3) * k, ny = y + (1 - v) * h; vg_line(px, py, nx, ny, 3, col); px = nx; py = ny; }
  vg_text(name, (int)x, (int)y - 18, VG_SMALL, C_DIM, 0);
  if (live && stg) {        /* where the newest note is on it right now */
    float k = stg == 1 ? clampf(lev, 0, 1) : stg == 2 ? (s < 0.999f ? clampf((1 - lev) / (1 - s + 1e-4f), 0, 1) : 1) : (s > 0.001f ? clampf(1 - lev / s, 0, 1) : 1);
    float px = stg == 1 ? x + k * (x1 - x) : stg == 2 ? (k > 0.97f ? x2 + (x3 - x2) * 0.5f : x1 + k * (x2 - x1)) : x3 + k * (x4 - x3), py = y + (1 - clampf(lev, 0, 1)) * h;
    vg_line(x, py, x4, py, 1, vg_mix(0x100E16, col, 0.35f)); vg_circle(px, py, 6, C_INK); vg_circle(px, py, 3, col); }
}
static void pic_env(const track_t *tr)
{
  pic_frame(0);
  const float *p = tr->p;
  { int lv = SIG.env[UI.track] > 0.002f;
  env_shape(PX0 + 20, PY0 + 34, 196, PH - 50, p[SL_A1], p[SL_D1], p[SL_S1], p[SL_R1], TCOL[UI.track], "AMP ENV", lv, VSTG[UI.track][0], VENV[UI.track][0]);
  env_shape(PX0 + 236, PY0 + 34, 196, PH - 50, p[SL_A2], p[SL_D2], p[SL_S2], p[SL_R2], C_CYAN, "ENV 2", lv, VSTG[UI.track][1], VENV[UI.track][1]); }
  /* the light: the track is playing */
  vg_circle(PX0 + PW - 14, PY0 + 12, 3 + SIG.env[UI.track] * 6, TCOL[UI.track]);
}
static float lfo_pic_v(const track_t *tr, int k, int shape, float x)
{
  float f = x - (float)(int)x;
  switch (shape) {
  case 0: return 0.5f + 0.5f * vd_sin(f); case 1: return f < 0.5f ? f * 2 : 2 - f * 2; case 2: return f; case 3: return 1 - f;
  case 4: return f < 0.5f ? 1.0f : 0.0f; case 5: { uint32_t h = (uint32_t)(f * 8.0f) * 2654435761u + (uint32_t)k; h ^= h >> 13; return (float)(h & 255) / 255.0f; }
  case 6: { float a = (float)(int)(f * 8.0f), m = f * 8.0f - a; uint32_t h1 = (uint32_t)a * 2654435761u + 7, h2 = (uint32_t)(a + 1) * 2654435761u + 7; h1 ^= h1 >> 13; h2 ^= h2 >> 13;
            float v1 = (float)(h1 & 255) / 255.0f, v2 = (float)(h2 & 255) / 255.0f, s = m * m * (3 - 2 * m); return v1 + (v2 - v1) * s; }
  default: { float p = f * 16.0f; int i = (int)p; return tr->lfo_draw[k][i & 15]; }
  }
}
static void pic_lfo(const track_t *tr)
{
  pic_frame(0);
  for (int k = 0; k < 2; k++) {
    int shape = choice(tr->p[k ? SL_L2SHAPE : SL_L1SHAPE], NLFO); float x0 = PX0 + 20 + (float)k * 216, y0 = PY0 + 34, w = 196, h = PH - 54;
    uint32_t col = k ? C_CYAN : TCOL[UI.track];
    vg_text(k ? "LFO 2" : "LFO 1", (int)x0, (int)y0 - 18, VG_SMALL, C_DIM, 0); vg_text(LFO_NAMES[shape], (int)(x0 + w), (int)y0 - 18, VG_SMALL, col, 2);
    float lx = 0, ly = 0; for (int i = 0; i <= 96; i++) { float x = (float)i / 96.0f * 2.0f, v = lfo_pic_v(tr, k, shape, x);
      float px = x0 + (float)i / 96.0f * w, py = y0 + (1 - v) * h; if (i) vg_line(lx, ly, px, py, 2, col); lx = px; ly = py; }
    float lv = LFOV[UI.track][k] * 0.5f + 0.5f; vg_rect((int)x0, (int)(y0 + (1 - lv) * h), (int)w, 1, vg_mix(0x100E16, col, 0.5f)); vg_circle(x0 + w + 8, y0 + (1 - lv) * h, 5, C_INK);
  }
}
/* the eight unusual engines: each draws what it is (XVIS from the audio, the rest from the knobs) */
static void pic_xeng(const track_t *tr, int e)
{
  const float *p = tr->p; int t = UI.track; uint32_t col = TCOL[t]; float alive = SIG.env[t] > 0.003f ? 1.0f : 0.0f;
  float cx = PX0 + PW * 0.5f, cy = PY0 + PH * 0.5f + 8;
  switch (e) {
  case E_SWARM: {
    int kind = choice(p[XW_TARGET], NSWT);
    pic_frame(SWT_NAMES[kind]);
    /* the pitches the swarm flies to (octaves over the note), as the engine picks them */
    static const float TG[7][12] = { { 0, 1, 1.585f, 2, 2.32f, 2.585f, 2.807f, 3, 3.17f, 3.32f, 3.46f, 3.585f }, { 0, 1.585f, 2.32f, 2.807f, 3.17f, 3.46f },
      { -1, 0, 1, 2, 3 }, { 0, 0.585f, 1, 1.585f, 2, 2.585f }, { 0, 0.333f, 0.583f, 0.917f, 1, 1.333f, 1.583f, 2 }, { 0, 0.03f, 0.06f, 0.09f },
      { -1, 0, 0.25f, 0.585f, 1, 1.412f, 1.59f, 2.036f } };
    static const int TGN[7] = { 12, 6, 5, 6, 8, 4, 8 };
    int nt = TGN[kind];
    for (int k = 0; k < nt; k++) { float y = PY0 + PH - 14 - (TG[kind][k] + 2.0f) / 6.5f * (PH - 34); vg_rect(PX0 + 8, (int)y, PW - 16, 1, vg_mix(0x100E16, col, 0.28f)); }
    vg_circle(cx, PY0 + PH - 10, 6 + p[XW_EMIT] * 6, C_AMBER);
    if (!alive) {                                  /* resting: the swarm hovers near its targets, as many as COUNT */
      int n = 4 + (int)(p[XW_COUNT] * 20.0f);
      for (int k = 0; k < n; k++) { uint32_t h = (uint32_t)k * 2654435761u; float tg = TG[kind][h % (uint32_t)nt];
        float x = cx + (((float)((h >> 8) & 255) / 255.0f - 0.5f) * 0.9f + 0.06f * vd_sin(SIG.tt[UI.track] * (0.2f + p[XW_CHAOS]) + (float)k * 0.31f)) * (PW * 0.45f);
        float y = PY0 + PH - 14 - (tg + 2.0f + 0.12f * p[XW_SPREAD] * vd_sin(SIG.tt[UI.track] * 0.5f + (float)k)) / 6.5f * (PH - 34);
        vg_circle(x, y, 2.5f, vg_mix(0x100E16, col, 0.45f)); }
      break; }
    for (int k = 0; k < XN; k++) { float a = XVIS[t][k][2]; if (a <= 0) continue;
      float x = cx + XVIS[t][k][1] * (PW * 0.45f), y = PY0 + PH - 14 - XVIS[t][k][0] * (PH - 34);
      vg_line(cx, PY0 + PH - 10, x, y, 1, vg_mix(0x100E16, col, 0.25f * a));
      vg_circle(x, y, 3 + a * 7, vg_mix(0x100E16, col, 0.4f + 0.6f * a)); vg_circle(x, y, 2, C_INK); }
    break; }
  case E_ORBIT: {                                 /* the planets run on the song's clock, as the engine does */
    int np = 2 + choice(p[XR_PLANETS], 5); float cyc = O_CYC[choice(p[XR_CYCLE], 5)]; const float *rt = O_RAT[choice(p[XR_RATIOS], NORAT)];
    pic_frame(ORAT_NAMES[choice(p[XR_RATIOS], NORAT)]);
    double beat = VZ.playing ? (double)VZ.tickf / PPQ : (double)SIG.tt[UI.track] * (double)SONG.bpm / 60.0;
    float ox = cx, oy = cy, rr = PH * 0.42f;
    vg_line(ox, oy, ox, oy - rr - 6, 2, C_AMBER);                                  /* the ray: crossing it rings */
    for (int k = 0; k < np; k++) { float r = rr * (float)(k + 1) / (float)np, hh = rt[k] * (1.0f + p[XR_DRIFT] * 0.013f * (float)k);
      for (int i = 0; i < 48; i++) { float a0 = (float)i / 48.0f, a1 = (float)(i + 1) / 48.0f;
        vg_line(ox + vd_sin(a0) * r * 1.6f, oy - vd_sin(a0 + 0.25f) * r, ox + vd_sin(a1) * r * 1.6f, oy - vd_sin(a1 + 0.25f) * r, 1, 0x2E2838); }
      double q = beat / cyc * hh; float an = (float)(q - (double)(long)q);
      for (int j = 1; j <= 8; j++) { float a0 = an - (float)j * 0.012f; vg_circle(ox + vd_sin(a0) * r * 1.6f, oy - vd_sin(a0 + 0.25f) * r, 3.5f - (float)j * 0.3f, vg_mix(0x100E16, col, 0.5f - (float)j * 0.05f)); }
      float hit = alive && XVIS[t][k][2] > 0 ? clampf(XVIS[t][k][2] * 2.0f, 0, 1) : 0;
      float x = ox + vd_sin(an) * r * 1.6f, y = oy - vd_sin(an + 0.25f) * r;
      if (hit > 0.05f) vg_line(ox, oy, x, y, 1, vg_mix(0x100E16, col, 0.5f * hit));
      vg_circle(x, y, 4 + hit * 9, vg_mix(0x2A2238, col, 0.4f + 0.6f * hit)); vg_circle(x, y, 3, C_INK);
      char n[8]; vg_ftoa(rt[k], rt[k] == (float)(int)rt[k] ? 0 : 1, n); vg_text(n, (int)(ox + r * 1.6f) + 4, (int)oy - 6, VG_SMALL, 0x4A4458, 0); }
    vg_circle(ox, oy, 8, C_AMBER);
    break; }
  case E_RAIN: {
    /* only the drops you hear: each one lands where it pans, small and high or big and low, and rings out as it
       sounds. The surface is the material; on top, when TIME is synced, the grid they fall on and the beat */
    int surf = choice(p[XN_SURF], NSURF), sy_ = choice(p[XN_SYNC], NRSYNC);
    pic_frame(SURF_NAMES[surf]);
    float gy = PY0 + PH - 34, wind = p[XN_WIND] * 30.0f; uint32_t sc = vg_mix(0x100E16, col, 0.55f);
    if (surf == 0) { float lx = 0, ly = 0; for (int i = 0; i <= 64; i++) { float x = PX0 + 8 + (float)i * (PW - 16) / 64.0f, y = gy + vd_sin((float)i / 16.0f + SIG.tt[UI.track] * 0.3f) * 2.0f; if (i) vg_line(lx, ly, x, y, 2, sc); lx = x; ly = y; } }
    else if (surf == 1) { for (int i = 0; i < 9; i++) { float x = PX0 + 30 + (float)i * (PW - 60) / 8.0f; for (int q = -3; q <= 3; q++) vg_line(x - 22, gy + (float)q, x + 22, gy + (float)q * 0.3f, 1, vg_mix(0x100E16, 0x3A7A3A, 0.8f - 0.1f * (float)(q < 0 ? -q : q))); } }
    else if (surf == 2) { for (int i = 0; i < 24; i++) { float x = PX0 + 8 + (float)i * (PW - 16) / 24.0f, w = (float)(PW - 16) / 24.0f; vg_line(x, gy + 4, x + w * 0.5f, gy - 4, 2, sc); vg_line(x + w * 0.5f, gy - 4, x + w, gy + 4, 2, sc); } }
    else if (surf == 3) { vg_frame(PX0 + 8, (int)gy - 30, PW - 16, 40, 1, sc); for (int i = 0; i < 4; i++) vg_line(PX0 + 40 + (float)i * 110, gy + 8, PX0 + 70 + (float)i * 110, gy - 28, 1, vg_mix(0x100E16, C_INK, 0.18f)); }
    else { for (int i = 0; i < 3; i++) vg_rect(PX0 + 8, (int)gy - 2 + i * 9, PW - 16, 6, vg_mix(0x100E16, 0x7A4A22, 0.5f - 0.12f * (float)i)); }
    /* the time on top: FREE is a chance, a grid is where they may land, lit where the beat is */
    { char h[40]; float ty = PY0 + 22;
      if (sy_ == 0) { scpy(h, "FREE: DENSITY "); scat(h, vg_itoa((int)(p[XN_DENS] * 100), (char[8]){0})); scat(h, "%"); vg_text(h, PX0 + 70, (int)ty - 8, VG_SMALL, C_DIM, 0); }
      else { int n = sy_ == 1 ? 8 : sy_ == 2 ? 16 : 32; float bp = SIG.beat * (float)(n / 4); int cur = (int)bp % n;
        for (int i = 0; i < n; i++) { float x = PX0 + 70 + (float)i * (PW - 90) / (float)n; vg_rect((int)x, (int)ty - 6, (int)((PW - 90) / n) - 2, (i % (n / 4)) ? 6 : 10, i == cur ? C_INK : vg_mix(0x100E16, col, (i % (n / 4)) ? 0.25f : 0.5f)); }
        scpy(h, "ON "); scat(h, RSYNC_NAMES[sy_]); vg_text(h, PX0 + 8, (int)ty + 6, VG_SMALL, C_DIM, 0); } }
    /* the drops */
    int nd = 0;
    if (alive) for (int k = 0; k < 12; k++) { float a = XVIS[t][k][2]; if (a <= 0) continue; nd++;
      float x = cx + XVIS[t][k][0] * (PW * 0.45f), hi = XVIS[t][k][1], big = 1.0f - hi, e = clampf(a, 0, 1);
      if (e > 0.75f) { float f = (1.0f - e) * 4.0f, top = gy - 70 + f * 60; vg_line(x - wind * (1.0f - f), top - 14 - big * 10, x, top, 2 + big * 2, vg_mix(0x100E16, C_INK, 0.9f)); }   /* it has just fallen */
      float r = (4 + big * 10) + (1.0f - e) * (16 + big * 30);
      for (int ring = 0; ring < 2; ring++) { float rr = r * (ring ? 0.6f : 1.0f); if (rr < 2) continue;
        for (int i = 0; i < 20; i++) { float a0 = (float)i / 20.0f, a1 = (float)(i + 1) / 20.0f;
          vg_line(x + vd_sin(a0) * rr, gy + vd_sin(a0 + 0.25f) * rr * 0.28f, x + vd_sin(a1) * rr, gy + vd_sin(a1 + 0.25f) * rr * 0.28f, 2, vg_mix(0x100E16, col, 0.25f + 0.75f * e)); } }
      if (e > 0.6f) for (int q = -1; q <= 1; q++) vg_line(x, gy - 2, x + (float)q * (6 + big * 8), gy - 8 - big * 12 * e, 1, vg_mix(0x100E16, C_INK, e)); }
    { char h[24]; scpy(h, "DROPS: "); scat(h, vg_itoa(nd, (char[8]){0})); vg_text(h, PX0 + PW - 90, PY0 + PH - 18, VG_SMALL, nd ? col : C_DIM, 0); }
    break; }
  case E_INSECT: {
    /* the creatures sit in the grass while the track is quiet; a note lifts them, each one calls when its chirp sounds
       (rings), the wings beat with BUZZ. Over them: one chirp of the call, the pulses as bars, where they are now */
    int sp = choice(p[XI_SPEC], NSPEC), nc = 1 + (int)(p[XI_CROWD] * 5.0f + 0.5f), np = 1 + (int)(p[XI_PULSE] * 7.0f);
    pic_frame(SPEC_NAMES[sp]);
    float gy = PY0 + PH - 6;
    for (int i = 0; i < 14; i++) { float x = PX0 + 12 + (float)i * (PW - 24) / 13.0f; float h = 20 + (float)((i * 37) % 23);
      vg_line(x, gy, x + vd_sin(SIG.tt[UI.track] * 0.3f + (float)i * 0.1f) * 4, gy - h, 2, 0x2E4A2E); }
    { float sx = PX0 + 70, sw = PW - 90, sy = PY0 + 24, sh = 16; vg_text("CALL", PX0 + 8, (int)sy, VG_SMALL, C_DIM, 0);
      for (int i = 0; i < 48; i++) { float cp = ((float)i + 0.5f) / 48.0f, g = 0;
        if (sp == 0 || sp == 2 || sp == 5) { float win = sp == 5 ? 0.35f : 0.6f; if (cp < win) { float q = cp / win * (float)(sp == 2 ? 3 : np); q -= (float)(int)q; g = q < 0.55f ? vd_sin(q / 0.55f * 0.5f) : 0.0f; g *= g; } }
        else if (sp == 1) g = 0.5f - 0.5f * vd_sin(cp + 0.25f); else g = 0.8f;
        vg_rect((int)(sx + (float)i * sw / 48.0f), (int)(sy + sh - g * sh), (int)(sw / 48.0f) - 1, (int)(g * sh) + 1, vg_mix(0x100E16, col, 0.35f + 0.5f * g)); }
      if (alive && XVIS[t][0][2] >= 0 && SIG.env[t] > 0.01f) { float px = sx + XVIS[t][0][1] * sw; vg_rect((int)px, (int)sy - 2, 2, (int)sh + 4, C_INK); } }
    static float lift[6];
    float flap = 0.5f + 0.5f * vd_sin(SIG.tt[UI.track] * (6.0f + p[XI_BUZZ] * 14.0f));
    for (int k = 0; k < nc && k < 6; k++) {
      float g = alive && XVIS[t][k][2] > 0 ? XVIS[t][k][2] : 0, on = alive && SIG.env[t] > 0.01f ? 1.0f : 0.0f;
      lift[k] += (on - lift[k]) * (on > lift[k] ? 0.25f : 0.05f);
      float hx = cx + (alive ? XVIS[t][k][0] : ((float)k / 5.0f - 0.5f)) * (PW * 0.42f);
      float rest = gy - 20 - (float)((k * 37) % 23), fly = PY0 + 66 + (float)((k * 53) % 34) + vd_sin(SIG.tt[UI.track] * 1.3f + (float)k * 1.7f) * 6.0f;
      float x = hx + lift[k] * vd_sin(SIG.tt[UI.track] * 0.7f + (float)k) * 14.0f, y = rest + (fly - rest) * lift[k];
      float wa = lift[k] > 0.2f ? (flap - 0.5f) * 16.0f * lift[k] : 3.0f;
      uint32_t wc = vg_mix(0x100E16, C_INK, 0.35f + 0.5f * lift[k]);
      vg_line(x, y, x - 11, y - 3 - wa, 2, wc); vg_line(x, y, x + 11, y - 3 - wa, 2, wc);
      if (g > 0.08f) for (int r = 0; r < 2; r++) { float rr = 8 + (float)r * 7 + g * 6; for (int i = 0; i < 8; i++) { float a0 = (float)i / 24.0f - 0.04f, a1 = (float)(i + 1) / 24.0f - 0.04f;
          vg_line(x + vd_sin(a0 + 0.25f) * rr, y - vd_sin(a0) * rr * 0.7f - 2, x + vd_sin(a1 + 0.25f) * rr, y - vd_sin(a1) * rr * 0.7f - 2, 1, vg_mix(0x100E16, col, g)); } }
      vg_circle(x, y, 4 + g * 3, vg_mix(0x2A2238, col, 0.35f + 0.65f * clampf(g * 1.5f + lift[k] * 0.3f, 0, 1))); }
    break; }
  case E_BOW: {
    int body = choice(p[XB_BODY], NBODY);
    pic_frame(BODY_NAMES[body]);
    { uint32_t bc = vg_mix(0x100E16, col, 0.22f); float by = cy + 20, glow = 0.22f + SIG.env[t] * 0.6f; bc = vg_mix(0x100E16, col, glow);   /* the body it sings through */
      if (body == 0) { for (int q = 0; q < 2; q++) { float fx = cx + (q ? 60.0f : -60.0f); vg_line(fx, by - 18, fx, by + 10, 3, bc); vg_circle(fx, by - 18, 3, bc); vg_circle(fx, by + 10, 3, bc); } }
      else if (body == 1) { vg_frame((int)cx - 120, (int)by - 22, 240, 40, 2, bc); vg_circle(cx, by - 2, 12, bc); vg_circle(cx, by - 2, 9, 0x100E16); }
      else if (body == 2) { for (int q = 0; q < 16; q++) { float a0 = (float)q / 32.0f + 0.25f, a1 = (float)(q + 1) / 32.0f + 0.25f; vg_line(cx + vd_sin(a0 + 0.25f) * 50, by - 26 + vd_sin(a0) * 30, cx + vd_sin(a1 + 0.25f) * 50, by - 26 + vd_sin(a1) * 30, 2, bc); }
        vg_line(cx, by + 4, cx, by + 16, 2, bc); vg_line(cx - 22, by + 16, cx + 22, by + 16, 2, bc); }
      else { for (int q = 0; q < 5; q++) vg_line(cx - 130 + (float)q * 8, by + 16 - (float)q * 3, cx + 130 - (float)q * 8, by + 16 - (float)q * 3, 1, bc); } }
    float x0 = PX0 + 24, x1 = PX0 + PW - 24, y = cy - 14, a = SIG.env[t] * 30.0f, ph = SIG.tt[UI.track] * 20.0f;
    float lx = x0, ly = y;
    for (int i = 1; i <= 80; i++) { float u = (float)i / 80.0f, d = vd_sin(u * 0.5f) * a * vd_sin(ph) + vd_sin(u) * a * 0.3f * p[XB_BRIGHT] * vd_sin(ph * 2.0f);
      float x = x0 + u * (x1 - x0), yy = y + d; vg_line(lx, ly, x, yy, 3, col); lx = x; ly = yy; }
    float bx = x0 + (0.04f + p[XB_POS] * 0.3f) * (x1 - x0);
    float bo = vd_sin(SIG.tt[UI.track] * (0.15f + p[XB_SPEED] * 0.6f)) * 30.0f * (alive ? 1.0f : 0.25f);
    vg_line(bx - 40 + bo, y - 20 - p[XB_PRESS] * 10, bx + 40 + bo, y - 20 - p[XB_PRESS] * 10, 4, C_AMBER);
    vg_line(bx + bo, y - 20, bx, y - 2, 1, C_DIM);
    break; }
  case E_BLOW: {
    int b = choice(p[XF_BORE], NBORE);
    pic_frame(BORE_NAMES[b]);
    float x0 = PX0 + 40, x1 = PX0 + PW - 30, y = cy;
    if (b == 1) { for (int k = 0; k < 7; k++) { float h = (110 - (float)k * 12) * (float)PH / 150.0f; vg_round((int)(x0 + (float)k * 52), (int)(y - 30), 40, (int)h, 6, vg_mix(0x1A1722, col, 0.3f + 0.1f * (float)k)); } }
    else if (b == 2) { vg_circle(cx, y, 58, vg_mix(0x1A1722, col, 0.5f)); for (int k = 0; k < 4; k++) vg_circle(cx - 30 + (float)k * 20, y - 10 + (float)(k & 1) * 16, 5, 0x100E16); }
    else { vg_round((int)x0, (int)(y - 14), (int)(x1 - x0), 28, 12, vg_mix(0x1A1722, col, 0.5f)); for (int k = 0; k < 6; k++) vg_circle(x0 + 120 + (float)k * 40, y, 5, 0x100E16); }
    for (int i = 0; i < 12 && alive; i++) { float ph = SIG.tt[UI.track] * 1.5f + (float)i / 12.0f; ph -= (float)(int)ph;
      vg_circle(x0 - 26 + ph * 30, y - 22 - vd_sin(ph * 2.0f + (float)i) * 8 * p[XF_NOISE], 2, C_CYAN); }
    break; }
  case E_CHAOS: {
    int sy = choice(p[XC_SYS], NCSYS);
    pic_frame(CSYS_NAMES[sy]);
    /* what you hear, drawn: the attractor's x is the left channel, its y the right. One turn of the figure is one period of
       the note (hundreds a second); the figure is the last few turns as they sounded. CHAOS: how much each turn differs
       from the last (one clean loop .. a storm). Quiet: a line that says so */
    { int on = SIG.env[t] > 0.003f;
      float sx = (PW - 140) * 0.5f, syy = (PH - 44) * 0.5f, ox = PX0 + 10 + sx, oy = PY0 + 22 + syy;
      vg_line(ox - sx, oy, ox + sx, oy, 1, 0x221E2C); vg_line(ox, oy - syy, ox, oy + syy, 1, 0x221E2C);
      vg_text("L", (int)(ox + sx) - 10, (int)oy + 2, VG_SMALL, C_DIM, 0); vg_text("R", (int)ox + 4, (int)(oy - syy), VG_SMALL, C_DIM, 0);
      if (on) { int w = CXY_W[t], n = 300; float lx = 0, ly = 0;
        for (int i = n; i > 0; i--) { int k = (w - i + CXYN) & (CXYN - 1); float x = ox + clampf(CXY[t][k][0], -1.2f, 1.2f) * sx * 0.8f, y = oy - clampf(CXY[t][k][1], -1.2f, 1.2f) * syy * 0.8f;
          if (i < n) vg_line(lx, ly, x, y, 2, vg_mix(0x100E16, col, 0.25f + 0.75f * (1.0f - (float)i / (float)n))); lx = x; ly = y; }
        vg_circle(lx, ly, 4, C_INK); }
      else vg_text("PLAY A NOTE: ITS SOUND IS DRAWN HERE", (int)ox, (int)oy - 6, VG_SMALL, C_DIM, 1);
      /* the side: what the knobs do to it */
      int tx = PX0 + PW - 122, ty = PY0 + 26; char h[24];
      vg_text("X: LEFT, Y: RIGHT", tx, ty, VG_SMALL, C_DIM, 0); vg_text("1 TURN = 1 CYCLE", tx, ty + 14, VG_SMALL, C_DIM, 0);
      scpy(h, p[XC_CHAOS] < 0.3f ? "CLEAN LOOPS" : p[XC_CHAOS] < 0.7f ? "LOOPS WANDER" : "A STORM"); vg_text(h, tx, ty + 34, VG_SMALL, col, 0);
      vg_rect(tx, ty + 50, 100, 4, 0x2A2436); vg_rect(tx, ty + 50, (int)(100 * p[XC_CHAOS]), 4, col);
      { int oc = choice(p[XC_SPEED], 5) - 2; scpy(h, "OCTAVE "); if (oc > 0) scat(h, "+"); scat(h, vg_itoa(oc, (char[8]){0})); vg_text(h, tx, ty + 58, VG_SMALL, C_DIM, 0); } }
    break; }
  case E_BYTE: {
    int f = choice(p[XY_FORM], NBYTE);
    pic_frame(BYTE_NAMES[f]);
    uint32_t a = (uint32_t)(p[XY_A] * 15.0f + 0.5f), b = (uint32_t)(p[XY_B] * 15.0f + 0.5f), c = (uint32_t)(p[XY_C] * 15.0f + 0.5f);
    int bits = 1 + choice(p[XY_BITS], 8);
    uint32_t t0 = (uint32_t)(SIG.tt[UI.track] * 8000.0f * (alive ? 1.0f : 0.05f)) & ~255u;
    for (int i = 0; i < PW - 16; i += 2) { uint32_t v = byte_formula(f, t0 + (uint32_t)i * 16u, a, b, c) & 255u; if (bits < 8) v = (v >> (8 - bits)) << (8 - bits);
      int h = (int)((float)v / 255.0f * (PH - 34)); vg_rect(PX0 + 8 + i, PY0 + PH - 6 - h, 2, h, vg_mix(0x100E16, col, 0.35f + 0.65f * (float)v / 255.0f)); }
    break; }
  }
}
static void pic_xeng2(const track_t *tr, int e)
{
  const float *p = tr->p; int t = UI.track; uint32_t col = TCOL[t]; float env = SIG.env[t], alive = env > 0.003f ? 1.0f : 0.0f;
  float cx = PX0 + PW * 0.5f, cy = PY0 + PH * 0.5f + 8, T = SIG.tt[UI.track];
  switch (e) {
  case E_KEYS: {
    int m = choice(p[XK_MODEL], NKEYM);
    pic_frame(KEYM_NAMES[m]);
    /* the tines (or reeds, or strings) over the keys: the played one shivers as long as DECAY lets it, the hammer as hard as
       HARDNESS, BELL lights the tine's tip, BARK the speakers' growl */
    int pk = ((VZ.last_note[t] % 24) + 24) % 24; float dec = 0.3f + p[XK_DECAY] * 2.5f;
    for (int k = 0; k < 24; k++) {
      float x = PX0 + 30 + (float)k * 16.5f, len = ((m >= 3 ? 90.0f : 70.0f) - (float)k * (m >= 3 ? 2.6f : 1.8f) + p[XK_STRETCH] * 10.0f) * (float)(PH - 46) / 100.0f;
      float on = k == pk ? env : (k == (pk + 7) % 24 || k == (pk + 4) % 24) ? env * 0.4f : 0;
      float sh = alive * on * (4.0f + 6.0f / dec) * vd_sin(T * (9.0f + (float)k) + (float)k * 0.3f);
      vg_line(x, PY0 + 24, x + sh, PY0 + 24 + len, m >= 3 ? 1 : 3, vg_mix(0x2A2436, col, 0.35f + 0.65f * on + 0.2f * p[XK_BELL]));
      if (p[XK_BELL] > 0.05f) vg_circle(x + sh, PY0 + 24 + len, 1.5f + p[XK_BELL] * 3.0f * (0.4f + on), vg_mix(0x100E16, C_INK, 0.3f + 0.7f * on));
      float hs = 4 + p[XK_HARD] * 5; vg_rect((int)(x - hs * 0.5f), PY0 + 24 + (int)len + 4, (int)hs, (int)(4 + p[XK_HARD] * 6), k == pk && alive ? C_AMBER : m == 3 ? 0x6A5A4A : 0x3A3448);
    }
    float tp = vd_sin(XROT[t][0]) * p[XK_TREM];
    for (int s = 0; s < 2; s++) { float a = 0.5f + 0.5f * (s ? -tp : tp); float x = s ? PX0 + PW - 34 : PX0 + 22;
      vg_circle(x, cy, 8 + a * 8 * (0.3f + alive) + p[XK_BARK] * 4, vg_mix(0x100E16, C_AMBER, clampf(0.25f + 0.7f * a, 0, 1))); vg_circle(x, cy, 4, 0x100E16); }
    break; }
  case E_ORGAN: {
    int r = choice(p[XO_REG], NOREG); const uint8_t *db = organ_reg(r);
    pic_frame(OREG_NAMES[r]);
    static const uint32_t DBC[9] = { 0x7A3A1A, 0x7A3A1A, 0xE8E0D0, 0xE8E0D0, 0x202020, 0xE8E0D0, 0x202020, 0x202020, 0xE8E0D0 };
    for (int k = 0; k < 9; k++) { int x = PX0 + 20 + k * 26, h = 8 + db[k] * (PH - 40) / 9;
      vg_rect(x, PY0 + 22, 18, h, DBC[k]); vg_frame(x, PY0 + 22, 18, h, 1, 0x4A4458);
      vg_round(x - 2, PY0 + 22 + h - 6, 22, 10, 3, k < 2 ? 0x9A5A2A : k == 4 || k == 6 || k == 7 ? 0x404040 : 0xF0EAE0); }
    /* the rotor: the horn turns over the drum */
    float hx = PX0 + PW - 96, hy = PY0 + PH * 0.42f, a = XROT[t][0], d = XROT[t][1];
    vg_circle(hx, hy + 24, 24, 0x221E2C);
    for (int k = 0; k < 6; k++) { float aa = d + (float)k / 6.0f; vg_line(hx, hy + 24, hx + vd_sin(aa) * 22, hy + 24 + vd_sin(aa + 0.25f) * 9, 2, 0x3A3448); }
    float hxx = vd_sin(a) * 52, hyy = vd_sin(a + 0.25f) * 10;
    vg_line(hx - hxx, hy - 12 - hyy, hx + hxx, hy - 12 + hyy, 5, vg_mix(0x2A2436, col, 0.8f));
    vg_circle(hx + hxx, hy - 12 + hyy, 8, C_AMBER); vg_circle(hx - hxx, hy - 12 - hyy, 5, 0x3A3448);
    break; }
  case E_STRINGS: {
    int sec = choice(p[XS_SECTION], NSECT);
    pic_frame(SECT_NAMES[sec]);
    /* the section: rows of bows (strings), mouths (choir), bells (brass), swaying with the ensemble */
    for (int row = 0; row < 3; row++) for (int k = 0; k < 9; k++) {
      float x = PX0 + 40 + (float)k * 46 + (float)(row & 1) * 22, y = PY0 + 36 + (float)row * (float)(PH - 46) / 3.0f;
      float sway = vd_sin(T * (0.6f + p[XS_ENS]) + (float)(k + row * 3) * 0.37f) * 5 * (0.3f + p[XS_ENS]);
      float on = alive * env * 2.0f; if (on > 1) on = 1;
      uint32_t c = vg_mix(0x2A2436, row == 0 ? col : row == 1 ? C_CYAN : C_AMBER, 0.35f + 0.6f * on);
      int kind = sec == 4 ? row + (row == 2 ? 1 : 0) : sec;
      if (kind <= 1) { vg_line(x - 14, y + 10 + sway, x + 14, y - 10 - sway, 2, c); vg_line(x - 4, y - 14, x - 4, y + 14, 1, 0x4A4458); }
      else if (kind == 2) { vg_circle(x, y, 9, 0x221E2C); vg_round((int)(x - 4), (int)(y - 2 - on * 4), 8, (int)(4 + on * 8 + sway * 0.4f), 3, c); }
      else { vg_tri(x - 14, y - 10 - on * 4, x - 14, y + 10 + on * 4, x + 12, y, c); vg_rect((int)x + 10, (int)y - 2, 14, 4, 0x4A4458); }
    }
    break; }
  case E_CHIP: {                                  /* a tracker: one cycle of the wave in pixels, the arpeggio's notes as rows, the pitch */
    int w = choice(p[XH_WAVE], NCHW), ar = choice(p[XH_ARP], NCARP), sp = choice(p[XH_SPEED], NCSPD);
    pic_frame(CHW_NAMES[w]);
    /* the wave: one cycle, 4-bit steps, the pulse width as you hear it (SWEEP moves it) */
    float pw = clampf(0.5f - p[XH_PW] * 0.45f + vd_sin(T * (0.3f + p[XH_PWM] * 2.0f)) * p[XH_PWM] * 0.2f, 0.04f, 0.96f);
    int bs = 4 + (int)((1.0f - p[XH_BITS]) * 6.0f), wx = PX0 + 12, wy = PY0 + 30, ww = 176, wh = 70, cols = ww / bs;
    vg_rect(wx, wy + wh / 2, ww, 1, 0x2A2436);
    for (int i = 0; i < cols; i++) { float ph = ((float)i + 0.5f) / (float)cols, v;
      switch (w) { case 0: v = ph < pw ? 1 : -1; break; case 2: v = (float)(int)((ph < 0.5f ? 4 * ph - 1 : 3 - 4 * ph) * 4.0f) / 4.0f; break;
        case 3: { uint32_t h = (uint32_t)(i + (int)(T * 30.0f) * 7) * 2654435761u; v = (h >> 15 & 1) ? 0.8f : -0.8f; break; }
        case 4: { float q = ph * 1.6f; v = 2 * (q - (float)(int)q) - 1; break; } case 5: v = (ph < 0.5f ? 1.0f : -1.0f) * (ph * 4.0f - (float)(int)(ph * 4.0f) < 0.5f ? 1.0f : -1.0f); break;
        case 6: v = 0.5f * ((ph < pw ? 1.0f : -1.0f) + 2 * ph - 1); break; default: v = 2 * ph - 1; }
      int y = wy + wh / 2 - (int)(v * (float)(wh / 2 - bs)) / bs * bs; vg_rect(wx + i * bs, y - bs / 2, bs - 1, bs - 1, vg_mix(0x100E16, col, 0.55f + 0.45f * alive)); }
    if (w == 0 || w == 6) { char n[8]; vg_text("WIDTH", wx, wy + wh + 6, VG_SMALL, C_DIM, 0); vg_text(vg_itoa((int)(pw * 100.0f + 0.5f), n), wx + 60, wy + wh + 6, VG_SMALL, C_INK, 0); vg_text("%", wx + 82, wy + wh + 6, VG_SMALL, C_INK, 0); }
    /* the arpeggio: four rows, the note each plays over the key note, the one playing now lit */
    int tx = PX0 + 206, ty = PY0 + 26; char n[8];
    vg_text(ar ? CARP_NAMES[ar] : "NO ARP", tx, ty - 2, VG_SMALL, ar ? C_INK : C_DIM, 0); vg_text(CSPD_NAMES[sp], tx + 110, ty - 2, VG_SMALL, C_DIM, 0);
    int cur = alive ? (int)XVIS[t][0][0] & 3 : -1; int root = VZ.last_note[t];
    for (int r = 0; r < (ar ? 4 : 1); r++) { int y = ty + 16 + r * 19, on = r == cur && ar;
      vg_rect(tx, y, 150, 17, on ? vg_mix(0x100E16, col, 0.7f) : 0x17141F);
      int nt = root + CHIP_ARP[ar][r]; scpy(n, KEY_NAMES[((nt % 12) + 12) % 12]); scat(n, "-"); { char o[4]; scat(n, vg_itoa(nt / 12 - 1, o)); }
      vg_text(vg_itoa(r, (char[4]){0}), tx + 6, y + 2, VG_SMALL, 0x5A5468, 0); vg_text(n, tx + 30, y + 2, VG_SMALL, on ? 0x100E16 : C_INK, 0); if (!ar) vg_text("ONE NOTE", tx + 75, y + 2, VG_SMALL, C_DIM, 0);
      char d[6] = "+"; { char o[4]; scat(d, vg_itoa(CHIP_ARP[ar][r], o)); } if (ar) vg_text(d, tx + 140, y + 2, VG_SMALL, on ? 0x100E16 : C_DIM, 2); }
    /* the pitch over the note's first half second: DRUM DROP falls from above, VIBRATO wobbles after a quarter */
    int gx = PX0 + 372, gy = PY0 + 30, gw = 70, gh = 90; vg_frame(gx, gy, gw, gh, 1, 0x2A2436); vg_text("PITCH", gx, gy - 14, VG_SMALL, C_DIM, 0);
    float lx = 0, ly = 0; for (int i = 0; i <= 35; i++) { float tt = (float)i / 35.0f * 0.6f, dr = p[XH_DROP] * 36.0f * vd_exp2(-tt * 18.0f * 1.4427f);
      float vb = tt > 0.25f ? vd_sin(tt * 6.0f) * p[XH_VIB] * 0.35f * clampf((tt - 0.25f) * 3.0f, 0, 1) * 12.0f : 0;
      float px = (float)gx + (float)i * 2.0f, py = (float)(gy + gh / 2) - clampf((dr + vb) / 36.0f, -0.5f, 1.0f) * (float)(gh / 2 - 4);
      if (i) vg_line(lx, ly, px, py, 2, C_INK); lx = px; ly = py; }
    if (alive) { float a0 = clampf(XVIS[t][0][2] / 0.6f, 0, 1); vg_rect(gx + (int)(a0 * (float)gw), gy, 1, gh, C_INK); }
    break; }
  case E_METAL: {
    int mat = choice(p[XM_MAT], NMMAT);
    pic_frame(MMAT_NAMES[mat]);
    if (mat == 1 || mat == 4) {   /* a gong or a bowl: rings that breathe with the beating */
      float beat = 0.5f + 0.5f * vd_sin(T * p[XM_OMBAK] * p[XM_OMBAK] * 9.0f);
      for (int k = 4; k >= 0; k--) vg_circle(cx, cy, 10 + (float)k * 8 + env * 8 * beat, vg_mix(0x100E16, k & 1 ? col : C_AMBER, 0.25f + 0.12f * (float)(5 - k) * (0.4f + alive * beat)));
      vg_circle(cx, cy, 10, 0x100E16);
    } else {                       /* bars in pairs: the left of each pair and its slightly sharper twin */
      for (int k = 0; k < 7; k++) for (int s = 0; s < 2; s++) {
        float len = (120 - (float)k * 11) * (float)(PH - 30) / 120.0f, x = PX0 + 36 + (float)k * 58 + (float)s * 20;
        float ring = alive * env * 4 * vd_sin(T * (20.0f + (float)k * 3 + (float)s * p[XM_OMBAK] * 9.0f));
        vg_round((int)x, (int)(cy - len * 0.5f + ring), 14, (int)len, 4, vg_mix(0x2A2436, s ? C_AMBER : col, 0.55f + 0.3f * alive));
        vg_circle(x + 7, cy - len * 0.5f + 8 + ring, 2, 0x100E16); vg_circle(x + 7, cy + len * 0.5f - 8 + ring, 2, 0x100E16); }
    }
    break; }
  case E_CHOP: {
    int src = choice(p[XQ_SRC], NQSRC), ns = (int[]){ 4, 8, 16 }[choice(p[XQ_SLICES], 3)];
    pic_frame(QSRC_NAMES[src]);
    int len = GLEN[t]; const float *g = GSRC[t];
    int x0 = PX0 + 10, w = PW - 20, y = (int)cy, hh = PH / 2 - 26;
    int cur = alive && XVIS[t][0][2] > 0 ? (int)XVIS[t][0][1] : -1;
    for (int k = 0; k < ns; k++) { int a = x0 + k * w / ns, b = x0 + (k + 1) * w / ns;
      vg_rect(a, y - hh, b - a - 1, hh * 2, k == cur ? vg_mix(0x100E16, col, 0.35f) : (k & 1 ? 0x17141F : 0x1B1824)); }
    if (len > 1000) for (int i = 0; i < w; i++) { int a = (int)((long)i * len / w), b = (int)((long)(i + 1) * len / w); float pk = 0;
      for (int j = a; j < b; j += 8) { float v = vd_absf(g[j]); if (v > pk) pk = v; }
      int hgt = (int)(pk * (float)hh); vg_rect(x0 + i, y - hgt, 1, hgt * 2 + 1, i * ns / w == cur ? C_INK : vg_mix(0x100E16, col, 0.7f)); }
    if (cur >= 0) { float px = (float)x0 + XVIS[t][0][0] * (float)w; vg_rect((int)px, y - hh - 4, 2, hh * 2 + 8, C_AMBER); }
    else if (len < 1000) vg_text("SHIFT+F6 RECORDS FOUR BARS", (int)cx, y - 6, VG_BOLD, C_DIM, 1);
    break; }
  }
}
static const uint32_t EMC[NEM] = { 0xFF4FA8, 0x4FE8FF, 0xFFC23A, 0x8CFF5A };
static void pic_canvas(const track_t *tr)
{
  const float *p = tr->p; int t = UI.track; float alive = SIG.env[t] > 0.003f ? 1.0f : 0.0f;
  int set = choice(p[XV_SET], NVSET), ne = 1 + choice(p[XV_COUNT], 4), sel = UI.bank[PG_SOUND] < NEM ? UI.bank[PG_SOUND] : -1;
  pic_frame(VSET_NAMES[set]);
  int x0 = PX0 + 10, w = PW - 20, y0 = PY0 + 26, lh = (PH - 34) / 4, len = GLEN[t], lane = len / 4;
  const float *g = GSRC[t];
  /* four lanes of sound, eight columns: the waveform drawn as light, brighter under the emitters */
  for (int L = 0; L < 4; L++) {
    int yc = y0 + L * lh + lh / 2;
    vg_rect(x0, y0 + L * lh, w, lh - 2, L & 1 ? 0x15121C : 0x191622);
    for (int c = 1; c < 8; c++) vg_rect(x0 + c * w / 8, y0 + L * lh, 1, lh - 2, 0x26222F);
    if (lane > 1000) for (int i = 0; i < w; i += 2) { int a = L * lane + (int)((long)i * lane / w), b = L * lane + (int)((long)(i + 2) * lane / w); float pk = 0;
      for (int j = a; j < b; j += 16) { float v = vd_absf(g[j]); if (v > pk) pk = v; }
      float near = 0; for (int k = 0; k < ne; k++) { float dx = (float)i / (float)w - EMX[t][k], dy = (float)L / 3.0f - EMY[t][k]; float d = dx * dx * 16 + dy * dy * 4; if (d < 1) near += 1 - d; }
      int h = (int)(pk * (float)(lh / 2 - 3)); vg_rect(x0 + i, yc - h, 2, h * 2 + 1, vg_mix(0x2A2436, TCOL[t], clampf(0.35f + near * 0.6f, 0, 1))); }
  }
  /* the grains: sparks flying out of the lanes */
  for (int j = NEM; j < XN && alive; j++) { float a = XVIS[t][j][2]; if (a <= 0) continue;
    float gx = (float)x0 + XVIS[t][j][0] * (float)w, gy = (float)y0 + XVIS[t][j][1] * 3.0f * (float)lh + (float)lh * 0.5f;
    vg_circle(gx, gy, 1.5f + a * 3.0f, vg_mix(0x100E16, C_INK, a)); }
  /* the emitters, with a trail of where they were */
  static float tx[NEM][10], ty[NEM][10]; static int ti;
  if ((UI.frame & 3) == 0) { ti = (ti + 1) % 10; for (int k = 0; k < NEM; k++) { tx[k][ti] = EMX[t][k]; ty[k][ti] = EMY[t][k]; } }
  for (int k = 0; k < ne; k++) {
    for (int q = 1; q < 10; q++) { int i = (ti - q + 10) % 10; float fx = (float)x0 + tx[k][i] * (float)w, fy = (float)y0 + ty[k][i] * 3.0f * (float)lh + (float)lh * 0.5f;
      vg_circle(fx, fy, 5.0f - (float)q * 0.4f, vg_mix(0x100E16, EMC[k], 0.5f - (float)q * 0.05f)); }
    float ex = (float)x0 + EMX[t][k] * (float)w, ey = (float)y0 + EMY[t][k] * 3.0f * (float)lh + (float)lh * 0.5f;
    float pulse = alive * (0.5f + 0.5f * vd_sin(SIG.tt[UI.track] * (2.0f + p[CV_DN[k]] * 8.0f)));
    vg_circle(ex, ey, 11 + pulse * 5 + p[CV_SZ[k]] * 6, vg_mix(0x100E16, EMC[k], 0.35f));
    vg_circle(ex, ey, 8, EMC[k]);
    if (k == sel) vg_frame((int)ex - 13, (int)ey - 13, 26, 26, 2, C_INK);
    char n[4]; vg_text(vg_itoa(k + 1, n), (int)ex, (int)ey - 5, VG_BOLD, 0x100E16, 1);
  }
  /* the selected emitter's home (COLUMN, LANE): MOTION moves it around there */
  if (sel >= 0 && sel < ne) { float hx = (float)x0 + p[CV_X[sel]] * (float)w, hy = (float)y0 + p[CV_Y[sel]] * 3.0f * (float)lh + (float)lh * 0.5f;
    vg_line(hx - 8, hy, hx + 8, hy, 1, C_INK); vg_line(hx, hy - 8, hx, hy + 8, 1, C_INK); }
  { char h[64]; scpy(h, "4 LANES, "); scat(h, vg_itoa(ne, (char[4]){0})); scat(h, ne > 1 ? " EMITTERS PLAY WHERE THEY SIT: DRAG ONE" : " EMITTER PLAYS WHERE IT SITS: DRAG IT");
    vg_text(h, PX0 + PW - 6, PY0 + 6, VG_SMALL, C_DIM, 2); }
  if (len < 4000) vg_text("SHIFT+F6 RECORDS FOUR BARS", PX0 + PW / 2, PY0 + PH / 2, VG_BOLD, C_DIM, 1);
}
/* CANVAS: a finger on the picture takes the nearest emitter and moves it */
static int canvas_touch(int id, int x, int y)
{
  track_t *tr = &SONG.trk[UI.track];
  if (UI.page != PG_SOUND || tr->engine != E_CANVAS || UI.lab || UI.mind || UI.clips) return 0;
  int x0 = PX0 + 10, w = PW - 20, y0 = PY0 + 26, lh = (PH - 34) / 4;
  static int grab = -1;
  if (id == VIBE_TOUCH_UP) { grab = -1; return 1; }
  if (y < PY0 || y > PY0 + PH + 10) return 0;
  float fx = clampf((float)(x - x0) / (float)w, 0, 1), fy = clampf(((float)(y - y0) - (float)lh * 0.5f) / (3.0f * (float)lh), 0, 1);
  int ne = 1 + choice(tr->p[XV_COUNT], 4);
  if (id == VIBE_TOUCH_DOWN || grab < 0) { float best = 9; grab = 0;
    for (int k = 0; k < ne; k++) { float dx = fx - EMX[UI.track][k], dy = (fy - EMY[UI.track][k]) * 0.5f, d = dx * dx + dy * dy; if (d < best) { best = d; grab = k; } }
    UI.bank[PG_SOUND] = grab; labels(); }
  tr->p[CV_X[grab]] = fx; tr->p[CV_Y[grab]] = fy; UI.dirty = 1;
  return 1;
}
static void pic_compass(const track_t *tr)
{
  const float *p = tr->p; int t = UI.track; float alive = SIG.env[t] > 0.003f ? 1.0f : 0.0f;
  pic_frame(PPATH_NAMES[choice(p[XP_PATH], NPPATH)]);
  int fx = PX0 + 120, fy = PY0 + 22, fw = 200, fh = PH - 30;
  vg_rect(fx, fy, fw, fh, 0x15121C); vg_frame(fx, fy, fw, fh, 1, 0x3A3448);
  for (int i = 1; i < 4; i++) { vg_rect(fx + i * fw / 4, fy, 1, fh, 0x221E2C); vg_rect(fx, fy + i * fh / 4, fw, 1, 0x221E2C); }
  static const int SL[4] = { XP_A, XP_B, XP_C, XP_D };
  for (int c = 0; c < 4; c++) {           /* each corner: its name and its spectrum as bars */
    int sp = choice(p[SL[c]], NPSPEC), right = c & 1, low = c >> 1;
    int bx = right ? fx + fw + 10 : PX0 + 8, by = low ? fy + fh - 50 : fy + 2;
    vg_text(PSPEC_NAMES[sp], right ? bx : bx, by, VG_SMALL, C_DIM, 0);
    for (int k = 0; k < NPH; k++) { int h = (int)(clampf(compass_partial(sp, k), 0, 1) * 30.0f); vg_rect(bx + k * 6, by + 48 - h, 4, h, vg_mix(0x2A2436, TCOL[t], 0.6f)); }
  }
  /* the orbit and the orbiter */
  static float tx[16], ty[16]; static int ti;
  float ox = p[XP_X], oy = p[XP_Y];
  if (alive) { ox = XVIS[t][0][0]; oy = XVIS[t][0][1]; }
  else {                                            /* resting: the orbiter shows its path anyway, at its speed */
    float sp = (0.05f + p[XP_SPEED] * p[XP_SPEED] * 2.0f) * SONG.bpm / 60.0f * 0.25f, r = p[XP_SIZE] * 0.5f, a = SIG.tt[UI.track] * sp; a -= (float)(int)a;
    switch (choice(p[XP_PATH], NPPATH)) {
    case 1: ox += r * vd_sin(a); oy += r * vd_sin(a + 0.25f); break;
    case 2: ox += r * vd_sin(a); { float a2 = a * 2.0f; a2 -= (float)(int)a2; oy += r * vd_sin(a2) * 0.7f; } break;
    case 3: { float q = a * 4.0f; int sg = (int)q; float f = q - (float)sg; static const float DX[5] = { 1, 0, -1, 0, 1 }, DY[5] = { 0, 1, 0, -1, 0 };
      ox += r * (DX[sg] + (DX[sg + 1] - DX[sg]) * f); oy += r * (DY[sg] + (DY[sg + 1] - DY[sg]) * f); break; }
    case 4: ox += r * (a < 0.5f ? 4.0f * a - 1.0f : 3.0f - 4.0f * a); break;
    case 5: ox += r * (0.7f * vd_sin(a) + 0.3f * vd_sin(a * 3.7f + 0.2f)); oy += r * (0.6f * vd_sin(a * 1.3f + 0.5f) + 0.4f * vd_sin(a * 2.9f)); break;
    default: break;
    }
    ox = clampf(ox, 0, 1); oy = clampf(oy, 0, 1); }
  if ((UI.frame & 1) == 0) { ti = (ti + 1) & 15; tx[ti] = ox; ty[ti] = oy; }
  for (int q = 1; q < 16; q++) { int i = (ti - q + 16) & 15; vg_circle((float)fx + tx[i] * (float)fw, (float)fy + ty[i] * (float)fh, 6.0f - (float)q * 0.35f, vg_mix(0x100E16, C_AMBER, 0.55f - (float)q * 0.03f)); }
  vg_circle((float)fx + ox * (float)fw, (float)fy + oy * (float)fh, 9 + alive * 3, C_AMBER);
  vg_circle((float)fx + ox * (float)fw, (float)fy + oy * (float)fh, 4, 0x100E16);
  /* the sound now: the mixed spectrum at the bottom */
  for (int k = 0; k < NPH && alive; k++) { float v = clampf(XVIS[t][k + 1][0], 0, 1); int h = (int)(v * 40.0f);
    vg_rect(fx + fw / 2 - NPH * 5 + k * 10, fy + fh - 2 - h, 8, h, vg_mix(0x2A2436, C_INK, 0.3f + 0.7f * v)); }
}
static const char *slot_name(int k);
static const char *mdst_label(int d) { if (d >= D_SLOT0) { const char *n = slot_name(d - D_SLOT0); return n ? n : "NOT USED"; } return MDST_NAMES[d]; }
/* MATRIX: the eight links, source > target, each with its amount and the source moving now */
static float msrc_now(const track_t *tr, int src)
{
  int t = UI.track;
  switch (src) {
  case 1: case 13: case 12: return SIG.env[t];
  case 2: return LFOV[t][0] * 0.5f + 0.5f; case 3: return LFOV[t][1] * 0.5f + 0.5f;
  case 4: return 0.8f; case 5: return (float)(VZ.last_note[t] % 48) / 48.0f;
  case 6: { uint32_t h = (uint32_t)VZ.hits[t] * 2654435761u; h ^= h >> 13; return (float)(h & 255) / 255.0f; }
  case 7: case 8: case 9: case 10: return tr->p[SL_MAC0 + src - 7];
  default: return 0;
  }
}
static void pic_matrix(const track_t *tr)
{
  pic_frame(0);
  for (int k = 0; k < 8; k++) {
    int src = choice(tr->p[SL_MSRC0 + k], NMSRC), dst = choice(tr->p[SL_MDST0 + k], NMDST); float amt = tr->p[SL_MAMT0 + k] * 2 - 1;
    int x = PX0 + 8 + (k & 1) * 222, y = PY0 + 8 + (k >> 1) * 35, sel = k == UI.mslot, used = src && dst && vd_absf(amt) > 0.01f;
    vg_round(x, y, 214, 30, 5, sel ? 0x2A2238 : 0x17141F); if (sel) vg_frame(x, y, 214, 30, 1, TCOL[UI.track]);
    char n[4]; vg_text(vg_itoa(k + 1, n), x + 6, y + 8, VG_SMALL, 0x5A5468, 0);
    if (!used) { vg_text("-", x + 24, y + 8, VG_SMALL, 0x4A4458, 0); continue; }
    vg_text(MSRC_NAMES[src], x + 22, y + 3, VG_SMALL, C_INK, 0); vg_text(mdst_label(dst), x + 206, y + 3, VG_SMALL, TCOL[UI.track], 2);
    float v = msrc_now(tr, src); int bw = 180, mid = x + 22 + bw / 2, len = (int)(amt * (float)bw * 0.5f);
    vg_rect(x + 22, y + 20, bw, 3, 0x2A2436);
    vg_rect(len > 0 ? mid : mid + len, y + 20, len > 0 ? len : -len, 3, vg_mix(0x100E16, TCOL[UI.track], 0.5f));
    int now = (int)(amt * v * (float)bw * 0.5f); vg_circle((float)(mid + now), (float)y + 21.5f, 4, C_INK);
  }
}
/* MACROS: the four, each with what it moves (the matrix links whose source it is) */
static void pic_macros(const track_t *tr)
{
  pic_frame(0);
  static const char *const MN[4] = { "TONE", "DIRT", "MOTION", "SPACE" };
  for (int m = 0; m < 4; m++) {
    float v = tr->p[SL_MAC0 + m], cx = PX0 + 56 + (float)m * 113, cy = PY0 + 52, r = 30;
    for (int i = 0; i < 30; i++) { float a0 = 0.375f + (float)i / 30.0f * 0.75f, a1 = 0.375f + (float)(i + 1) / 30.0f * 0.75f, on = (float)i / 30.0f < v;
      vg_line(cx + vd_sin(a0) * r, cy - vd_sin(a0 + 0.25f) * r, cx + vd_sin(a1) * r, cy - vd_sin(a1 + 0.25f) * r, on ? 4 : 2, on ? TCOL[UI.track] : 0x2A2436); }
    vg_text(MN[m], (int)cx, (int)cy - 6, VG_SMALL, C_INK, 1);
    int row = 0;
    for (int k = 0; k < 8 && row < 3; k++) { int src = choice(tr->p[SL_MSRC0 + k], NMSRC), dst = choice(tr->p[SL_MDST0 + k], NMDST);
      if (src != 7 + m || !dst) continue; vg_text(mdst_label(dst), (int)cx, PY0 + 92 + row * 16, VG_SMALL, TCOL[UI.track], 1); row++; }
    if (!row) vg_text(mac_target(tr, m), (int)cx, PY0 + 92, VG_SMALL, 0x6A6480, 1);
  }
  vg_text("THE MATRIX SENDS A MACRO ANYWHERE; UNSENT, IT MOVES WHAT IS GREY", PX0 + PW / 2, PY0 + PH - 16, VG_SMALL, C_DIM, 1);
}
/* drums on ENV and MOD: all eight sounds as bars, the four on the knobs lit, a hit flashes */
static void pic_drumbars(const track_t *tr)
{
  pic_frame(0);
  int b = UI.bank[UI.page] & 3, k = UI.page == PG_ENV ? (b < 2 ? DK_DECAY : DK_LEVEL) : (b < 2 ? DK_TUNE : DK_PAN), bip = k == DK_TUNE || k == DK_PAN;
  for (int r = 0; r < NROW; r++) {
    int x = PX0 + 10 + r * 55, lit = r / 4 == (b & 1); float v = tr->p[r * DSLOTS + k], h = (float)(PH - 50);
    uint32_t c = lit ? TCOL[UI.track] : vg_mix(0x100E16, TCOL[UI.track], 0.3f);
    float fl = SIG.row[UI.track][r]; c = vg_mix(c, 0xFFFFFF, fl * 0.55f);
    if (bip) { int mid = PY0 + 22 + (int)(h / 2), l = (int)((v - 0.5f) * h); vg_rect(x, l > 0 ? mid - l : mid, 44, l > 0 ? l : -l, c); vg_rect(x, mid, 44, 1, 0x4A4458); }
    else { int hh = (int)(v * h); vg_rect(x, PY0 + 22 + (int)h - hh, 44, hh, c); }
    vg_text(DTYPE_NAMES[drum_type(UI.track, r)], x + 22, PY0 + PH - 22, VG_SMALL, lit ? C_INK : C_DIM, 1);
  }
}
/* VOICE banks: the voices as they sound, on a keyboard two octaves around the last note: each one a bar at its pitch
   right now (a GLIDE slides it there, VELOCITY sets its height, the bar fades as it releases); MONO and LEGATO show one */
static void pic_voices(const track_t *tr)
{
  int t = UI.track, n = 0; uint32_t col = TCOL[t];
  pic_frame("VOICES NOW");
  float lo = 1e9f, hi = -1e9f; for (int k = 0; k < 8; k++) if (VVOX[t][k][0] >= 0) { if (VVOX[t][k][0] < lo) lo = VVOX[t][k][0]; if (VVOX[t][k][0] > hi) hi = VVOX[t][k][0]; }
  static float c0 = 48; if (lo < 1e8f) { float want = (lo + hi) * 0.5f - 12.0f; c0 += (want - c0) * 0.1f; }
  int kx = PX0 + 10, kw = PW - 20, ky = PY0 + PH - 22; float sw = (float)kw / 24.0f;
  for (int i = 0; i < 25; i++) { int nt = (int)(c0 + 0.5f) + i, blk = (0x54A >> (nt % 12)) & 1; float x = (float)kx + (float)i * sw;
    vg_rect((int)x, ky, (int)sw - 1, 16, blk ? 0x1A1722 : 0x3A3448); if (nt % 12 == 0) { char b[8], nb[8]; scpy(b, "C"); scat(b, vg_itoa(nt / 12 - 1, nb)); vg_text(b, (int)x + 2, ky + 1, VG_SMALL, C_BG, 0); } }
  for (int k = 0; k < 8; k++) { float pch = VVOX[t][k][0]; if (pch < 0) continue; n++;
    float x = (float)kx + (pch - (float)(int)(c0 + 0.5f)) * sw, a = clampf(VVOX[t][k][1], 0, 1), h = 8 + a * (float)(PH - 58);
    if (x < kx - 4 || x > kx + kw) continue;
    vg_rect((int)x, (int)((float)ky - 2 - h), (int)sw - 1, (int)h, vg_mix(0x1A1722, col, 0.3f + 0.7f * a));
    if (VVOX[t][k][2] > 0.5f) vg_rect((int)x, ky, (int)sw - 1, 16, col); }
  char b[40], nb[8]; scpy(b, vg_itoa(n, nb)); scat(b, n == 1 ? " VOICE SOUNDS" : " VOICES SOUND");
  if (n) { int ln = (int)(lo + 0.5f); scat(b, ", LOWEST "); scat(b, KEY_NAMES[((ln % 12) + 12) % 12]); scat(b, vg_itoa(ln / 12 - 1, nb)); }
  vg_text(b, PX0 + PW - 8, PY0 + 4, VG_SMALL, n ? col : C_DIM, 2);
}
static void draw_pictures(void)
{
  const track_t *tr = &SONG.trk[UI.track];
  if (tr->engine == E_DRUM && (UI.page == PG_ENV || UI.page == PG_MOD)) { pic_drumbars(tr); return; }
  if (tr->engine == E_DRUM || tr->engine == E_OBJ) return;
  const bank *b = cur_bank(0); const char *n = b->name;
  #define IS(s) (streq_(n, s))
  if (UI.page == PG_ENV) { if (IS("AMP ENV") || IS("ENV 2") || IS("RESPONSE")) pic_env(tr); return; }
  if (UI.page == PG_MOD) { if (IS("LFO 1") || IS("LFO 2")) pic_lfo(tr); else if (IS("MATRIX")) pic_matrix(tr); else if (IS("MACROS")) pic_macros(tr); return; }
  if (UI.page != PG_SOUND) return;
  if (IS("FILTER")) { pic_filter(tr); return; }
  /* every instrument: the picture of how it makes its sound on top, and the sound itself under it: the wave as it
     comes out and its spectrum with the filter as it is now. Turn a knob and both move */
  PH = 104;
  if (IS("VOICE") || (IS("PLAY") && tr->engine != E_CHOP)) pic_voices(tr);
  else if (tr->engine == E_FM4) pic_fm(tr);
  else if (tr->engine == E_VOICE) pic_voice(tr);
  else if (tr->engine == E_PLUCK) pic_pluck(tr);
  else if (tr->engine == E_GRAIN) pic_grain(tr);
  else if (tr->engine == E_CANVAS) pic_canvas(tr);
  else if (tr->engine == E_COMPASS) pic_compass(tr);
  else if (tr->engine >= E_KEYS) pic_xeng2(tr, tr->engine);
  else if (tr->engine >= E_SWARM) pic_xeng(tr, tr->engine);
  else if (tr->engine == E_BASS || tr->engine == E_SAW7 || tr->engine == E_PAD) pic_shape(tr, 1);
  else pic_wave(tr, IS("UNISON") || IS("ENSEMBLE"));
  PH = 150;
  { int t = UI.track, on = SIG.env[t] > 0.003f, ty = choice(tr->p[SL_FTYPE], NFTYPE);
    vg_rect(PX0, PY0 + PH - 46, PW, 46, C_BG);
    pic_scope(t, PX0, PY0 + PH - 44, 200, 44, "THE WAVE NOW");
    pic_spectrum(t, PX0 + 204, PY0 + PH - 44, PW - 204, 44, 1, on ? VFTYPE[t] : ty, on ? VFCUT[t] : 20.0f * vd_exp2(tr->p[SL_CUT] * 10.0f), on ? VFRES[t] : tr->p[SL_RES]); }
  #undef IS
}

static void draw_sound(void)
{
  track_t *tr = &SONG.trk[UI.track];
  { vg_round(300, 69, 174, 22, 6, 0x1E1A28); vg_frame(300, 69, 174, 22, 1, TCOL[UI.track]);   /* the instrument: tap to change it */
    char b[32]; scpy(b, ENGINE_NAMES[tr->engine]); scat(b, "  > CHANGE"); vg_text(b, 387, 73, VG_SMALL, C_INK, 1); }
  if (tr->engine != E_DRUM && PRE_AT[UI.track] >= 0 && PRE_ENG[UI.track] == (int)tr->engine) {   /* which preset DATA is on */
    char b[48], n[6]; scpy(b, vg_itoa(PRE_AT[UI.track] + 1, n)); scat(b, "/"); scat(b, vg_itoa(preset_count((int)tr->engine), n)); scat(b, "  ");
    scat(b, preset_name((int)tr->engine, PRE_AT[UI.track])); vg_text(b, 8, 73, VG_SMALL, TCOL[UI.track], 0); }
  if (tr->engine == E_DRUM) {
    vg_text(DTYPE_NAMES[drum_type(UI.track, UI.row)], 6, 72, VG_BOLD, TCOL[UI.track], 0);
    for (int r = 0; r < NROW; r++) {
      int x = 4 + (r % 4) * 119, y = 95 + (r / 4) * 77;
      int sel = r == UI.row;
      float fl = SIG.row[UI.track][r];       /* a sound flashes as it plays, its curve lights */
      vg_round(x, y, 113, 72, 8, vg_mix(sel ? 0x2A2238 : 0x17141F, TCOL[UI.track], fl * 0.45f));
      if (sel) vg_frame(x, y, 113, 72, 2, TCOL[UI.track]);
      int t = drum_type(UI.track, r);
      vg_text(DTYPE_NAMES[t], x + 8, y + 8, VG_BOLD, C_INK, 0);
      vg_text(DMODEL_NAMES[t][choice(tr->p[r * DSLOTS + DK_MODEL], 3)], x + 8, y + 28, VG_SMALL, C_DIM, 0);
      float lv = tr->p[r * DSLOTS + DK_LEVEL], dc = tr->p[r * DSLOTS + DK_DECAY];
      /* the sound's envelope as a shape */
      float px = (float)x + 8, py = (float)y + 66;
      for (int k = 1; k <= 24; k++) { float xx = (float)k / 24.0f; float yv = lv * vd_exp2(-xx * (1.5f + (1 - dc) * 8.0f)); float nx = (float)x + 8 + xx * 94, ny = (float)y + 66 - yv * 26;
        vg_line(px, py, nx, ny, 2 + fl * 2, vg_mix(TCOL[UI.track], 0xFFFFFF, fl * 0.6f)); px = nx; py = ny; }
      char n[4]; vg_text(vg_itoa(r + 1, n), x + 105, y + 8, VG_SMALL, 0x4A4458, 2);
    }
    return;
  }
  if (tr->engine == E_OBJ) {                              /* the box and what bounces in it */
    int bx = 60, by = 96, bw = 360, bh = 150, t = UI.track, mat = choice(tr->p[O_MAT], NMAT); uint32_t col = TCOL[t];
    vg_rect_a(bx - 46, by, bw + 92, bh, 0x100E16, 0.75f); vg_frame(bx, by, bw, bh, 2, 0x3A3448);
    float tl = (tr->p[O_TILT] - 0.5f) * 30.0f;
    vg_line((float)bx, (float)(by + bh) + tl, (float)(bx + bw), (float)(by + bh) - tl, 3, col);
    /* where they drop from (HEIGHT), how hard they fall (GRAVITY) */
    float hy = (float)(by + bh) - (0.25f + (0.2f + tr->p[O_HEIGHT] * 0.8f) * 0.75f) * (float)bh;
    for (int x = bx + 6; x < bx + bw - 6; x += 12) vg_line((float)x, hy, (float)x + 5, hy, 1, 0x4A4458);
    float ga = 10 + tr->p[O_GRAVITY] * 28; vg_line((float)(bx + bw + 14), (float)by + 20, (float)(bx + bw + 14), (float)by + 20 + ga, 2, C_DIM);
    vg_line((float)(bx + bw + 14), (float)by + 20 + ga, (float)(bx + bw + 9), (float)by + 14 + ga, 2, C_DIM); vg_line((float)(bx + bw + 14), (float)by + 20 + ga, (float)(bx + bw + 19), (float)by + 14 + ga, 2, C_DIM);
    static float TX[NT][16][6], TY[NT][16][6]; static uint32_t tf;
    int step = (UI.frame != tf); tf = UI.frame;
    float rad = 5.0f + (1.0f - tr->p[O_SIZE]) * 9.0f;                       /* SIZE up: higher and smaller */
    for (int i = 0; i < 16; i++) {
      float hit = OVIS[t][i][2]; if (hit < 0) continue;
      float x = (float)bx + OVIS[t][i][0] * (float)bw, y = (float)(by + bh) - OVIS[t][i][1] * (float)bh;
      if (step) { for (int j = 5; j > 0; j--) { TX[t][i][j] = TX[t][i][j - 1]; TY[t][i][j] = TY[t][i][j - 1]; } TX[t][i][0] = x; TY[t][i][0] = y; }
      for (int j = 1; j < 6; j++) if (TX[t][i][j] > 0) vg_circle(TX[t][i][j], TY[t][i][j], rad * (1.0f - (float)j * 0.14f), vg_mix(0x100E16, col, 0.28f - (float)j * 0.04f));
      if (hit > 0.05f) for (int k = 0; k < 3; k++) { float rr = rad + (1.0f - hit) * (18.0f + (float)k * 10.0f);    /* the ring of a hit */
        for (int q = 0; q < 20; q++) { float a0 = (float)q / 20.0f, a1 = (float)(q + 1) / 20.0f;
          vg_line(x + vd_sin(a0) * rr, y + vd_sin(a0 + 0.25f) * rr, x + vd_sin(a1) * rr, y + vd_sin(a1 + 0.25f) * rr, 1, vg_mix(0x100E16, col, hit * (0.9f - (float)k * 0.25f))); } }
      uint32_t f = vg_mix(0x2A2238, col, 0.35f + hit * 0.65f);
      switch (mat) {                                    /* each material its own body */
      case 0: vg_circle(x, y, rad, f); vg_circle(x, y, rad - 3, 0x100E16); vg_circle(x - rad * 0.35f, y - rad * 0.35f, 2, C_INK); break;          /* glass */
      case 1: vg_rect((int)(x - rad), (int)(y - rad), (int)(rad * 2), (int)(rad * 2), f); vg_rect((int)(x - rad), (int)(y - rad), (int)(rad * 2), 2, C_INK); break; /* metal */
      case 2: vg_round((int)(x - rad * 1.4f), (int)(y - rad * 0.8f), (int)(rad * 2.8f), (int)(rad * 1.6f), 3, vg_mix(f, 0x8A5A2A, 0.35f)); break;            /* wood */
      case 3: vg_circle(x, y, rad, vg_mix(f, 0xE0C8A0, 0.3f)); vg_circle(x, y, rad * 0.6f, f); break;                                                       /* skin */
      case 4: for (int q = 0; q < 7; q++) { float a0 = (float)q / 7.0f + (float)i * 0.1f, a1 = (float)(q + 1) / 7.0f + (float)i * 0.1f; float r0 = rad * (0.8f + 0.3f * (float)((i + q) % 3) / 2.0f);
          vg_line(x + vd_sin(a0) * r0, y + vd_sin(a0 + 0.25f) * r0, x + vd_sin(a1) * r0, y + vd_sin(a1 + 0.25f) * r0, 3, f); } break;                   /* stone */
      case 5: vg_line(x, y - rad, x - rad, y + rad * 0.8f, 3, f); vg_line(x, y - rad, x + rad, y + rad * 0.8f, 3, f); vg_line(x - rad - 2, y + rad * 0.8f, x + rad + 2, y + rad * 0.8f, 3, f); break; /* bell */
      case 6: vg_rect((int)(x - 3), (int)(y - rad * 1.6f), 6, (int)(rad * 3.2f), f); break;                                                               /* chime */
      default: vg_circle(x, y, rad, f); vg_circle(x, y, 2, C_INK); break;                                                                                 /* plastic */
      }
    }
    vg_text(MAT_NAMES[mat], bx + 8, by + 6, VG_BOLD, C_DIM, 0);
    return;
  }
  if (UI.resampling && (int)VZ.resampled + 1 > UI.resampling) { UI.resampling = 0; ui_toast("RESAMPLED"); }
  draw_pictures();
}

static void draw_seq(void)
{
  clip_t *cl = cur_clip();
  if (UI.step_page >= seq_pages()) { UI.step_page = 0; UI.cursor &= 15; }
  char n[8], b[64];
  int drum = is_drum(), len = R_LEN(cl->row[UI.row]);
  for (int i = 0; i < NROW; i++) {
    int r = drum ? i : NROW - 1 - i, y = SQ_Y + i * SQ_H, sel = r == UI.row;
    row_t *rw = &cl->row[r];
    int rl = R_LEN(*rw), pos = VZ.cur_clip[UI.track] == UI.sel_clip ? VZ.row_pos[UI.track][r] : -1, hit = VZ.row_hits[UI.track][r];
    float fl = SIG.row[UI.track][r & 7]; (void)hit;
    vg_round(2, y + 1, SQ_X - 5, SQ_H - 3, 4, sel ? TCOL[UI.track] : vg_mix(0x17141F, TCOL[UI.track], fl * 0.7f));
    if (drum) { int ty = drum_type(UI.track, r), k = 1; for (int q = 0; q < r; q++) if (drum_type(UI.track, q) == ty) k++;
      scpy(b, DTYPE_NAMES[ty]); if (k > 1) { scat(b, " "); scat(b, vg_itoa(k, n)); } vg_text(b, 6, y + 4, VG_SMALL, sel ? C_BG : C_INK, 0); }
    else { int nt = R_NOTE(*rw); scpy(b, KEY_NAMES[nt % 12]); scat(b, vg_itoa(nt / 12 - 1, n)); vg_text(b, 6, y + 4, VG_SMALL, sel ? C_BG : C_INK, 0); }
    for (int k = 0; k < 16; k++) {
      int stp = UI.step_page * 16 + k, x = SQ_X + k * SQ_W;
      step_t *sp = &cl->st[r][stp];
      uint32_t col = stp >= rl ? 0x0C0A10 : ((k & 3) == 0 ? 0x231F2D : 0x1A1722);
      if (S_VEL(*sp) && stp < rl) {
        float v = (float)S_VEL(*sp) / 127.0f;
        col = vg_mix(0x403848, TCOL[UI.track], 0.35f + 0.65f * v);
        if (S_COND(*sp) || S_CHANCE(*sp) < 100) col = vg_mix(col, C_CYAN, 0.4f);
        { int sl[NLK]; float lv_[NLK]; int nl = step_locks(UI.track, LOCK_REF(UI.sel_clip, r, stp), sl, lv_); if (nl) col = vg_mix(col, C_AMBER, 0.3f + 0.1f * (float)nl); }
      }
      if (stp == pos) col = vg_mix(col, 0xFFFFFF, S_VEL(*sp) ? 0.35f + 0.6f * fl : 0.3f);
      vg_round(x + 1, y + 1, SQ_W - 3, SQ_H - 3, 3, col);
      if (S_VEL(*sp) && S_LEN(*sp) > 16) { int ext = (S_LEN(*sp) - 16) * SQ_W / 16; vg_rect(x + SQ_W - 3, y + 8, ext < 480 ? ext : 480, 3, TCOL[UI.track]); }
      if (S_VEL(*sp) && S_REP(*sp) > 1) for (int q = 0; q < S_REP(*sp) && q < 6; q++) vg_rect(x + 3 + q * 3, y + 3, 2, 3, C_BG);
      if (sel && stp == UI.cursor) vg_frame(x, y, SQ_W - 1, SQ_H - 1, 2, C_INK);
    }
  }
  /* what you edit, in words: the sound, its length, its rate, the page of steps */
  const char *nm = drum ? DTYPE_NAMES[drum_type(UI.track, UI.row)] : "NOTE ROW";
  int np = seq_pages();
  scpy(b, nm); scat(b, "  "); scat(b, vg_itoa(len, n)); scat(b, " STEPS  "); scat(b, RATE_NAMES[R_RATE(cl->row[UI.row]) % RT_COUNT]);
  scat(b, "  "); scat(b, scene_name(UI.sel_clip));
  if (UI.layout) scat(b, UI.layout == 1 ? "  PADS: ROWS" : "  PADS: SLICES");
  vg_text(b, 4, 235, VG_SMALL, C_DIM, 0);
  for (int i = 0; i < np; i++) { int x = 470 - (np - 1 - i) * 24 - 20; vg_round(x, 234, 20, 11, 3, i == UI.step_page ? C_INK : 0x2A2436);
    vg_text(vg_itoa(i + 1, n), x + 10, 234, VG_SMALL, i == UI.step_page ? C_BG : C_DIM, 1); }
}

static void draw_mix(void)
{
  for (int t = 0; t < NT; t++) {
    int x = 10 + t * 58, y = 80;
    track_t *tr = &SONG.trk[t];
    vg_round(x, y, 52, 166, 6, t == UI.track ? 0x2A2238 : 0x17141F);
    float lv = tr->level, env = clampf(VZ.env[t] * 1.5f, 0, 1);
    vg_rect(x + 8, y + 30, 10, 110, 0x0E0C12); vg_rect(x + 8, y + 30 + (int)(110 * (1 - env)), 10, (int)(110 * env), TCOL[t]);
    vg_rect(x + 26, y + 30, 18, 110, 0x0E0C12); vg_rect(x + 26, y + 30 + (int)(110 * (1 - lv)), 18, 4, C_INK);
    { static float pk[NT]; pk[t] = env > pk[t] ? env : pk[t] * 0.985f; vg_rect(x + 6, y + 30 + (int)(110 * (1 - pk[t])), 14, 2, C_INK); }
    if (SIG.hit[t] > 0.05f) vg_round(x + 12, y + 2, 28, 22, 5, vg_mix(t == UI.track ? 0x2A2238 : 0x17141F, TCOL[t], SIG.hit[t] * 0.6f));
    char n[4]; vg_text(vg_itoa(t + 1, n), x + 26, y + 6, VG_BOLD, TCOL[t], 1);
    if (tr->mute) vg_text("M", x + 13, y + 146, VG_BOLD, C_AMBER, 1);
    if (tr->solo) vg_text("S", x + 39, y + 146, VG_BOLD, C_LIME, 1);
  }
}

static void draw_fx(void)
{
  track_t *tr = &SONG.trk[UI.track];
  for (int k = 0; k < NFX; k++) {
    int x = 10 + k * 156, y = 80, sel = UI.bank[PG_FX] == k;
    vg_round(x, y, 148, 70, 8, sel ? 0x2A2238 : 0x17141F);
    if (sel) vg_frame(x, y, 148, 70, 2, TCOL[UI.track]);
    char n[4]; vg_text(vg_itoa(k + 1, n), x + 10, y + 8, VG_SMALL, C_DIM, 0);
    vg_text(tr->fx[k].type ? FX_NAMES[tr->fx[k].type] : "EMPTY", x + 74, y + 22, VG_BOLD, tr->fx[k].type ? C_INK : C_DIM, 1);
    if (tr->fx[k].type) {                       /* the track's sound as it leaves the effects, live */
      float lx = 0, ly = 0, cy = (float)y + 54; uint32_t st = VZ.ring_w - 64u - 1200u;
      for (int i = 0; i <= 128; i += 2) { float v = clampf(TRING[UI.track][(st + (uint32_t)(i * 9)) & (TRN - 1)] * 3.0f, -1, 1), px = (float)(x + 10 + i), py = cy - v * 10.0f;
        if (i) vg_line(lx, ly, px, py, 1, vg_mix(0x17141F, TCOL[UI.track], 0.3f + 0.7f * SIG.env[UI.track])); lx = px; ly = py; } }
  }
  static const char *const TN[16] = { "FREEZE", "FRZ ALL", "DIVE", "STUTTER", "ALT", "UP", "TALK", "DOWN", "GATE 1", "GATE 2", "GATE 3", "GATE 4", "LOW P", "HIGH P", "REVERSE", "TAPE" };
  for (int i = 0; i < 16; i++) {
    int x = 10 + (i % 8) * 58, y = 162 + (i / 8) * 42, on = (REQ.trick >> i) & 1, clip = VZ.playing && (SEQ_TRICK >> i & 1);
    vg_round(x, y, 54, 36, 6, on ? vg_mix(C_MAG, 0xFFFFFF, SIG.kick * 0.35f) : clip ? vg_mix(0x0E3A44, C_CYAN, SIG.kick * 0.3f) : 0x17141F);     /* the clip plays it: cyan; both pulse with the kick */
    if (clip && !on) vg_frame(x, y, 54, 36, 1, C_CYAN);
    vg_text(i >= TR_GATE1 && i < TR_GATE1 + 4 ? gate_name(i - TR_GATE1) : TN[i], x + 27, y + 12, VG_SMALL, on ? C_BG : clip ? C_CYAN : C_DIM, 1);
  }
}

static void draw_clips(void)
{
  vg_rect_a(0, 40, 480, 220, C_BG, 0.85f);
  for (int c = 0; c < NCLIP; c++)                  /* the scenes by name, the one playing lit */
    vg_text(scene_name(c), 6, 50 + c * 26, VG_SMALL, c == VZ.scene ? C_INK : c == UI.sel_clip ? C_AMBER : C_DIM, 0);
  for (int t = 0; t < NT; t++) for (int c = 0; c < NCLIP; c++) {
    int x = 72 + t * 51, y = 46 + c * 26;
    const clip_t *cl = &SONG.clip[t][c];
    int playing = VZ.cur_clip[t] == c;
    uint32_t col = cl->used ? vg_mix(0x1E1A28, TCOL[t], playing ? 1.0f : 0.45f) : 0x14121A;
    vg_round(x, y, 47, 22, 4, col);
    if (playing && cl->used) vg_tri(x + 6, y + 5, x + 6, y + 17, x + 16, y + 11, C_BG);
    if (t == UI.track && c == UI.sel_clip) vg_frame(x - 1, y - 1, 49, 24, 2, C_INK);
  }
}

static void draw_mind(void)
{
  vg_rect(0, 36, 480, 226, C_BG);
  char b[24], n2[8];
  vg_text("MIND", 10, 46, VG_BOLD, MIND_ON ? C_LIME : C_DIM, 0);
  vg_text(MIND_ON ? "ON" : "OFF  (F1)", 62, 47, VG_SMALL, MIND_ON ? C_LIME : C_DIM, 0);
  { int st = mind_style_now(); scpy(b, st >= 0 ? MSTYLE_NAMES[st] : "OWN CHORDS"); vg_text(b, 240, 46, VG_BOLD, C_AMBER, 1); }
  scpy(b, MLEN_NAMES[MIND_LEN]); scat(b, " EACH"); vg_text(b, 470, 47, VG_SMALL, C_DIM, 2);
  int n = MIND_N, now = MIND_ON ? MIND_NOW : -1;
  for (int i = 0; i < 8; i++) {
    int x = 8 + (i % 4) * 117, y = 70 + (i / 4) * 76;
    if (i >= n) { vg_round(x, y, 110, 68, 8, 0x100E16); continue; }
    int play = i == now, live = i == MIND_LIVE;
    vg_round(x, y, 110, 68, 8, play ? vg_mix(0x1E1A28, C_MAG, 0.55f + 0.45f * (float)(VZ.beat16 % 4 == 0)) : 0x1E1A28);
    if (i == UI.mind_sel) vg_frame(x, y, 110, 68, 2, C_INK);
    if (live) vg_frame(x - 2, y - 2, 114, 72, 2, C_LIME);
    mind_roman(i, b); vg_text(b, x + 55, y + 8, VG_BIG, play ? C_INK : C_AMBER, 1);
    mind_chord_name(i, b); vg_text(b, x + 55, y + 46, VG_SMALL, C_INK, 1);
  }
  for (int t = 0; t < NT; t++) {
    int x = 8 + t * 58, y = 226, f = TRK_FOLLOW(t), can = SONG.trk[t].engine != E_DRUM && SONG.trk[t].engine != E_OBJ;
    vg_round(x, y, 54, 28, 5, can && f ? vg_mix(0x1E1A28, TCOL[t], 0.75f) : 0x15131D);
    if (t == UI.track) vg_frame(x - 1, y - 1, 56, 30, 2, C_INK);
    scpy(b, vg_itoa(t + 1, n2)); scat(b, " "); scat(b, can ? MF_NAMES[f] : "-");
    vg_text(b, x + 27, y + 7, VG_SMALL, can && f ? C_BG : C_DIM, 1);
  }
}

/* LAB: the frames stacked in depth, the one the oscillator plays lit, the sources, the harmonics of that frame */
static void draw_lab(void)
{
  vg_rect(0, 36, 480, 226, C_BG);
  track_t *tr = &SONG.trk[UI.track];
  int tab = T_LAB + UI.lab_u, ta = choice(tr->p[SL_A_TAB], NTAB), tb = choice(tr->p[SL_B_TAB], NTAB);
  float pos = ta == tab ? tr->p[SL_A_POS] : tb == tab ? tr->p[SL_B_POS] : 0.0f;
  int lit = (int)(pos * (float)(NF - 1) + 0.5f);
  char b[40];
  scpy(b, TABLE_NAMES[tab]); vg_text(b, 10, 44, VG_BOLD, C_LIME, 0);
  scpy(b, TABLE_NAMES[(int)(lab_get(UI.lab_u, LP_SRCA) * (T_LAB - 1) + 0.5f)]); scat(b, "  +  ");
  scat(b, TABLE_NAMES[(int)(lab_get(UI.lab_u, LP_SRCB) * (T_LAB - 1) + 0.5f)]);
  vg_text(b, 240, 45, VG_SMALL, C_INK, 1);
  scpy(b, LMODE_NAMES[(int)(lab_get(UI.lab_u, LP_MODE) * (NLMODE - 1) + 0.5f)]); vg_text(b, 470, 45, VG_SMALL, C_AMBER, 2);
  if (ta == tab || tb == tab) vg_text(ta == tab ? "ON OSC A" : "ON OSC B", 470, 60, VG_SMALL, TCOL[UI.track], 2);
  /* the frames, back to front, each one a step up and to the right */
  for (int f = NF - 1; f >= 0; f--) {
    float ox = 30.0f + (float)f * 14.0f, oy = 196.0f - (float)f * 13.0f, lx = 0, ly = 0;
    uint32_t col = f == lit ? TCOL[UI.track] : vg_mix(0x100E16, C_CYAN, 0.25f + 0.5f * (float)(NF - f) / (float)NF);
    for (int i = 0; i <= 64; i++) { float v = WT[tab][f][0][(i * TL / 64) & (TL - 1)]; float x = ox + (float)i * 4.0f, y = oy - v * 26.0f;
      if (i) vg_line(lx, ly, x, y, f == lit ? 3 : 1, col); lx = x; ly = y; }
  }
  /* the harmonics of the lit frame */
  static float re[TL], im[TL];
  for (int i = 0; i < TL; i++) { re[i] = WT[tab][lit][0][i]; im[i] = 0; }
  fft(re, im, TL, 0);
  float mx = 1e-6f, m[48];
  for (int k = 1; k <= 48; k++) { m[k - 1] = vd_sqrt(re[k] * re[k] + im[k] * im[k]); if (m[k - 1] > mx) mx = m[k - 1]; }
  for (int k = 0; k < 48; k++) { float h = vd_sqrt(m[k] / mx) * 58.0f; vg_rect(330 + k * 3, 250 - (int)h, 2, (int)h + 1, k == 0 ? C_LIME : vg_mix(0x100E16, C_AMBER, 0.8f)); }
  vg_text("HARMONICS", 474, 176, VG_SMALL, C_DIM, 2);
}

/* the start screen */
#include "logo_lines.h"
static void logo_draw(float x0, float y0, float k)       /* the logo card, neon: a wide dim pass for the glow, then the line */
{
  vg_round((int)x0, (int)y0, (int)(340 * k), (int)(422 * k), (int)(14 * k), 0x140C2A);
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < (int)(sizeof LOGO_LN / sizeof LOGO_LN[0]); i++) {
      const logo_line *L = &LOGO_LN[i]; const float *p = LOGO_PT + 2 * L->at;
      float w = pass ? L->w * k : L->w * k * 3.2f + 1.0f; uint32_t c = pass ? L->col : vg_mix(0x140C2A, L->col, 0.28f);
      if (!pass && w > 7) w = 7;
      int n = L->n + (L->closed ? 1 : 0);
      for (int j = 1; j < n; j++) { const float *a = p + 2 * (j - 1), *b = p + 2 * (j % L->n);
        line_fast(x0 + a[0] * k, y0 + a[1] * k, x0 + b[0] * k, y0 + b[1] * k, w, c); }
    }
  { int n = (int)(sizeof LOGO_MOON / sizeof LOGO_MOON[0]) / 2, no = LOGO_MOON_OUTER, ni = n - no;   /* the moon: a strip between its two edges */
    #define MP(i) x0 + LOGO_MOON[2 * (i)] * k, y0 + LOGO_MOON[2 * (i) + 1] * k
    for (int j = 0; j + 1 < no; j++) {
      int a = n - 1 - (j * (ni - 1)) / (no - 1), b = n - 1 - ((j + 1) * (ni - 1)) / (no - 1);
      vg_tri(MP(j), MP(j + 1), MP(a), 0xC4FA60); if (a != b) vg_tri(MP(j + 1), MP(b), MP(a), 0xC4FA60); }
    for (int j = 0; j < n; j++) line_fast(MP(j), MP((j + 1) % n), 1.6f, 0xC4FA60);
    for (int j = 0; j + 1 < no; j++) line_fast(MP(j), MP(n - 1 - (j * (ni - 1)) / (no - 1)), 1.6f, 0xC4FA60);   /* (fills the seams) */
    #undef MP
  }
  for (int j = 0; j < (int)(sizeof LOGO_DOTC / sizeof LOGO_DOTC[0]); j++)
    vg_circle(x0 + LOGO_DOT[3 * j] * k, y0 + LOGO_DOT[3 * j + 1] * k, LOGO_DOT[3 * j + 2] * k + 0.5f, LOGO_DOTC[j]);
  vg_text("XI", (int)(x0 + 170 * k), (int)(y0 + 24 * k), VG_SMALL, 0xFF2E8C, 1);
  vg_text("MANTRIS", (int)(x0 + 170 * k), (int)(y0 + 322 * k), VG_BIG, 0xC4FA60, 1);
  vg_text("GROOVEBOX FOR VIBE", (int)(x0 + 170 * k), (int)(y0 + 372 * k), VG_SMALL, 0x50F0E6, 1);
}
static void draw_start(void)
{
  vg_clear(C_BG);
  for (int i = 0; i < 40; i++) { uint32_t h = (uint32_t)i * 2654435761u; int x = (int)(h % 480), y = (int)(h / 480 % 320);   /* a few stars */
    float tw = 0.4f + 0.6f * vd_sin(SIG.mt * 1.2f + (float)i * 0.26f) * (0.3f + SIG.band[i % 32] * 2.0f); vg_rect(x, y, 2, 2, vg_mix(C_BG, 0xB0A0E0, clampf(0.25f + 0.35f * tw, 0, 1))); }
  if (UI.start != 2) logo_draw(4, 22, 0.58f);
  if (UI.start == 2) {
    static const char *const HOW[][2] = {
      { "K1-K6", "pages: SOUND ENV MOD MIX FX SEQ" }, { "F1-F6", "banks of four knobs on the page" },
      { "KNOBS 1-4", "the four values at the bottom" }, { "DATA", "the main thing on the page" },
      { "KEYS, PADS", "play the track, write steps on SEQ" }, { "ENC A / B", "track / row or sound" },
      { "PLAY STOP REC", "SHIFT: fill, drop, build" }, { "MENU", "clips and scenes, again: MIND" },
      { "HOME", "what every control does here" }, { "RETURN", "undo here, again: back. SHIFT: clear auto" },
      { "ENTER", "save the song, SHIFT: load it" }, { "MIX: SHIFT + F6", "back to this screen" } };
    vg_text("HOW TO PLAY", 240, 10, VG_MED, C_LIME, 1);
    for (int i = 0; i < 12; i++) { vg_text(HOW[i][0], 30, 40 + i * 22, VG_SMALL, C_AMBER, 0); vg_text(HOW[i][1], 170, 40 + i * 22, VG_SMALL, C_INK, 0); }
    vg_text("ANY BUTTON: BACK", 240, 304, VG_SMALL, C_DIM, 1);
    return;
  }
  for (int i = 0; i < NSTART; i++) {
    int y = 62 + i * 22, sel = i == UI.start_sel, ok = start_ok(i);
    char b[32];
    if (i == 0) scpy(b, "CONTINUE"); else if (i == 1) scpy(b, "NEW SONG"); else if (i == NSTART - 1) scpy(b, "HOW TO PLAY");
    else { scpy(b, "DEMO  "); scat(b, DEMO_NAMES[i - 2]); }
    if (sel) vg_round(206, y - 2, 266, 21, 6, i >= 2 && i < NSTART - 1 ? 0x3A1030 : 0x1E3A10);
    vg_text(b, 218, y + 2, VG_MED, !ok ? 0x3A3644 : sel ? C_INK : (i >= 2 && i < NSTART - 1 ? 0xC090B0 : C_DIM), 0);
  }
  vg_text("DATA: PICK   PUSH: GO", 339, 30, VG_SMALL, C_DIM, 1);
  if (UI.tick < UI.toast_until) vg_text(UI.toast, 104, 296, VG_SMALL, C_LIME, 1);
}
/* ---- the gate editor: FX F6. Four gates, each a bar of 32 steps, drawn by finger ----------------------------------- */
static int GED = 0;
#define GE_Y 98
#define GE_H 132
static int gate_on_track(int t, int g) { for (int k = 0; k < NFX; k++) if (SONG.trk[t].fx[k].type == FX_GATE && (int)(SONG.trk[t].fx[k].p[0] * (NGATE - 1) + 0.5f) == g) return k + 1; return 0; }
static void gate_put(void)                   /* the curve onto this track: a GATE insert in its first free slot, or off again */
{
  int g = SONG.gate_sel[GED] & (NGATE - 1), k = gate_on_track(UI.track, g);
  track_t *tr = &SONG.trk[UI.track];
  if (k) { tr->fx[k - 1].type = 0; ui_toast("GATE OFF THIS TRACK"); UI.dirty = 1; return; }
  for (k = 0; k < NFX; k++) if (!tr->fx[k].type) break;
  if (k == NFX) { ui_toast("NO FREE INSERT ON THIS TRACK"); return; }
  tr->fx[k].type = FX_GATE; for (int i = 0; i < 4; i++) tr->fx[k].p[i] = FX_DEF[FX_GATE][i];
  tr->fx[k].p[0] = (float)g / (float)(NGATE - 1); UI.dirty = 1; ui_toast("GATE ON THIS TRACK");
}
static void gate_touch(int x, int y, int down)
{
  if (y >= GE_Y + GE_H) { if (down && x < 240) gate_put(); return; }
  if (y < GE_Y - 4) { if (down) { GED = clampi((x - 10) / 115, 0, 3); ui_toast(gate_name(GED)); } return; }
  int g = SONG.gate_sel[GED] & (NGATE - 1), i = clampi((x - 10) * GATE_N / 460, 0, GATE_N - 1);
  int v = clampi((GE_Y + GE_H - y) * 255 / GE_H, 0, 255); if (v > 235) v = 255; if (v < 20) v = 0;
  SONG.gate[g][i] = (uint8_t)v; SONG_GDRAWN |= 1u << g; UI.dirty = 1;
}
static void draw_gates(void)
{
  for (int k = 0; k < 4; k++) { int x = 10 + k * 115, on = k == GED;
    vg_round(x, 70, 110, 22, 6, on ? C_MAG : 0x1E1A28);
    char t[24]; scpy(t, "GATE "); char n[4]; scat(t, vg_itoa(k + 1, n)); scat(t, " "); scat(t, gate_name(k));
    vg_text(t, x + 55, 75, VG_SMALL, on ? C_BG : C_DIM, 1); }
  int g = SONG.gate_sel[GED] & (NGATE - 1), cw = 460 / GATE_N;
  vg_rect(10, GE_Y, 460, GE_H, 0x110F17);
  for (int i = 0; i < GATE_N; i++) { int h = SONG.gate[g][i] * GE_H / 255, x = 10 + i * cw;
    vg_rect(x + 1, GE_Y + GE_H - h, cw - 2, h, (i & 7) == 0 ? vg_mix(C_MAG, C_INK, 0.3f) : C_MAG); }
  for (int b = 1; b < 4; b++) vg_rect(10 + b * 8 * cw, GE_Y, 1, GE_H, 0x3A3448);
  if (VZ.playing) { int ph = (VZ.beat16 * 2) % GATE_N; vg_rect(10 + ph * cw, GE_Y, cw, 3, C_INK); }
  vg_text(SONG_GDRAWN >> g & 1 ? "DRAWN BY HAND" : "DRAW ON IT", 470, GE_Y + GE_H + 4, VG_SMALL, C_DIM, 2);
  { int on = gate_on_track(UI.track, g); char t[32], n[4];          /* the button: onto this track */
    vg_round(10, GE_Y + GE_H + 2, 200, 16, 4, on ? C_MAG : 0x1E1A28);
    scpy(t, on ? "ON TRACK " : "PUT ON TRACK "); scat(t, vg_itoa(UI.track + 1, n)); vg_text(t, 110, GE_Y + GE_H + 4, VG_SMALL, on ? C_BG : C_INK, 1);
    int x = 220; for (int tt = 0; tt < NT; tt++) if (gate_on_track(tt, g)) { vg_circle((float)x, (float)(GE_Y + GE_H + 10), 5, TCOL[tt]); x += 14; } }
}

/* ---- HOME: the song at a glance. Tracks across, scenes down, a cell is a clip: tap it to play it ----------------- */
static void draw_home(void)
{
  char n[8];
  vg_text("SCENE", 6, 79, VG_SMALL, C_DIM, 0);
  for (int t = 0; t < NT; t++) {
    int x = 62 + t * 51; track_t *tr = &SONG.trk[t]; int sel = t == UI.track;
    vg_round(x, 72, 47, 26, 5, sel ? TCOL[t] : vg_mix(0x1E1A28, TCOL[t], SIG.hit[t] * 0.45f));
    char nm[8]; int i = 0; for (; i < 5 && tr->name[i]; i++) nm[i] = tr->name[i]; nm[i] = 0;
    vg_text(nm[0] ? nm : vg_itoa(t + 1, n), x + 23, 78, VG_SMALL, sel ? C_BG : tr->mute ? C_AMBER : TCOL[t], 1);
  }
  for (int s = 0; s < NCLIP; s++) {
    int y = HS_Y + s * HS_H, live = VZ.playing && VZ.scene == s;
    vg_round(2, y, 58, HS_H - 2, 4, live ? 0x6A40A0 : s == UI.sel_clip ? 0x2A2238 : 0x17141F);
    vg_text(scene_name(s), 6, y + 2, VG_SMALL, live ? C_INK : C_DIM, 0);
    for (int t = 0; t < NT; t++) {
      int x = 62 + t * 51; clip_t *c = &SONG.clip[t][s]; int pl = VZ.playing && VZ.cur_clip[t] == s;
      uint32_t col = c->used ? vg_mix(0x241F30, TCOL[t], pl ? 0.6f + 0.4f * SIG.env[t] : 0.45f) : 0x121018;
      if (pl && SIG.hit[t] > 0.05f) col = vg_mix(col, 0xFFFFFF, SIG.hit[t] * 0.35f);
      vg_round(x, y, 47, HS_H - 2, 4, col);
      if (pl) vg_tri(x + 5, y + 4, x + 5, y + 13, x + 12, y + 8, C_BG);
      if (t == UI.track && s == UI.sel_clip) vg_frame(x - 1, y - 1, 49, HS_H, 2, C_INK);
    }
  }
  static const char *const HB[5] = { "COPY", "PASTE", "CLEAR", "DOUBLE", "STOP TRACK" };
  for (int k = 0; k < 5; k++) { vg_round(4 + k * 96, HB_Y, 90, 15, 4, 0x1E1A28); vg_text(HB[k], 49 + k * 96, HB_Y + 2, VG_SMALL, C_INK, 1); }
}

/* ---- the screens over the page ------------------------------------------------------------------------------------- */
static void draw_over(void)
{
  vg_rect(0, 68, 480, 190, 0x0E0C14);
  char n[8];
  if (UI.over == OV_FILE) {
    vg_text("SONGS ON THE CARD", 10, 76, VG_BOLD, C_INK, 0);
    vg_text("DATA OR TAP: A SLOT", 470, 78, VG_SMALL, C_DIM, 2);
    for (int s = 0; s < NSLOT; s++) {
      int x = 8 + (s / 4) * 236, y = 104 + (s % 4) * 34, sel = s == UI.over_sel;
      vg_round(x, y, 228, 30, 6, sel ? 0x2A2238 : 0x17141F); if (sel) vg_frame(x, y, 228, 30, 2, C_MAG);
      vg_text(vg_itoa(s + 1, n), x + 10, y + 8, VG_BOLD, C_DIM, 0);
      vg_text(SLOTU[s] ? (SLOTN[s][0] ? SLOTN[s] : "A SONG") : "EMPTY", x + 34, y + 8, VG_BOLD, SLOTU[s] ? C_INK : 0x4A4458, 0);
      if (s == UI.slot && SLOTU[s]) vg_text("NOW", x + 218, y + 10, VG_SMALL, C_LIME, 2);
    }
    return;
  }
  if (UI.over == OV_NAME) {
    const char *s = name_target();
    vg_text(UI.browse_from ? "NAME THE SONG" : "NAME THE TRACK", 10, 76, VG_SMALL, C_DIM, 0);
    vg_round(10, 88, 300, 24, 5, 0x1E1A28); vg_text(s, 18, 92, VG_BOLD, C_INK, 0);
    if ((UI.frame / 15) & 1) vg_rect(20 + vg_text_width(s, VG_BOLD), 92, 2, 16, C_MAG);
    vg_text("TAP A LETTER, OR DATA + PUSH", 470, 94, VG_SMALL, C_DIM, 2);
    for (int c = 0; c < 40; c++) { int x = 10 + (c % 10) * 46, y = 116 + (c / 10) * 32, sel = c == UI.over_sel;
      char t[2] = { NCH[c], 0 }; vg_round(x, y, 42, 28, 5, sel ? C_MAG : 0x1E1A28);
      vg_text(c == 36 ? "SPC" : t, x + 21, y + 6, VG_BOLD, sel ? C_BG : C_INK, 1); }
    return;
  }
  if (UI.over == OV_BROWSE) {
    char t[32]; scpy(t, "TRACK "); scat(t, vg_itoa(UI.track + 1, n)); scat(t, ": PICK ITS INSTRUMENT");
    vg_text(t, 10, 74, VG_SMALL, C_DIM, 0);
    for (int e = 0; e < E_COUNT; e++) { int x = (e % 5) * 96, y = BR_Y + (e / 5) * BR_H, sel = e == UI.over_sel;
      vg_round(x + 3, y, 90, BR_H - 2, 4, sel ? TCOL[UI.track] : 0x1A1722);
      vg_text(ENGINE_NAMES[e], x + 9, y + 3, VG_SMALL, sel ? C_BG : C_INK, 0); }
    vg_text("MY SOUNDS", 6, MS_Y - 13, VG_SMALL, C_DIM, 0);
    for (int s = 0; s < NSND; s++) { int x = s * 60, sel = E_COUNT + s == UI.over_sel;
      vg_round(x + 3, MS_Y, 56, 20, 4, sel ? TCOL[UI.track] : SNDU[s] ? 0x2A2238 : 0x121018);
      char nm[8]; int i = 0; for (; i < 6 && SNDN[s][i]; i++) nm[i] = SNDN[s][i]; nm[i] = 0;
      vg_text(SNDU[s] ? (nm[0] ? nm : "MINE") : vg_itoa(s + 1, n), x + 31, MS_Y + 4, VG_SMALL, sel ? C_BG : SNDU[s] ? C_INK : 0x4A4458, 1); }
  }
}

/* ---- one line under the page: what the hands do here ---------------------------------------------------------------- */
static void draw_hint(void)
{
  const char *h = 0;
  if (UI.over == OV_FILE) h = "F1 SAVE   F2 LOAD   F3 NEW / DEMOS   F5 SONG NAME";
  else if (UI.over == OV_NAME) h = "TAP LETTERS OR DATA + PUSH   F6 DONE";
  else if (UI.over == OV_BROWSE) return;
  else if (UI.mind || UI.lab || UI.clips) return;
  else switch (UI.page) {
    case PG_HOME: return;
    case PG_SEQ: h = "PADS: STEPS   TAP A ROW: ITS STEPS   F2 ROW: LENGTH"; break;
    case PG_SOUND: h = is_drum() ? "TAP A SOUND   F1 TYPE: ANY SOUND IN ANY SLOT" : "DATA: PRESETS   PUSH: INSTRUMENT   PADS: PLAY"; break;
    case PG_ENV: case PG_MOD: h = is_drum() ? "F1-F4 AGAIN: SOUNDS 5-8" : "F5 MATRIX: DATA PICKS A ROW"; break;
    case PG_FX: h = UI.bank[PG_FX] == 5 ? 0 : "F1-F3: DATA PICKS AN EFFECT   PADS: HOLD A TRICK"; break;
    case PG_MIX: h = "PADS 1-8 MUTE   9-16 SOLO"; break;
  }
  if (h) vg_text(h, 240, 245, VG_SMALL, 0x6A6478, 1);
}

void vibe_on_draw(uint16_t *fb)
{
  UI.frame++;
  UI.tick = (int)(vibe_frames() / 1600u);           /* 30 a second of sound, however often the host draws: the toasts */
  draw_target(fb, VIBE_SCREEN_W, VIBE_SCREEN_H);
  if (UI.frame % 4 == 0) labels();
  if (WAVE_DIRTY && UI.frame % 3 == 0) wave_rebuild();
  lab_step();
  io_draw();
  demo_tick();
  cat_tick();
  sources_follow();
  { static uint32_t dr; if (VZ.drops != dr) { dr = VZ.drops; UI.builds = 0; } }   /* a drop forgives every build */
  if (UI.dirty && UI.frame % 600 == 0) { song_save(-1); UI.dirty = 0; }
  { static int last; int code = 0;                     /* REC on FX: the held trick goes into the clip's tricks lane */
    if (UI.rec && VZ.playing && UI.page == PG_FX) { for (int k = 0; k < TR_COUNT; k++) if (REQ.trick >> k & 1) { code = k + 1; break; }
      if (code) { if (rec_trick(UI.track, code)) UI.dirty = 1; } else if (last) rec_trick(UI.track, 0); }
    last = code; }
  vg_begin(fb);
  if (UI.start) { draw_start(); for (int p = 0; p < 16; p++) vibe_led_pad(p, 0x000000, 0); return; }
  if (UI.help) {
    draw_help();
    return;
  }
  vg_clear(C_BG);
  viz_draw(fb, 480, 320, UI.page);
  draw_header();
  draw_tabs();
  if (VZ.playing && !UI.held_step) {                 /* the pages edit the clip you hear: follow it when it changes */
    static int seen[NT] = { -1, -1, -1, -1, -1, -1, -1, -1 }; int c = VZ.cur_clip[UI.track];
    if (c >= 0 && c != seen[UI.track]) { if (UI.sel_clip == seen[UI.track]) UI.sel_clip = c; seen[UI.track] = c; } }   /* only if you were on the one that played */
  if (UI.lab) draw_lab();
  else if (UI.mind) draw_mind();
  else if (UI.clips) draw_clips();
  else if (UI.over) draw_over();
  else switch (UI.page) {
    case PG_HOME: draw_home(); break;
    case PG_SOUND: draw_sound(); break;
    case PG_SEQ: draw_seq(); break;
    case PG_ENV: case PG_MOD: draw_pictures(); break;
    case PG_MIX: draw_mix(); break;
    case PG_FX: if (UI.bank[PG_FX] == 5) draw_gates(); else draw_fx(); break;
    default: break;
  }
  draw_wipe();
  draw_hint();
  draw_encoders();
  if (UI.tick < UI.toast_until) {                     /* the toast pops up, settles, and fades */
    int age = 50 - (UI.toast_until - UI.tick); float in = ease((float)age / 7.0f), out = clampf((float)(UI.toast_until - UI.tick) / 14.0f, 0, 1);
    int w = (int)((float)(vg_text_width(UI.toast, VG_BOLD) + 24) * (0.7f + 0.3f * in)), y = 208 + (int)((1.0f - in) * 10.0f);
    vg_round(240 - w / 2, y, w, 28, 8, vg_mix(C_BG, C_INK, out));
    if (in > 0.6f) vg_text(UI.toast, 240, y + 6, VG_BOLD, vg_mix(C_INK, C_BG, out), 1);
  }
  if (UI.demo && (UI.frame / 40) % 2) vg_text("DEMO - TOUCH ANYTHING", 240, 230, VG_SMALL, C_LIME, 1);
  for (int p = 0; p < 16; p++) {                       /* the pads light what they do on this page */
    uint32_t c = 0x000000; float lv = 0.3f;
    if (UI.page == PG_SEQ && !UI.clips && UI.layout == 1) {
      if (p < 8) { c = TCOL[UI.track]; lv = p == UI.row ? 1.0f : 0.3f; }
      else { int st = UI.half * 8 + p - 8; if (S_VEL(cur_clip()->st[UI.row][st])) { c = TCOL[UI.track]; lv = 1; } if (VZ.row_pos[UI.track][UI.row] == st) { c = 0xFFFFFF; lv = 1; } }
    }
    else if (UI.page == PG_SEQ && !UI.clips) { int st = UI.step_page * 16 + p; if (S_VEL(cur_clip()->st[UI.row][st])) { c = TCOL[UI.track]; lv = 1; } if (VZ.row_pos[UI.track][UI.row] == st) { c = 0xFFFFFF; lv = 1; } }
    else if (UI.page == PG_HOME && !UI.mind) { if (p < 8) { c = VZ.scene == p ? 0xFFFFFF : 0x6A40A0; lv = VZ.scene == p ? 1.0f : 0.35f; } else { int t = p - 8; c = SONG.trk[t].mute ? C_AMBER : TCOL[t]; lv = SONG.trk[t].mute ? 0.3f : 0.8f; } }
    else if (UI.page == PG_FX) { c = C_MAG; lv = ((REQ.trick | SEQ_TRICK) >> p) & 1 ? 1.0f : 0.15f; }
    else if (UI.page == PG_MIX) { int t = p & 7; c = p < 8 ? (SONG.trk[t].mute ? C_AMBER : TCOL[t]) : (SONG.trk[t].solo ? C_LIME : 0x303030); lv = 0.8f; }
    else { c = TCOL[UI.track]; lv = UI.pads_held[p] ? 1.0f : 0.25f; }
    vibe_led_pad(p, c, lv);
  }
}
