/* MANTRIS - saving and loading the song: the words of song_t, runs packed (most of a song is empty steps). MIT License. */
#include "mantris.h"
#include "store.h"
#include "drum.h"
#include "samp.h"

#define WORDS ((int)(sizeof(song_t) / 4))
#define PACK_MAX (WORDS + WORDS / 2 + 16)
static uint32_t PACK[PACK_MAX];
static song_t TMP;

/* tokens: n | 0x80000000 = the next word n times; n = n words follow as they are */
static int pack(const uint32_t *w, int n, uint32_t *out, int max)
{
  int i = 0, o = 0;
  while (i < n) {
    int r = 1; while (i + r < n && w[i + r] == w[i] && r < 0x7FFFFFFF) r++;
    if (r >= 3) { if (o + 2 > max) return -1; out[o++] = 0x80000000u | (uint32_t)r; out[o++] = w[i]; i += r; continue; }
    int s = i, k = 0;
    while (i < n) { int rr = 1; while (i + rr < n && w[i + rr] == w[i] && rr < 3) rr++; if (rr >= 3) break; i++; k++; }
    if (o + 1 + k > max) return -1;
    out[o++] = (uint32_t)k; for (int j = 0; j < k; j++) out[o++] = w[s + j];
  }
  return o;
}
static int unpack(const uint32_t *in, int n, uint32_t *w, int max)
{
  int i = 0, o = 0;
  while (i < n) {
    uint32_t t = in[i++];
    if (t & 0x80000000u) { int r = (int)(t & 0x7FFFFFFFu); if (i >= n || o + r > max) return -1; uint32_t v = in[i++]; for (int j = 0; j < r; j++) w[o++] = v; }
    else { int k = (int)t; if (i + k > n || o + k > max) return -1; for (int j = 0; j < k; j++) w[o++] = in[i++]; }
  }
  return o;
}

static void slot_file(int slot, char *b)
{
  const char *p = slot < 0 ? "auto.mts" : "song1.mts";
  int i = 0; for (; p[i]; i++) b[i] = p[i]; b[i] = 0;
  if (slot >= 0) b[4] = (char)('1' + slot);
}

int song_save(int slot)
{
  PACK[0] = 0x3153544Du;                                      /* "MTS1" */
  PACK[1] = (uint32_t)WORDS;
  int n = pack((const uint32_t *)&SONG, WORDS, PACK + 2, PACK_MAX - 2);
  if (n < 0) return -1;
  char f[16]; slot_file(slot, f);
  if (vibe_store_write(f, PACK, (n + 2) * 4) < 0) return -1;
  if (slot >= 0) samp_song(slot, 1);
  return 0;
}

/* a value of KIT B from when there were sixteen kits: the same kit among twenty */
static float kitb_7(float v) { return (float)(int)(v * 15.0f + 0.5f) / (float)(NKIT - 1); }
static void kits_7(track_t *tr, clip_t *cl)
{
  if (tr->engine != E_DRUM) return;
  tr->p[DK_KITB] = kitb_7(tr->p[DK_KITB]);
  for (int c = 0; cl && c < NCLIP; c++) {
    for (int k = 0; k < 2; k++) if (cl[c].aut_slot[k] == DK_KITB + 1) for (int i = 0; i < NSTEP; i++) if (cl[c].aut[k][i]) cl[c].aut[k][i] = (uint8_t)(1.5f + kitb_7((float)(cl[c].aut[k][i] - 1) / 254.0f) * 254.0f);
    for (int r = 0; r < NROW; r++) for (int i = 0; i < NSTEP; i++) { step_t *s = &cl[c].st[r][i]; if (S_LOCKP(*s) == DK_KITB + 1) s->c = (uint32_t)(DK_KITB + 1) | (uint32_t)(kitb_7(S_LOCKV(*s)) * 65535.0f) << 16; }
    for (int i = 0; i < NXL; i++) { uint32_t x = cl[c].xl[i]; if (x && (x >> 15 & 0x7F) == DK_KITB) cl[c].xl[i] = (x & 0xFFFF8000u) | ((uint32_t)(kitb_7((float)((x & 0x7FFF) - 1) / 32766.0f) * 32766.0f) + 1); }
  }
}

