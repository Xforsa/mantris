/* MANTRIS - saving and loading (control flow). MIT License. */
#ifndef MANTRIS_STORE_H
#define MANTRIS_STORE_H
#define NSLOT 8
int song_save(int slot);       /* -1 = the autosave */
int song_load(int slot);       /* 1 = loaded */
int song_slot_used(int slot);
int song_peek(int slot, char *name, int n);   /* a slot's song name; 0 = empty */
#endif
