/* MANTRIS - the audio flow: the sequencer, eight tracks rendered on up to four cores (VIBE_JOBS), the buses, the master.
   MIT License. */
#include "mantris.h"
#include "seq.h"
#include "fx.h"
#include "drum.h"
#include "objects.h"
#include "synth.h"
#include "xeng.h"
#include "io.h"
#include "ui.h"
float TRING[NT][TRN], SRING[NT][TRN];

void synth_note_on(int t, int note, float vel, int row, uint32_t lock, int legato);
void synth_note_off(int t, int note, int row);
double seq_bar_ticks(void);
volatile int REC_WAIT;                  /* a recording waits for the bar */
void synth_render(int t, float *L, float *R, int n, double tick0, double tps);
void synth_all_off(int t);
void synth_kill(int t);
void drum_kill(int t);
int synth_active(int t);

#define MB VIBE_MAX_BLOCK
static float TL_[NT][MB], TR_[NT][MB], TK_[NT][MB], KD_[NT][MB];
float PCUR[NT][NP];
static float SR_A = 48000.0f;
static float rec_bar_len(void) { return (float)(seq_bar_ticks() / PPQ * 4.0) * (SEQ.step_sec > 0 ? SEQ.step_sec : 0.125f) * SR_A; }
int rec_bars(void) { float b = rec_bar_len(); return b * 4 <= (float)GMAX ? 4 : b * 2 <= (float)GMAX ? 2 : 1; }      /* as many whole bars as fit: 4, in a slow song 2 or 1 */
float SR_IO = 48000.0f;
static uint32_t eng_seen[NT];
static float mute_s[NT];

void eng_note_on(int t, int note, float vel, int row, uint32_t lock, int legato)
{
  uint32_t e = SONG.trk[t].engine;
  if (e != E_DRUM && e != E_OBJ) { synth_note_on(t, note, vel, row, lock, legato); return; }   /* a synth voice keeps its locks */
  /* a hit reads its sound when it starts: the locks sit in the track's sound for that moment */
  int sl[NLK]; float lv[NLK], keep[NLK]; int n = step_locks(t, lock, sl, lv);
  for (int k = 0; k < n; k++) { keep[k] = PCUR[t][sl[k]]; PCUR[t][sl[k]] = lv[k]; }
  if (e == E_DRUM) drum_hit(t, row, vel, note - 60); else objects_note_on(t, note, vel);
  for (int k = n - 1; k >= 0; k--) PCUR[t][sl[k]] = keep[k];
}
void eng_note_off(int t, int note, int row) { if (SONG.trk[t].engine != E_DRUM && SONG.trk[t].engine != E_OBJ) synth_note_off(t, note, row); }
void eng_all_off(int t) { if (SONG.trk[t].engine == E_DRUM) drum_all_off(t); else if (SONG.trk[t].engine == E_OBJ) objects_all_off(t); else synth_all_off(t); }
int eng_active(int t) { return SONG.trk[t].engine == E_DRUM ? drum_active(t) : SONG.trk[t].engine == E_OBJ ? objects_active(t) : synth_active(t); }
void eng_render(int t, float *L, float *R, float *K, int n)
{
  if (n <= 0) return;
  if (SONG.trk[t].engine == E_DRUM) drum_render(t, L, R, K, n);
  else if (SONG.trk[t].engine == E_OBJ) objects_render(t, L, R, n);
  else synth_render(t, L, R, n, SEQ.tick0, SEQ.tps);
}

uint32_t TRNG[NT + 1];

volatile uint32_t EVEN_REQ[NT], EVEN_DONE[NT], EVEN_ACK[NT]; volatile float EVEN_T[NT], EVEN_G[NT], EVEN_REF[NT];
const float *kick_dry(int t) { return KD_[t]; }

