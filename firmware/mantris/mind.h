/* MANTRIS - MIND: the song's chords. A progression of up to eight chords walks under the song (a chord each half bar to
   four bars); every track that follows moves with it: MOVE shifts its notes along the scale, CHORD bends each note to
   the nearest tone of the chord, BASS plays the chord's root. Nothing written changes: off, it plays as written.
   Kept in the song's spare words (older songs: off). MIT License. */
#ifndef MANTRIS_MIND_H
#define MANTRIS_MIND_H
#include "mantris.h"

#define MIND_CFG (SONG.spare[10])           /* bit 0 on | length <<4 | chords - 1 <<8 | style <<16 */
#define MIND_CH(i) (SONG.spare[11 + (i)])    /* the chord: degree | colour <<8 */
#define MIND_ON (MIND_CFG & 1u)
#define MIND_LEN ((int)(MIND_CFG >> 4 & 3))
#define MIND_N ((int)(MIND_CFG >> 8 & 7) + 1)
#define MIND_STYLE ((int)(MIND_CFG >> 16 & 15))
#define TRK_FOLLOW(t) ((int)(SONG.trk[t].spare[0] & 3))
enum { MF_OFF, MF_MOVE, MF_CHORD, MF_BASS, MF_COUNT };
enum { MC_TRIAD, MC_SEVEN, MC_SUS2, MC_SUS4, MC_POWER, MC_ADD9, MC_COUNT };
#define NMSTYLE 8
extern const char *const MF_NAMES[MF_COUNT], *const MC_NAMES[MC_COUNT], *const MSTYLE_NAMES[NMSTYLE], *const MLEN_NAMES[4];
extern volatile int MIND_LIVE;              /* a chord held on the pads (-1: none): UI writes, the sequencer reads */
extern volatile int MIND_NOW;               /* the chord playing: the sequencer writes, the screens read */

int mind_step_at(double tick);
int mind_map(int t, int note, double tick);  /* the note a following track plays */
void mind_chord_name(int i, char *buf);      /* "Am7" */
void mind_roman(int i, char *buf);           /* "VI" */
void mind_style(int style);                  /* the style's progression */
int mind_style_now(void);                    /* the style the chords are, or -1 (chords of your own) */
void mind_dice(uint32_t seed);               /* a new progression that makes sense */
void mind_set(int on, int len, int n);
#endif
