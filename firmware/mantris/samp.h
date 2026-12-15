/* MANTRIS - MY SAMPLE: a track's own sound for CHOP, GRAIN and CANVAS, recorded or from a WAV file. Control flow. MIT License. */
#ifndef MANTRIS_SAMP_H
#define MANTRIS_SAMP_H
#define SMP_KIND 3                       /* GKIND of a track's own sample */
#define SMP_NAME 24
extern char SMP_NM[][SMP_NAME];          /* what each track's sample is called */
enum { SM_REC_SONG, SM_REC_IN, SM_ADD, SM_UP, SM_DIR, SM_FILE };
typedef struct { int kind, at, bytes; } smp_row;
extern smp_row SMP_ROW[]; extern int SMP_N; extern const char *SMP_WHERE;
const char *smp_text(int i);             /* a row's text */
void samp_init(void);
void samp_tick(void);                    /* every frame: the list, a file being read, a recording that ended */
void samp_open(void);                    /* the list afresh */
int  samp_enter(int i);                  /* a folder: into it. 1 = done */
void samp_load(int t, int i);            /* a file of the list onto track t */
int  samp_busy(void);                    /* 0..100 while a file is read, else -1 */
int  samp_eng(int e);                    /* does this instrument play samples */
int  samp_on(int t);                     /* does this track play its own sample now */
void samp_use(int t);                    /* its source: MY SAMPLE */
void samp_recall(int t);                 /* back from the storage */
void samp_record(int t, int input);      /* four bars (two in a slow song) */
int  samp_stale(int t);                  /* the sample in memory is not the one the track wants */
int  samp_recording(void);               /* the track + 1 */
void samp_song(int slot, int save);      /* the samples go with the song */
void samp_sound(int slot, int t, int save);
void samp_drop_load(int t);
int  samp_dropped(void);                 /* a WAV let go on the window: the track it went to + 1 */
extern volatile int REC_WAIT;   /* a recording waits for the bar */
#endif