int song_load(int slot)
{
  char f[16]; slot_file(slot, f);
  int b = vibe_store_read(f, PACK, (int)sizeof PACK);
  if (b < 12 || PACK[0] != 0x3153544Du) return 0;
  int words = (int)PACK[1];
  for (int i = 0; i < WORDS; i++) ((uint32_t *)&TMP)[i] = 0;
  int got = unpack(PACK + 2, b / 4 - 2, (uint32_t *)&TMP, WORDS);
  if (got < 64 || TMP.magic != SONG_MAGIC) return 0;
  (void)words;                                               /* an older, shorter song: the rest stays zero */
  if (TMP.version < 4)                                      /* the tables were 25: keep each one where it was */
    for (int t = 0; t < NT; t++) { uint32_t e = TMP.trk[t].engine;
      if (e == E_WAVE || e == E_BASS || e == E_SAW7 || e == E_PAD) for (int k = 0; k < 2; k++) { float *v = &TMP.trk[t].p[k ? 6 : 0]; *v = (float)(int)(*v * 24.0f + 0.5f) / 28.0f; } }
  if (TMP.version < 5)                                      /* TWIST, GATE got more choices: keep each one where it was */
    for (int t = 0; t < NT; t++) for (int k = 0; k < NFX; k++) { fxslot_t *f = &TMP.trk[t].fx[k];
      if (f->type == FX_MOTION) f->p[2] = (float)(int)(f->p[2] * 7.0f + 0.5f) / 8.0f;
      if (f->type == FX_TWIST) f->p[1] = (float)(int)(f->p[1] * 4.0f + 0.5f) / 6.0f;
      if (f->type == FX_GATE) { f->p[2] = (float)(int)(f->p[2] * 3.0f + 0.5f) / 4.0f; f->p[3] = (float)(int)(f->p[3] * 2.0f + 0.5f) / 3.0f; } }
  if (TMP.version < 6) for (int t = 0; t < NT; t++) macros_renew(&TMP.trk[t], TMP.clip[t]);
  if (TMP.version < 7) for (int t = 0; t < NT; t++) kits_7(&TMP.trk[t], TMP.clip[t]);
  TMP.version = SONG_VERSION;
  SONG = TMP;
  if (slot >= 0) samp_song(slot, 0);
  return 1;
}

/* MY SOUNDS: a track's sound (its instrument or kit, every knob, its inserts, its drawn LFOs, its name) in snd1..snd8.
   The mix (level, pan, sends) stays with the song */
typedef struct { uint32_t magic, version; track_t t; } sound_file;
static sound_file SF;
static void snd_file(int slot, char *b) { const char *p = "snd1.mts"; int i = 0; for (; p[i]; i++) b[i] = p[i]; b[i] = 0; b[3] = (char)('1' + slot); }
int sound_save(int slot, const track_t *t)
{
  SF.magic = 0x314E534Du; SF.version = SONG_VERSION; SF.t = *t;
  char f[16]; snd_file(slot, f); return vibe_store_write(f, &SF, (int)sizeof SF);
}
int sound_load(int slot, track_t *t)
{
  char f[16]; snd_file(slot, f);
  int b = vibe_store_read(f, &SF, (int)sizeof SF);
  if (b < 16 || SF.magic != 0x314E534Du) return 0;
  float lv = t->level, pn = t->pan, sd = t->send_dly, sr = t->send_rev; uint32_t mu = t->mute, so = t->solo;
  if (SF.version < 6) macros_renew(&SF.t, 0);
  if (SF.version < 7) kits_7(&SF.t, 0);
  *t = SF.t; t->level = lv; t->pan = pn; t->send_dly = sd; t->send_rev = sr; t->mute = mu; t->solo = so;
  return 1;
}
int sound_peek(int slot, char *name, int n)
{
  char f[16]; snd_file(slot, f); name[0] = 0;
  int b = vibe_store_read(f, &SF, (int)sizeof SF);
  if (b < 16 || SF.magic != 0x314E534Du) return 0;
  int i = 0; for (; i < n - 1 && i < 11 && SF.t.name[i]; i++) name[i] = SF.t.name[i]; name[i] = 0;
  return 1;
}

/* a slot's song name, for the FILE list: read and unpacked into TMP, SONG untouched. 0 = empty slot */
int song_peek(int slot, char *name, int n)
{
  char f[16]; slot_file(slot, f); name[0] = 0;
  int b = vibe_store_read(f, PACK, (int)sizeof PACK);
  if (b < 12 || PACK[0] != 0x3153544Du) return 0;
  for (int i = 0; i < WORDS; i++) ((uint32_t *)&TMP)[i] = 0;
  if (unpack(PACK + 2, b / 4 - 2, (uint32_t *)&TMP, WORDS) < 64 || TMP.magic != SONG_MAGIC) return 0;
  const char *s = (const char *)&TMP.spare[36]; int i = 0; for (; i < n - 1 && i < 11 && s[i]; i++) name[i] = s[i]; name[i] = 0;
  return 1;
}
int song_slot_used(int slot) { char f[16]; slot_file(slot, f); return vibe_store_size(f) > 0; }
