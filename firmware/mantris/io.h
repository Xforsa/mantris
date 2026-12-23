/* MANTRIS - the world outside: MIDI out and clock, CV / gate, the pedal, the track outputs, recording to a WAV file.
   MIT License. */
#ifndef MANTRIS_IO_H
#define MANTRIS_IO_H
#include "mantris.h"
enum { IO_MIDI, IO_CV, IO_PEDAL, IO_OUTS, IO_LIGHT, IO_KEYS, IO_SNAP, IO_GRID, IO_N };
enum { LIGHT_DEMOS, LIGHT_OFF, LIGHT_ON, NLIGHT };   /* LIGHT SHOW: in the demos only (a new or a saved song is calm), never, always */
#define NIO_MIDI 3
#define NIO_PEDAL 4
extern int IO[IO_N];                           /* MIDI: off, notes, notes + clock; CV: off, track 1-8; PEDAL: play, build,
                                                  stutter, fill; OUTS: mix only, each track on its own pair */
extern const char *const IO_MIDI_NAMES[NIO_MIDI], *const IO_PEDAL_NAMES[NIO_PEDAL], *const IO_CV_NAMES[NT + 1], *const IO_OUTS_NAMES[2], *const IO_LIGHT_NAMES[NLIGHT], *const IO_KEYS_NAMES[2], *const IO_SNAP_NAMES[5], *const IO_GRID_NAMES[3];
#define KEYS_FOLD (IO[IO_KEYS] == 0)           /* KEYS PLAY: the keys fold to the scale */
#define REC_SNAP (1.0f - 0.25f * (float)IO[IO_SNAP])       /* REC SNAP: how far a played note is pulled to the grid: 1 all the way (as it was), 0 left as played */
#define OWN_SONG (!SONG_DEMO || SONG_SLOT)
#define CALM (IO[IO_LIGHT] == LIGHT_OFF || (IO[IO_LIGHT] == LIGHT_DEMOS && OWN_SONG))     /* no light show now: no moving pictures behind the pages, no flashes, the cat sits still */
void io_init(void);
void io_set(int k, int v);                     /* (event flow) and keep it */
void io_block(int n);                          /* (audio, after the sequencer) notes out, clock, CV */
float *io_track_out(int t, int ch);            /* (audio) this track's own output, or 0 */
void io_record_block(const float *l, const float *r, int n);   /* (audio) */
void io_draw(void);                            /* (drawing flow) the recording onto the card */
int io_record(int on);                         /* (event flow) start / stop; returns 1 = recording */
int io_recording(void);
float io_record_secs(void);
void io_pedal(const vibe_event *e);
#endif
