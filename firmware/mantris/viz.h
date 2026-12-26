/* MANTRIS - the pictures' signals and calls (drawing flow). MIT License. */
#ifndef MANTRIS_VIZ_H
#define MANTRIS_VIZ_H
#include "mantris.h"
#define NVIZ 11
#define NPAL 6
#define TR_TWIST_BREAK TR_ALT
enum { VT_NONE, VT_FILTER, VT_TABLE, VT_ENV, VT_LFO, VT_FM, VT_DRIVE, VT_FX, VT_OTHER };
typedef struct {
  float spec[256], band[32], mas[32], bass, mid, high, centroid, width, kick, level, build, beat, t, mt;   /* mt: the music's clock, it runs only while something sounds, faster when it is loud and on the hits */
  float env[NT], hit[NT], tt[NT], row[NT][8];   /* row: a flash per row (each drum, each note row) on its hit, it fades */   /* tt: each track's own clock */
  int note[NT]; uint32_t nhits, trick;
  int touch; float touch_v, touch_d, touch_t;
} sig_t;
extern sig_t SIG;
extern const char *const VIZ_NAMES[NVIZ], *const PAL_NAMES[NPAL];
extern int viz_mode, viz_auto, viz_pal, viz_pal_auto;
extern int viz_show;                        /* the SHOW view is open: the picture runs even with the light show off */
void viz_step(int d);                       /* the next picture; past the last one: OFF, then AUTO, a new one with every scene */
void viz_pal_step(int d);                   /* the next colours; round once: AUTO, every scene its own */
void viz_pal_label(char *b);                /* NEON, or NEON, AUTO */
void viz_run(void);
#define NLOOK 8
extern const char *const LOOK_NAMES[NLOOK];
void viz_blit_look(uint16_t *fb, int stride, int W, int H, int look, float turn, float amt);
void viz_palette(float t, float *r, float *g, float *b);
void show_draw(uint16_t *fb, int W, int H, float n);
void show_wheel(int d);
const char *show_geo_name(void);
void show_auto_on(void);
void show_click(void);
void show_title(char *buf, int n);
extern int show_auto;
void viz_touch(int kind, float v, float d);
void viz_blit(uint16_t *fb, int stride, int x0, int y0, int w, int h, float gain, uint32_t bg);
void viz_pic(int kind, int x, int y, int w, int h);
void sound_pic(int x, int y, int w, int h);
void stage_event(const vibe_event *e);
void cat_tick(void);
void cat_draw(float cx, float cy, float r, int with_mantis);
void cat_header(int x, int y);
void mantis_draw(float x, float y, float s, int k);
int cat_mantis_x(void);
#endif
