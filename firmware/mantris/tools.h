/* MANTRIS - the clip's tools (control flow). MIT License. */
#ifndef MANTRIS_TOOLS_H
#define MANTRIS_TOOLS_H
#include "mantris.h"
#define NTOOL 26
typedef struct { const char *name; int generator; const char *param[4]; float def[4]; } tool_def;
extern const tool_def TOOLS[NTOOL];
extern const char *const TOOL_CHOICES[NTOOL][4][8];
int tool_nchoice(int k, int p);
int tool_apply(int t, int c, int row, int k, const float *pv);
void undo_push(int t, int c);
void undo_track(int t, int tag, uint32_t now);
uint32_t undo_top(void);
extern uint32_t UNDO_SEQ;
void undo_clear(void);                   /* another song */
void undo_look(int t, int c);            /* before something is done (clip c of track t is the one it may change) ... */
void undo_seen(int tag, uint32_t now, int hold, int take);        /* ... and after it */
int undo_pop(void);                      /* the last change back, as it is */
int undo_back(void);                     /* the last one that makes a difference */
extern int UNDO_T, UNDO_C; extern const char *UNDO_WHAT;
void page_copy(int t, int c, int pg);
int page_paste(int t, int c, int pg);
int clip_double(int t, int c);
void row_clear(int t, int c, int r);
int row_duplicate(int t, int c, int r);
void row_solo(int t, int c, int r);
void clip_clear(int t, int c);
void clip_count(int t, int c);
int clip_copy(int t, int c);             /* 0: an empty one */
int scene_copy(int s);                   /* 0: an empty one */
int scene_clear(int s);
int scene_paste(int s);
int scene_new(int s, int clone);         /* a scene after s, empty or the same again: its row, -1 = all eight are used */
void ui_moved(const int *map);           /* (ui.c) the scenes changed places: map[old row] = new row */
int clip_paste(int t, int c);
int rec_note(int t, int note, int vel, int fold, int scale, int key);
int rec_auto(int t, int slot, float v);
int rec_trick(int t, int code);
void auto_clear(int t, int c);
#endif
