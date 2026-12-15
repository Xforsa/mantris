/* MANTRIS - MY SAMPLE: recorded from the song or the input, read from a WAV on the card, a stick or a folder, dropped on
   the window; kept in the storage and saved with the song. Control flow only (the audio flow only reads GSRC). MIT License. */
#include "mantris.h"
#include "synth.h"
#include "xeng.h"
#include "seq.h"
#include "ui.h"
#include "store.h"
#include "samp.h"

char SMP_NM[NT][SMP_NAME];
#define ROWS 220
smp_row SMP_ROW[ROWS]; int SMP_N; const char *SMP_WHERE = "";
static char DIR[VIBE_MEDIA_PATH], POOL[20000], LBL[40]; static int pool_n, skip, listing;
static char FP[VIBE_MEDIA_PATH]; static int ld_t = -1, ld_kind, REC_T = -1, REC_IN; static uint32_t rec_seen;
static uint64_t f_size, d_at, d_end, d_pos; static int f_ch, f_bits, f_fmt, f_rate;
static int o_n; static double o_pos, o_step; static int64_t s_n; static float s_prev, s_lp;
static uint8_t BUF[65536 + 64];
static int16_t PCM[GMAX + 32];
extern float SR_IO;

static int len_(const char *s) { int i = 0; while (s[i]) i++; return i; }
static void cpy_(char *d, const char *s, int n) { int i = 0; for (; i < n - 1 && s[i]; i++) d[i] = s[i]; d[i] = 0; }
static void cat_(char *d, const char *s, int n) { int i = len_(d); for (int k = 0; i < n - 1 && s[k]; k++) d[i++] = s[k]; d[i] = 0; }
static int up_(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static int is_wav(const char *s) { int n = len_(s); return n > 4 && s[n - 4] == '.' && up_(s[n - 3]) == 'W' && up_(s[n - 2]) == 'A' && up_(s[n - 1]) == 'V'; }
/* a file name as the display can show it: capitals, no path, no ending, 23 letters */
static void nice(char *d, const char *path)
{
  int a = 0, n = len_(path); for (int i = 0; i < n; i++) if (path[i] == '/') a = i + 1;
  int o = 0; for (int i = a; i < n && o < SMP_NAME - 1; i++) { unsigned char c = (unsigned char)path[i]; if (c >= 0x80) { if ((c & 0xC0) == 0x80) continue; c = '?'; } d[o++] = (char)up_(c == '_' ? ' ' : c); }
  if (n - a < SMP_NAME && o > 4 && is_wav(path)) o -= 4;
  d[o] = 0;
}

int samp_eng(int e) { return e == E_CHOP || e == E_GRAIN || e == E_CANVAS; }
int samp_on(int t)
{
  const track_t *tr = &SONG.trk[t];
  return tr->engine == E_CHOP ? choice(tr->p[XQ_SRC], NQSRC) == NQSRC - 1 : tr->engine == E_GRAIN ? choice(tr->p[G_SRC], 4) == 3 : tr->engine == E_CANVAS ? choice(tr->p[XV_SET], NVSET) == NVSET - 1 : 0;
}
void samp_use(int t) { track_t *tr = &SONG.trk[t]; tr->p[tr->engine == E_CHOP ? XQ_SRC : tr->engine == E_GRAIN ? G_SRC : XV_SET] = 1.0f; }

/* ---- the storage: "smp/now1" .. the tracks as they are, "smp/s1t1" .. with a song, "smp/m1" with MY SOUNDS ------------ */
static void fname(char *b, int slot, int t) { if (slot < 0) { cpy_(b, "smp/now1", 12); b[7] = (char)('1' + t); } else if (slot < 100) { cpy_(b, "smp/s1t1", 12); b[5] = (char)('1' + slot); b[7] = (char)('1' + t); } else { cpy_(b, "smp/m1", 12); b[5] = (char)('1' + slot - 100); } }
#define HEAD 32                                    /* in samples: "MSM1", rate, length, the name */
static uint32_t LD_ID[NT];                         /* which sample is in GSRC; the track's spare[7] says which it wants, so RETURN brings the one before back */
static void oname(char *b, int t) { cpy_(b, "smp/old1", 12); b[7] = (char)('1' + t); }
static void move(const char *from, const char *to);
static void keep(int t)
{
  char f[16], g[16]; fname(f, -1, t); oname(g, t); if (vibe_store_size(f) > 0) move(f, g); int n = GLEN[t]; if (n > GMAX) n = GMAX; uint32_t *h = (uint32_t *)PCM;
  h[0] = 0x314D534Du; h[1] = (uint32_t)(SR_IO + 0.5f); h[2] = (uint32_t)n; LD_ID[t] = (uint32_t)vibe_frames() | 1u; h[9] = LD_ID[t]; SONG.trk[t].spare[7] = LD_ID[t]; for (int i = 0; i < SMP_NAME; i++) ((char *)&h[3])[i] = SMP_NM[t][i];
  for (int i = 0; i < n; i++) PCM[HEAD + i] = (int16_t)(clampf(GSRC[t][i], -1, 1) * 32767.0f);
  if (vibe_store_write(f, PCM, (n + HEAD) * 2) < 0) ui_toast("NO ROOM TO KEEP THIS SAMPLE");
}
static int slurp(const char *f) { int b = vibe_store_read(f, PCM, (int)sizeof PCM); return b > HEAD * 2 && ((uint32_t *)PCM)[0] == 0x314D534Du ? b : 0; }
static void move(const char *from, const char *to) { int b = slurp(from); if (b) vibe_store_write(to, PCM, b); else vibe_store_delete(to); }
void samp_recall(int t)
{
  char f[16]; fname(f, -1, t); GLEN[t] = 0; GKIND[t] = SMP_KIND; SMP_NM[t][0] = 0; LD_ID[t] = SONG.trk[t].spare[7]; int b = slurp(f); uint32_t *h = (uint32_t *)PCM;
  if (LD_ID[t] && (!b || h[9] != LD_ID[t])) { char g[16]; oname(g, t); int c = slurp(g); if (c && h[9] == LD_ID[t]) { b = c; }        /* the one before: the two change places */
    else b = slurp(f); if (c && h[9] == LD_ID[t] && b == c) { static int16_t SW[GMAX + 32]; int k = vibe_store_read(f, SW, (int)sizeof SW); vibe_store_write(f, PCM, b); if (k > 0) vibe_store_write(g, SW, k); } }
  if (!b) return;
  int n = (int)h[2]; if (n > b / 2 - HEAD) n = b / 2 - HEAD;
  cpy_(SMP_NM[t], (const char *)&h[3], SMP_NAME);
  float r = (float)h[1] / SR_IO; int o = 0;        /* another rate than it was made at: the same pitch */
  if (r > 0.999f && r < 1.001f) for (; o < n; o++) GSRC[t][o] = (float)PCM[HEAD + o] / 32768.0f;
  else for (; o < GMAX; o++) { float q = (float)o * r; int i = (int)q; if (i >= n - 1) break; GSRC[t][o] = ((float)PCM[HEAD + i] + (float)(PCM[HEAD + i + 1] - PCM[HEAD + i]) * (q - (float)i)) / 32768.0f; }
  VIBE_RELEASE(); GLEN[t] = o;
}
void samp_song(int slot, int save)
{
  char a[16], b[16]; for (int t = 0; t < NT; t++) { fname(a, -1, t); fname(b, slot, t);
    if (save) { if (samp_on(t)) move(a, b); else if (vibe_store_size(b) > 0) vibe_store_delete(b); }
    else { if (samp_on(t)) move(b, a); if (GKIND[t] == SMP_KIND) GKIND[t] = -1; } }
}
void samp_sound(int slot, int t, int save)
{
  char a[16], b[16]; fname(a, -1, t); fname(b, 100 + slot, t);
  if (save) { if (samp_on(t)) move(a, b); else if (vibe_store_size(b) > 0) vibe_store_delete(b); }
  else if (samp_on(t) && vibe_store_size(b) > 0) { move(b, a); GKIND[t] = -1; }
}

/* ---- recording: the audio flow writes it, here it is asked for and named ---------------------------------------------- */
void samp_record(int t, int input)
{
  if (ld_t == t) ld_t = -1;
  if (!samp_eng((int)SONG.trk[t].engine)) return;
  if (input) vibe_request(VIBE_REQ_AUDIO_INPUT);
  samp_use(t); REC_T = t; REC_IN = input; rec_seen = VZ.resampled; GLEN[t] = 0; GKIND[t] = SMP_KIND;
  REQ.resample = ((REQ.resample >> 8) + 1) << 8 | (uint32_t)(input ? 8 : 0) | (uint32_t)t;
  if (!input && !(REQ.play & 1)) REQ.play++;
  ui_toast(input ? "RECORDING THE INPUT" : "RECORDING THE SONG");
}
int samp_stale(int t) { return REC_T != t && ld_t != t && (GKIND[t] != SMP_KIND || LD_ID[t] != SONG.trk[t].spare[7]); }
int samp_recording(void) { return REC_T + 1; }

/* ---- the list ----------------------------------------------------------------------------------------------------------- */
static int row_add(int kind, const char *s, int n, int bytes)
{
  if (SMP_N >= ROWS || pool_n + n + 1 > (int)sizeof POOL) return 0;
  SMP_ROW[SMP_N].kind = kind; SMP_ROW[SMP_N].at = pool_n; SMP_ROW[SMP_N].bytes = bytes; SMP_N++;
  for (int i = 0; i < n; i++) POOL[pool_n++] = s[i]; POOL[pool_n++] = 0; return 1;
}
const char *smp_text(int i) { return i >= 0 && i < SMP_N ? POOL + SMP_ROW[i].at : ""; }
#define ADDS(k, s) row_add(k, s, len_(s), 0)
void samp_open(void)
{
  SMP_N = 0; pool_n = 0; skip = 0; listing = 0; static char L[4096];
  if (!DIR[0]) {
    { int nb = rec_bars();                  /* whole bars, as many as fit */
      ADDS(SM_REC_SONG, nb == 4 ? "RECORD THE SONG: 4 BARS" : nb == 2 ? "RECORD THE SONG: 2 BARS" : "RECORD THE SONG: 1 BAR");
      ADDS(SM_REC_IN, nb == 4 ? "RECORD THE INPUT: 4 BARS" : nb == 2 ? "RECORD THE INPUT: 2 BARS" : "RECORD THE INPUT: 1 BAR"); } SMP_WHERE = "MY SAMPLE: RECORD ONE, OR TAKE A WAV FILE";
    int n = vibe_media_sources(L, (int)sizeof L);
    for (int i = 0; i < n;) { int a = i, b = 0, c = 0, e; for (e = i; e < n && L[e] != '\n'; e++) if (L[e] == '\t') { if (!b) b = e; else if (!c) c = e; }
      if (b && c) { L[b] = 0; L[e < n ? e : n - 1] = 0; char s[200]; cpy_(s, L + a, 60); int kl = len_(s); cpy_(s + kl + 1, L + c + 1, 130); row_add(SM_DIR, s, kl + 1 + len_(s + kl + 1), 0); }   /* "key\0label" */
      i = e + 1; }
    if (vibe_media_add(0) == 1) ADDS(SM_ADD, "+ ADD A FOLDER WITH WAV FILES");
  } else { ADDS(SM_UP, ".. BACK"); nice(LBL, DIR); SMP_WHERE = LBL; listing = 1; }
}
static void list_more(void)
{
  static char L[8192]; int n = vibe_media_list(DIR, skip, L, (int)sizeof L);
  if (n == VIBE_MEDIA_PENDING) return;
  if (n <= 0) { listing = 0; if (n < 0) { DIR[0] = 0; samp_open(); } else if (SMP_N == 1) ADDS(SM_UP, "NO WAV FILES HERE: BACK"); return; }
  for (int i = 0; i < n;) { int b = 0, c = 0, e; for (e = i; e < n && L[e] != '\n'; e++) if (L[e] == '\t') { if (!b) b = e; else if (!c) c = e; }
    if (e < n) L[e] = 0; skip++;
    if (c && L[i] == 'd') row_add(SM_DIR, L + c + 1, e - c - 1, 0);
    else if (c && is_wav(L + c + 1)) { int by = 0; for (int k = b + 1; k < c; k++) by = by > 200000000 ? by : by * 10 + (L[k] - '0'); row_add(SM_FILE, L + c + 1, e - c - 1, by); }
    i = e + 1; }
  if (SMP_N >= ROWS) listing = 0;
}
int samp_enter(int i)
{
  if (i < 0 || i >= SMP_N) return 0; int k = SMP_ROW[i].kind;
  if (k == SM_UP) { int n = len_(DIR); while (n > 0 && DIR[n] != '/') n--; DIR[n] = 0; samp_open(); return 1; }
  if (k == SM_DIR) { if (DIR[0]) cat_(DIR, "/", (int)sizeof DIR); cat_(DIR, smp_text(i), (int)sizeof DIR); samp_open(); return 1; }
  if (k == SM_ADD) { if (vibe_media_add(1) != 1) ui_toast("NOT POSSIBLE HERE"); return 1; }
  return 0;
}

/* ---- a WAV: 8, 16, 24, 32 bit or float, any rate, stereo is mixed; read in pieces, a few a frame ------------------------- */
static void ld_begin(int t) { ld_t = t; ld_kind = 0; f_size = 0; f_ch = 0; d_at = d_end = 0; d_pos = 12; o_n = 0; o_pos = 0; s_n = 0; s_prev = s_lp = 0; samp_use(t); GLEN[t] = 0; GKIND[t] = SMP_KIND; SMP_NM[t][0] = 0; }
void samp_load(int t, int i) { if (i < 0 || i >= SMP_N || SMP_ROW[i].kind != SM_FILE || !samp_eng((int)SONG.trk[t].engine)) return; cpy_(FP, DIR, (int)sizeof FP); cat_(FP, "/", (int)sizeof FP); cat_(FP, smp_text(i), (int)sizeof FP); if (REC_T == t) REC_T = -1; ld_begin(t); }
int samp_busy(void) { return ld_t < 0 ? -1 : d_end > d_at ? (int)((d_pos - d_at) * 100 / (d_end - d_at)) : 0; }
static void ld_fail(const char *s) { int t = ld_t; ld_t = -1; GKIND[t] = -1; ui_toast(s); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void ld_end(void)
{
  int t = ld_t; ld_t = -1; if (o_n < 1000) { GKIND[t] = -1; ui_toast("THIS WAV IS TOO SHORT"); return; }
  float pk = 0.001f; for (int i = 0; i < o_n; i++) { float a = vd_absf(GSRC[t][i]); if (a > pk) pk = a; }
  float g = 0.9f / pk; if (g > 30) g = 30; int fade = o_n < 480 ? 1 : 240;
  for (int i = 0; i < o_n; i++) { int e = o_n - 1 - i; GSRC[t][i] *= g * (e < fade ? (float)e / (float)fade : 1.0f); }
  nice(SMP_NM[t], FP); VIBE_RELEASE(); GLEN[t] = o_n; keep(t); UI.dirty = 1;
  char b[48]; cpy_(b, "LOADED: ", 48); cat_(b, SMP_NM[t], 48); ui_toast(o_n >= GMAX ? "LOADED THE FIRST 8 SECONDS" : b);
  ui_play(t, 60, 100, 1); ui_play(t, 60, 0, 0);
}
static void ld_step(void)
{
  int t = ld_t;
  if (!f_size) { uint64_t b = 0; int k = vibe_media_stat(FP, &b, 0); if (k == VIBE_MEDIA_PENDING) return; if (k != 1 || b < 60) { ld_fail("THIS FILE IS GONE"); return; } f_size = b; }
  for (int turn = 0; turn < 6; turn++) {
    if (!d_at) {                                     /* the head: RIFF, then the parts till "data" */
      int n = vibe_media_read(FP, ld_kind ? d_pos : 0, BUF, 64); if (n == VIBE_MEDIA_PENDING) return; if (n < 12) { ld_fail("NOT A WAV I CAN READ"); return; }
      if (!ld_kind) { if (u32(BUF) != 0x46464952u || u32(BUF + 8) != 0x45564157u) { ld_fail("NOT A WAV I CAN READ"); return; } ld_kind = 1; continue; }
      uint32_t id = u32(BUF), sz = u32(BUF + 4);
      if (id == 0x20746D66u && n >= 24) { f_fmt = BUF[8] | BUF[9] << 8; f_ch = BUF[10] | BUF[11] << 8; f_rate = (int)u32(BUF + 12); f_bits = BUF[22] | BUF[23] << 8; if (f_fmt == 0xFFFE && n >= 34) f_fmt = BUF[32] | BUF[33] << 8; }
      if (id == 0x61746164u) {
        if (f_ch < 1 || f_ch > 8 || f_rate < 4000 || f_rate > 400000 || !((f_fmt == 1 && (f_bits == 8 || f_bits == 16 || f_bits == 24 || f_bits == 32)) || (f_fmt == 3 && f_bits == 32))) { ld_fail("THIS KIND OF WAV I CAN NOT READ"); return; }
        d_at = d_pos + 8; d_end = d_at + sz; if (d_end > f_size || !sz) d_end = f_size; d_pos = d_at; o_step = (double)f_rate / (double)SR_IO; continue; }
      d_pos += 8 + (uint64_t)sz + (sz & 1); if (d_pos + 8 > f_size) { ld_fail("NOTHING IN THIS WAV"); return; }
      continue; }
    int fb = f_ch * f_bits / 8; uint64_t left = d_end - d_pos; int want = left > 65536 ? 65536 : (int)left; want -= want % fb;
    if (want <= 0 || o_n >= GMAX) { ld_end(); return; }
    int n = vibe_media_read(FP, d_pos, BUF, want); if (n == VIBE_MEDIA_PENDING) return; if (n < 0) { ld_fail("THE FILE IS GONE"); return; }
    if (n < fb) { if (n == 0) ld_end(); else { int m = vibe_media_read(FP, d_pos + (uint64_t)n, BUF + n, fb - n); if (m == VIBE_MEDIA_PENDING) return; if (m < fb - n) { ld_end(); return; } n = fb; } if (n < fb) return; }
    n -= n % fb; d_pos += (uint64_t)n;
    for (const uint8_t *p = BUF; p < BUF + n && o_n < GMAX; p += fb) {
      float s = 0; for (int c = 0; c < f_ch; c++) { const uint8_t *q = p + c * f_bits / 8;
        if (f_bits == 8) s += ((float)q[0] - 128.0f) / 128.0f; else if (f_bits == 16) s += (float)(int16_t)(q[0] | q[1] << 8) / 32768.0f;
        else if (f_bits == 24) s += (float)((int32_t)((uint32_t)q[0] << 8 | (uint32_t)q[1] << 16 | (uint32_t)q[2] << 24) >> 8) / 8388608.0f;
        else if (f_fmt == 3) { union { uint32_t u; float f; } v; v.u = u32(q); if ((v.u >> 23 & 255) == 255) v.u = 0; s += clampf(v.f, -8, 8); } else s += (float)(int32_t)u32(q) / 2147483648.0f; }
      s /= (float)f_ch; if (o_step > 1.3) { float m = (s + s_lp) * 0.5f; s_lp = s; s = m; }
      while (o_pos <= (double)s_n && o_n < GMAX) { float f = (float)(o_pos - (double)(s_n - 1)); GSRC[t][o_n++] = s_n ? s_prev + (s - s_prev) * f : s; o_pos += o_step; }
      s_prev = s; s_n++; }
  }
}
int samp_dropped(void)
{
  if (vibe_media_dropped(FP, (int)sizeof FP, 0, 0, 0) != 1) return 0;
  if (!is_wav(FP)) { ui_toast("DROP A WAV FILE"); return 0; }
  int t = UI.track; return t + 1;                     /* (ui.c gives the track a CHOP first if its instrument plays no samples, then samp_tick reads it) */
}
void samp_init(void) { vibe_media_dropped(FP, (int)sizeof FP, 0, 0, 0); FP[0] = 0; }
void samp_drop_load(int t) { REC_T = -1; ld_begin(t); }
void samp_tick(void)
{
  if (UI.over == OV_SAMP && listing) list_more();
  if (REC_T >= 0 && VZ.resampled != rec_seen) { int t = REC_T; REC_T = -1; cpy_(SMP_NM[t], REC_IN ? "FROM THE INPUT" : "FROM THE SONG", SMP_NAME);
    if (GKIND[t] == SMP_KIND && GLEN[t] > 1000) {     /* an input comes in quiet: up to full level */
      float pk = 0.001f; for (int i = 0; i < GLEN[t]; i++) { float a = vd_absf(GSRC[t][i]); if (a > pk) pk = a; }
      if (pk < 0.004f) { GKIND[t] = -1; ui_toast(REC_IN ? "THE INPUT WAS SILENT" : "THE SONG WAS SILENT"); }
      else { float g = 0.9f / pk; for (int i = 0; i < GLEN[t]; i++) GSRC[t][i] *= g; keep(t); UI.dirty = 1; ui_toast("RECORDED: PLAY THE KEYS"); } } }
  if (ld_t >= 0 && !samp_on(ld_t)) ld_t = -1;        /* another instrument or source meanwhile */
  if (ld_t >= 0) ld_step();
}
