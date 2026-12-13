/* MANTRIS - OBJECTS: the slots and the calls. MIT License. */
#ifndef MANTRIS_OBJECTS_H
#define MANTRIS_OBJECTS_H
#include "mantris.h"
#define NMAT 8
enum { O_MAT = 0, O_SIZE, O_BOUNCE, O_GRAVITY, O_HEIGHT, O_SCATTER, O_COUNT, O_DECAY, O_BRIGHT, O_SPREAD, O_TILT, O_SYNC };
extern const char *const MAT_NAMES[NMAT];
extern volatile float OVIS[NT][16][3];
void objects_init(float sr);
void objects_note_on(int t, int note, float vel);
void objects_render(int t, float *L, float *R, int n);
void objects_all_off(int t);
int objects_active(int t);
#endif