static void track_job(int t, int n)
{
  float *L = TL_[t], *R = TR_[t], *K = TK_[t];
  for (int i = 0; i < n; i++) L[i] = R[i] = K[i] = 0;
  for (int i = 0; i < NP; i++) PCUR[t][i] = SONG.trk[t].p[i];
  for (int k = 0; k < 2; k++) if (AUT_S[t][k] >= 0 && AUT_S[t][k] < NP) PCUR[t][AUT_S[t][k]] = AUT_V[t][k];
  uint32_t e = SONG.trk[t].engine;
  if (e != eng_seen[t]) { /* the engine changed: everything of the old one stops at once */
    synth_kill(t); drum_kill(t); objects_all_off(t); eng_seen[t] = e;
  }
  { static uint32_t rolled[NT]; if (rolled[t] != EVEN_REQ[t]) { rolled[t] = EVEN_REQ[t]; if (!SEQ.playing && e != E_DRUM && e != E_OBJ) synth_kill(t); } }      /* a rolled sound is heard alone, without the tail of the last one */
  int pos = 0;
  for (int k = 0; k < BEVN[t]; k++) {
    bev *b = &BEV[t][k];
    if (b->frame > pos) { eng_render(t, L + pos, R + pos, K + pos, b->frame - pos); pos = b->frame; }
    if (b->on) eng_note_on(t, b->note, b->vel, b->row, b->lock, b->legato);
    else eng_note_off(t, b->note, b->row);
  }
  if (pos < n) eng_render(t, L + pos, R + pos, K + pos, n - pos);
  { uint32_t w = VZ.ring_w; for (int i = 0; i < n; i++) SRING[t][(w + (uint32_t)i) & (TRN - 1)] = (L[i] + R[i]) * 0.5f + K[i]; }   /* the instrument alone */
  int any = 0;
  for (int k = 0; k < NFX; k++) if (SONG.trk[t].fx[k].type != FX_OFF && SONG.trk[t].fx[k].type != FX_RUMBLE) any = 1;   /* RUMBLE is laid under the kick, the kick itself stays as it is */
  for (int i = 0; i < n; i++) KD_[t][i] = K[i];
  if (any) { for (int i = 0; i < n; i++) { L[i] += K[i]; R[i] += K[i]; K[i] = 0; } }
  fx_track(t, L, R, n);
}

VIBE_JOBS(3)
void vibe_on_job(int k, int frames) { track_job(2 + k * 2, frames); track_job(3 + k * 2, frames); }

/* EVEN: a rolled sound comes out as loud as the one before it. The control flow asks (EVEN_REQ) with the loudness to keep;
   the audio holds a loud one down at once and a quiet one up a little later, listens for as long as it still grows, and says
   by how much (EVEN_G, then EVEN_DONE). The control flow puts that into the sound's own level and takes the request back */
static struct { uint32_t seen; int on, run; float w, top, g, ref_w; } EV_[NT];
static float even_block(int t, const float *L, const float *R, const float *K, float trim, int n)
{
  float e = 0; for (int i = 0; i < n; i++) { float m = (L[i] + R[i]) * 0.5f + K[i]; e += m * m; }
  e = e / (float)n * trim * trim; float c = 1.0f - vd_coef(0.05f, SR_A / (float)n);
  EV_[t].ref_w += (e - EV_[t].ref_w) * c;
  { float r = vd_exp2(0.5f * vd_log2(EV_[t].ref_w + 1e-12f)); float hold = EVEN_REF[t] * 0.9995f; EVEN_REF[t] = r > hold ? r : hold; }      /* the loudest of the last seconds */
  if (EVEN_REQ[t] != EV_[t].seen) { EV_[t].seen = EVEN_REQ[t]; EV_[t].on = EVEN_ACK[t] != EVEN_REQ[t]; EV_[t].run = 0; EV_[t].w = EV_[t].top = 0; EV_[t].g = 1; }
  if (!EV_[t].on) return 1.0f;
  if (EVEN_ACK[t] == EV_[t].seen) { EV_[t].on = 0; return 1.0f; }
  EV_[t].w += (e - EV_[t].w) * c;
  float l = vd_exp2(0.5f * vd_log2(EV_[t].w + 1e-12f)); if (l > EV_[t].top) EV_[t].top = l;
  if (EV_[t].top > 0.0004f || EV_[t].run) EV_[t].run += n;
  float want = clampf(EVEN_T[t] / (EV_[t].top + 1e-6f), 0.12f, 5.0f); if (EV_[t].run < (int)(0.25f * SR_A) && want > 1) want = 1;
  EV_[t].g = want < EV_[t].g ? want : EV_[t].g + (want - EV_[t].g) * c * 0.5f;
  if (EV_[t].run > (int)(0.35f * SR_A) && (l < EV_[t].top * 0.97f || EV_[t].run > (int)(1.6f * SR_A))) { EVEN_G[t] = clampf(EVEN_T[t] / (EV_[t].top + 1e-6f), 0.12f, 5.0f); VIBE_RELEASE(); EVEN_DONE[t] = EV_[t].seen; }
  return EV_[t].g;
}

