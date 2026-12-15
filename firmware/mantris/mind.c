/* MANTRIS - MIND: the song's chords (see mind.h). MIT License. */
#include "mind.h"
#include "seq.h"

const char *const MF_NAMES[MF_COUNT] = { "OFF", "MOVE", "CHORD", "BASS" };
const char *const MC_NAMES[MC_COUNT] = { "TRIAD", "SEVENTH", "SUS2", "SUS4", "POWER", "ADD9" };
const char *const MSTYLE_NAMES[NMSTYLE] = { "DRONE", "LAMENT", "LIFT", "HOPE", "SHADOW", "FLOAT", "CIRCLE", "TENSION" };
const char *const MLEN_NAMES[4] = { "1 BAR", "2 BARS", "4 BARS", "1/2 BAR" };
volatile int MIND_LIVE = -1, MIND_NOW = 0;

static int sc_n(void) { return scale_tab((int)SONG.scale)[0]; }
static int in_scale(int pc) { const uint8_t *s = scale_tab((int)SONG.scale); int r = ((pc - (int)SONG.key) % 12 + 12) % 12; for (int i = 0; i < s[0]; i++) if (s[1 + i] == r) return 1; return 0; }
static int floordiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }
/* a note's place in the scale (folded onto it), counted from the key of octave 0 */
static int deg_of(int note)
{
  const uint8_t *s = scale_tab((int)SONG.scale); int n = s[0];
  int f = scale_fold((int)SONG.scale, (int)SONG.key, note), r = f - (int)SONG.key, oct = floordiv(r, 12), pc = r - oct * 12;
  for (int i = 0; i < n; i++) if (s[1 + i] == pc) return oct * n + i;
  return oct * n;
}
static int note_of(int d)
{
  const uint8_t *s = scale_tab((int)SONG.scale); int n = s[0], oct = floordiv(d, n);
  return (int)SONG.key + oct * 12 + s[1 + d - oct * n];
}
/* the chord's tones as semitones above its root (up to 4) */
static int chord_tones(int i, int *iv)
{
  int deg = (int)(MIND_CH(i) & 15), col = (int)(MIND_CH(i) >> 8 & 15) % MC_COUNT;
  int root = note_of(deg) % 12, k = 0;
  #define PICK(a, b) (in_scale(root + (a)) ? (a) : in_scale(root + (b)) ? (b) : (a))
  iv[k++] = 0;
  switch (col) {
  case MC_SUS2: iv[k++] = 2; iv[k++] = PICK(7, 6); break;
  case MC_SUS4: iv[k++] = 5; iv[k++] = PICK(7, 6); break;
  case MC_POWER: iv[k++] = 7; iv[k++] = 12; break;
  default: iv[k++] = PICK(4, 3); iv[k++] = PICK(7, iv[1] == 3 ? 6 : 8);
    if (col == MC_SEVEN) iv[k++] = PICK(10, 11);
    if (col == MC_ADD9) iv[k++] = PICK(14, 13);
  }
  #undef PICK
  return k;
}
static int ticks_per(void) { static const int B[4] = { 4, 8, 16, 2 }; return B[MIND_LEN] * PPQ; }
int mind_step_at(double tick)
{
  if (MIND_LIVE >= 0) return MIND_LIVE % MIND_N;
  long k = (long)(tick / (double)ticks_per()); if (k < 0) k = 0;
  return (int)(k % MIND_N);
}
int mind_map(int t, int note, double tick)
{
  int f = TRK_FOLLOW(t);
  if (!MIND_ON || f == MF_OFF || SONG.trk[t].engine == E_DRUM || SONG.trk[t].engine == E_OBJ || slice_of(t, note) >= 0) return note;   /* (slices are not notes) */
  int i = mind_step_at(tick), deg = (int)(MIND_CH(i) & 15);
  if (deg >= sc_n()) deg %= sc_n();
  if (f == MF_MOVE) return clampi(note_of(deg_of(note) + deg), 0, 127);
  int root = note_of(deg) % 12;
  if (f == MF_BASS) { int d = ((root - note) % 12 + 12) % 12; if (d > 5) d -= 12; return clampi(note + d, 0, 127); }
  int iv[4], k = chord_tones(i, iv), best = note, bd = 99;
  for (int o = -1; o <= 1; o++) for (int j = 0; j < k; j++) {
    int c = note - ((note - root) % 12 + 12) % 12 + o * 12 + iv[j];
    int d = c > note ? c - note : note - c;
    if (d < bd || (d == bd && c < best)) { bd = d; best = c; }
  }
  return clampi(best, 0, 127);
}
void mind_roman(int i, char *b)
{
  static const char *const R[12] = { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII" };
  int deg = (int)(MIND_CH(i) & 15) % sc_n(), iv[4]; chord_tones(i, iv);
  const char *r = R[deg]; int j = 0;
  int minor = iv[1] == 3;
  for (; r[j]; j++) b[j] = minor ? (char)(r[j] - 'A' + 'a') : r[j];
  b[j] = 0;
}
void mind_chord_name(int i, char *b)
{
  int deg = (int)(MIND_CH(i) & 15) % sc_n(), col = (int)(MIND_CH(i) >> 8 & 15) % MC_COUNT, iv[4], k = chord_tones(i, iv);
  static const char *const FL[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
  int pc = note_of(deg) % 12;   /* a black key whose letter below is already in the scale is spelled flat: Bb in D minor */
  const char *nm = (KEY_NAMES[pc][1] && in_scale(pc - 1)) ? FL[pc] : KEY_NAMES[pc]; int j = 0; while (nm[j]) { b[j] = nm[j]; j++; }
  const char *suf = "";
  if (col == MC_SUS2) suf = "sus2"; else if (col == MC_SUS4) suf = "sus4"; else if (col == MC_POWER) suf = "5";
  else {
    int mi = iv[1] == 3, dim = iv[2] == 6, aug = iv[2] == 8;
    if (col == MC_SEVEN) suf = dim ? (iv[3] == 10 ? "m7b5" : "dim7") : mi ? (iv[3] == 11 ? "mMaj7" : "m7") : (iv[3] == 11 ? "maj7" : "7");
    else if (col == MC_ADD9) suf = mi ? "m add9" : "add9";
    else suf = dim ? "dim" : aug ? "aug" : mi ? "m" : "";
    (void)k;
  }
  while (*suf) b[j++] = *suf++;
  b[j] = 0;
}
void mind_set(int on, int len, int n)
{
  MIND_CFG = (MIND_CFG & ~0x7F1u) | (uint32_t)(on & 1) | (uint32_t)(len & 3) << 4 | (uint32_t)(clampi(n, 1, 8) - 1) << 8;
}
static void put(int i, int deg, int col) { MIND_CH(i) = (uint32_t)deg | (uint32_t)col << 8; }
static const int8_t MS_DEG[NMSTYLE][9] = {   /* count, then degrees */
  { 1, 0 }, { 4, 0, 6, 5, 4 }, { 4, 0, 3, 4, 0 }, { 4, 0, 4, 5, 3 }, { 4, 0, 5, 2, 6 }, { 2, 0, 1 }, { 8, 0, 3, 6, 2, 5, 1, 4, 0 }, { 4, 0, 0, 5, 4 } };
int mind_style_now(void)                        /* the style whose progression the chords are now, or -1: chords of your own */
{
  int st = MIND_STYLE, sn = sc_n();
  if (MS_DEG[st][0] != MIND_N) return -1;
  for (int i = 0; i < MIND_N; i++) if ((int)(MIND_CH(i) & 255) != MS_DEG[st][1 + i] % sn) return -1;
  return st;
}
void mind_style(int st)
{
  #define S MS_DEG
  static const int8_t C[NMSTYLE] = { MC_SUS2, MC_TRIAD, MC_TRIAD, MC_TRIAD, MC_TRIAD, MC_SUS2, MC_SEVEN, MC_SEVEN };
  st = clampi(st, 0, NMSTYLE - 1);
  int n = S[st][0], sn = sc_n();
  for (int i = 0; i < 8; i++) put(i, S[st][1 + (i % n)] % sn, (st == 7 && i == 3) ? MC_SUS4 : C[st]);
  MIND_CFG = (MIND_CFG & ~(15u << 16)) | (uint32_t)st << 16;
  mind_set((int)MIND_ON, MIND_LEN, n);
  #undef S
}
void mind_dice(uint32_t seed)
{
  /* where a chord likes to go next, by degree (in a seven-note scale): a few choices each, the first the likeliest */
  static const int8_t NX[7][4] = { { 3, 5, 4, 6 }, { 4, 6, 0, 3 }, { 5, 3, 0, 6 }, { 4, 0, 6, 1 }, { 0, 5, 3, 2 }, { 3, 1, 4, 2 }, { 0, 2, 5, 4 } };
  uint32_t h = seed * 2654435761u + 0x9E3779B9u;
  #define R() (h ^= h << 13, h ^= h >> 17, h ^= h << 5, h)
  int n = (R() & 1) ? 4 : 8, sn = sc_n(), d = 0;
  for (int i = 0; i < n; i++) {
    int col = (int)(R() % 10); col = col < 6 ? MC_TRIAD : col < 8 ? MC_SEVEN : col < 9 ? MC_SUS2 : MC_ADD9;
    put(i, d % sn, col);
    int r = (int)(R() % 10); d = NX[d % 7][r < 4 ? 0 : r < 7 ? 1 : r < 9 ? 2 : 3];
    if (i == n - 2 && (R() & 1)) d = 4 % sn;                /* now and then home through the fifth */
  }
  for (int i = n; i < 8; i++) MIND_CH(i) = MIND_CH(i - n);
  #undef R
  mind_set((int)MIND_ON, MIND_LEN, n);
}