void audio_init(float sr) { SR_A = sr; SR_IO = sr; for (int t = 0; t < NT; t++) mute_s[t] = 1; }

void audio_render(const float *in, float *outL, float *outR, int n)
{
  (void)in;
  if (n > MB) n = MB;
  seq_block(n);
  io_block(n);
  vibe_jobs_begin(0x7, n);
  track_job(0, n); track_job(1, n);
  vibe_jobs_wait();

  static float kL[MB], kR[MB], dL[MB], dR[MB], mL[MB], mR[MB], sD[MB], sR[MB];
  for (int i = 0; i < n; i++) kL[i] = kR[i] = dL[i] = dR[i] = mL[i] = mR[i] = sD[i] = sR[i] = 0;
  int any_solo = 0;
  for (int t = 0; t < NT; t++) if (SONG.trk[t].solo) any_solo = 1;
  float sm = clampf((float)n / (0.01f * SR_A), 0, 1);
  for (int t = 0; t < NT; t++) {
    const track_t *tr = &SONG.trk[t];
    int m = tr->mute || (any_solo && !tr->solo);
    float m0 = mute_s[t];
    mute_s[t] += ((m ? 0.0f : 1.0f) - mute_s[t]) * sm;
    float m1 = mute_s[t];
    float trim = track_trim(tr), lv = tr->level * 0.5f * trim * even_block(t, TL_[t], TR_[t], TK_[t], trim, n), p = clampf(tr->pan, -1, 1);   /* headroom: eight tracks into one bus */
    float gl = lv * (p > 0 ? 1 - p : 1), gr = lv * (p < 0 ? 1 + p : 1);
    float sdl = tr->send_dly, srv = tr->send_rev;
    if (tr->p[SL_MAC0 + 3] > 0.001f && tr->engine != E_DRUM && tr->engine != E_OBJ && !mac_linked(tr, 3)) {   /* SPACE, unsent: far away. The reverb and some echo come up, the dry sound steps back */
      float s = tr->p[SL_MAC0 + 3], far = 1.0f - 0.5f * s; srv = (srv + s * 1.2f) / far; sdl = clampf(sdl + s * 0.3f, 0, 1) / far; gl *= far; gr *= far; }
    int drum = tr->engine == E_DRUM, groove = drum || tr->engine == E_BASS;
    float *bl = groove ? dL : mL, *br = groove ? dR : mR;
    float *L = TL_[t], *R = TR_[t], *K = TK_[t];
    float pk = 0;
    float *ol = io_track_out(t, 0), *orr = io_track_out(t, 1);
    if (ol && orr) for (int i = 0; i < n; i++) { float g = m0 + (m1 - m0) * (float)i / (float)n; ol[i] = (L[i] * gl + K[i] * lv) * g; orr[i] = (R[i] * gr + K[i] * lv) * g; }
    for (int i = 0; i < n; i++) {
      float g = m0 + (m1 - m0) * (float)i / (float)n;
      float l = L[i] * gl * g, r = R[i] * gr * g, k = K[i] * lv * g;
      bl[i] += l; br[i] += r; kL[i] += k; kR[i] += k;
      float mono = (l + r) * 0.5f + k;
      sD[i] += mono * sdl; sR[i] += mono * srv;
      float a = vd_absf(mono); if (a > pk) pk = a;
    }
    VZ.env[t] = pk > VZ.env[t] ? pk : VZ.env[t] * 0.92f;
    { uint32_t w = VZ.ring_w; float g = m1; for (int i = 0; i < n; i++) TRING[t][(w + (uint32_t)i) & (TRN - 1)] = ((L[i] + R[i]) * 0.5f + K[i]) * g; }
    { float q = 0; for (int i = 0; i < n; i++) { float a = (vd_absf(L[i]) + vd_absf(R[i])) * 0.5f + vd_absf(K[i]); if (a > q) q = a; }   /* for PUMP from a track: */
      TRK_ENV[t] = q > TRK_ENV[t] ? q : TRK_ENV[t] * 0.8f; }                                                                       /* read in the next block's jobs */
  }
  /* the kick's onsets, for PUMP and the kick GATE of the next block */
  { static float ke, ks; float pk = 0; int at = -1;
    static float kd[MB]; for (int i = 0; i < n; i++) kd[i] = 0;
    for (int t = 0; t < NT; t++) if (SONG.trk[t].engine == E_DRUM) for (int i = 0; i < n; i++) kd[i] += KD_[t][i];
    for (int i = 0; i < n; i++) { float a = vd_absf(kd[i]); ke = a > ke ? a : ke * 0.9995f; ks += (ke - ks) * 0.002f; if (ke > 0.05f && ke > ks * 2.2f && at < 0 && ke > pk) { at = i; } pk = ke; }
    if (at >= 0 && SEQ.playing && SEQ.tick0 + (double)at * SEQ.tps > KICK_TICK + PPQ / 4) KICK_TICK = SEQ.tick0 + (double)at * SEQ.tps; }
  fx_master(kL, kR, dL, dR, mL, mR, sD, sR, outL, outR, n);
  io_record_block(outL, outR, n);
  { static uint32_t seen; static int rt = -1, rpos, rlen, held;
    uint32_t q = REQ.resample;
    static int rin;
    if (q != seen) { seen = q; rt = (int)(q & 7); rin = (int)((q >> 3) & 1); rpos = 0; held = 0; REC_WAIT = 1; rlen = clampi((int)(rec_bar_len() * (float)rec_bars()), 4800, GMAX); }
    int at = 0;                           /* it begins with a bar, so the slices fall on the beats; with the song stopped, at once */
    if (rt >= 0 && REC_WAIT) {
      double b = seq_bar_ticks(), nx = (double)(long)(SEQ.tick0 / b) * b; if (nx < SEQ.tick0 - 1e-6) nx += b; double o = (nx - SEQ.tick0) / SEQ.tps;
      if (SEQ.playing ? o < (double)n : rin || (held += n) > 4800) { REC_WAIT = 0; at = SEQ.playing ? clampi((int)o, 0, n - 1) : 0; } }
    if (rt >= 0 && !REC_WAIT) {
      float *g = GSRC[rt];
      if (rin) for (int i = at; i < n && rpos < rlen; i++) g[rpos++] = in ? in[i] : 0.0f;
      else for (int i = at; i < n && rpos < rlen; i++) g[rpos++] = (outL[i] + outR[i]) * 0.5f;
      if (rpos >= rlen) { GLEN[rt] = rlen; GKIND[rt] = 3; rt = -1; VZ.resampled++; }
    } }
  uint32_t w = VZ.ring_w;
  for (int i = 0; i < n; i++) { uint32_t k = (w + (uint32_t)i) & (VZN - 1); VZ.ring[k] = (outL[i] + outR[i]) * 0.5f; VZ.ringL[k] = outL[i]; VZ.ringR[k] = outR[i]; }
  VIBE_RELEASE();
  VZ.ring_w = w + (uint32_t)n;
  VZ.bpm = SEQ.bpm;
}
