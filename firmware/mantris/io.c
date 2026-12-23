/* MANTRIS - the world outside: MIDI out and clock, CV / gate, the pedal, the track outputs, recording to a WAV file.
   MIT License. */
#include "io.h"
#include "seq.h"
#include "ui.h"

int IO[IO_N];
const char *const IO_MIDI_NAMES[NIO_MIDI] = { "OFF", "NOTES", "NOTES+CLOCK" };
const char *const IO_PEDAL_NAMES[NIO_PEDAL] = { "PLAY", "BUILD", "STUTTER", "FILL" };
const char *const IO_CV_NAMES[NT + 1] = { "OFF", "TRACK 1", "TRACK 2", "TRACK 3", "TRACK 4", "TRACK 5", "TRACK 6", "TRACK 7", "TRACK 8" };
const char *const IO_OUTS_NAMES[2] = { "MIX ONLY", "PER TRACK" };
static const int IO_MAX[IO_N] = { NIO_MIDI, NT + 1, NIO_PEDAL, 2, NLIGHT, 2, 5, 3 };
const char *const IO_LIGHT_NAMES[NLIGHT] = { "DEMOS ONLY", "OFF", "ON" }, *const IO_KEYS_NAMES[2] = { "IN SCALE", "ALL NOTES" };
const char *const IO_SNAP_NAMES[5] = { "FULL", "75%", "50%", "25%", "AS PLAYED" }, *const IO_GRID_NAMES[3] = { "THE STEPS", "1/8", "1/4" };

void io_init(void)
{
  uint8_t b[IO_N];
  int n = vibe_store_read("io", b, IO_N);               /* (a shorter one is from before the later settings: they stay at their first choice) */
  if (n > 0 && n <= IO_N) for (int k = 0; k < n; k++) IO[k] = b[k] < IO_MAX[k] ? b[k] : 0;
  vibe_clock_out(IO[IO_MIDI] == 2);
}
void io_set(int k, int v)
{
  IO[k] = (v % IO_MAX[k] + IO_MAX[k]) % IO_MAX[k];
  uint8_t b[IO_N]; for (int i = 0; i < IO_N; i++) b[i] = (uint8_t)IO[i];
  vibe_store_write("io", b, IO_N);
  vibe_clock_out(IO[IO_MIDI] == 2);
}

/* ---- notes, clock and CV out -------------------------------------------------------------------------------------- */
static const uint8_t GM[NROW] = { 36, 38, 42, 46, 39, 45, 37, 49 };   /* the drum rows as the usual drum notes */
static uint8_t held[NT][128 / 8];
static int was_playing, cv_note = -1;
void io_block(int n)
{
  int midi = IO[IO_MIDI], cvt = IO[IO_CV] - 1;
  if (midi == 2) vibe_tempo_set(SEQ.bpm);
  if (SEQ.playing != was_playing) {
    was_playing = SEQ.playing;
    if (midi == 2) vibe_transport_out(SEQ.playing);
    if (!SEQ.playing && midi) for (int t = 0; t < NT; t++) {           /* stopped: nothing hangs */
      for (int k = 0; k < 128; k++) if (held[t][k >> 3] & (1 << (k & 7))) vibe_midi_send(0x80 | t, (uint8_t)k, 0);
      for (int k = 0; k < 16; k++) held[t][k] = 0;
    }
    if (!SEQ.playing && cv_note >= 0) { vibe_gate_out(0); cv_note = -1; }
  }
  if (!midi && cvt < 0) return;
  for (int t = 0; t < NT; t++) {
    int drum = SONG.trk[t].engine == E_DRUM;
    for (int k = 0; k < BEVN[t]; k++) {
      const bev *b = &BEV[t][k];
      int note = drum ? GM[b->row & 7] : b->note & 127, f = b->frame < 0 ? 0 : b->frame >= n ? n - 1 : b->frame;
      if (midi) {
        if (b->on) { int v = (int)(b->vel * 127.0f); vibe_midi_send_at((uint8_t)(0x90 | t), (uint8_t)note, (uint8_t)(v < 1 ? 1 : v > 127 ? 127 : v), f);
          if (drum) vibe_midi_send_at((uint8_t)(0x80 | t), (uint8_t)note, 0, f + 1 < n ? f + 1 : f);
          else held[t][note >> 3] |= (uint8_t)(1 << (note & 7)); }
        else if (!drum) { vibe_midi_send_at((uint8_t)(0x80 | t), (uint8_t)note, 0, f); held[t][note >> 3] &= (uint8_t)~(1 << (note & 7)); }
      }
      if (t == cvt) {
        if (b->on) { float v = (float)(note - 36) / 12.0f; vibe_cv_out(v < 0 ? 0 : v > 5 ? 5 : v); vibe_gate_out(1); cv_note = note; }
        else if (note == cv_note || drum) { vibe_gate_out(0); cv_note = -1; }
      }
    }
    if (drum && t == cvt && cv_note >= 0 && BEVN[t] == 0) { vibe_gate_out(0); cv_note = -1; }   /* a drum's gate: one block */
  }
}

/* ---- each track on its own pair of outputs (OUT 3/4 track 1, OUT 5/6 track 2 ...), when the host has them --------- */
float *io_track_out(int t, int ch)
{
  if (!IO[IO_OUTS]) return 0;
  int o = 2 + t * 2 + ch;
  if (o >= vibe_output_count()) return 0;
  return vibe_output(o);
}

/* ---- recording the master into "VIBE FM/MANTRIS/mantris take.wav" ------------------------------------------------- */
#define RQ (1 << 18)                      /* int16 samples: about 2.7 s of stereo at 48 kHz in flight */
static int16_t RB[RQ];
static volatile uint32_t rb_w, rb_r;
static volatile int rec_on, rec_handle;
static volatile uint32_t rec_frames, rec_lost;
static uint32_t rec_sr = 48000;
void io_record_block(const float *l, const float *r, int n)
{
  if (!rec_on) return;
  uint32_t w = rb_w;
  if (w - rb_r + (uint32_t)(n * 2) > RQ) { rec_lost += (uint32_t)n; return; }
  for (int i = 0; i < n; i++) {
    float a = l[i] * 32767.0f, b = r[i] * 32767.0f;
    RB[w & (RQ - 1)] = (int16_t)(a > 32767 ? 32767 : a < -32768 ? -32768 : a); w++;
    RB[w & (RQ - 1)] = (int16_t)(b > 32767 ? 32767 : b < -32768 ? -32768 : b); w++;
  }
  VIBE_RELEASE();
  rb_w = w; rec_frames += (uint32_t)n;
}
static void put32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
extern float SR_IO;
int io_record(int on)
{
  if (on && !rec_on) {
    char path[VIBE_MEDIA_PATH];
    int h = vibe_media_create("mantris take.wav", path, sizeof path);
    if (h <= 0) return 0;
    uint8_t hd[44] = { 'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0 };
    rec_sr = (uint32_t)(SR_IO + 0.5f);
    put32(hd + 4, 0xFFFFFFF0u); put32(hd + 24, rec_sr); put32(hd + 28, rec_sr * 4); hd[32] = 4; hd[34] = 16;
    hd[36] = 'd'; hd[37] = 'a'; hd[38] = 't'; hd[39] = 'a'; put32(hd + 40, 0xFFFFFFC8u);   /* the length is not known yet: to the end */
    while (vibe_media_append(h, hd, 44) == VIBE_MEDIA_PENDING) {}
    rb_r = rb_w; rec_frames = 0; rec_lost = 0; rec_handle = h; rec_on = 1;
    return 1;
  }
  if (!on && rec_on) { rec_on = 0; io_draw(); vibe_media_close(rec_handle, 1); rec_handle = 0; }
  return 0;
}
void io_draw(void)
{
  if (!rec_handle) return;
  for (int k = 0; k < 8; k++) {
    uint32_t w = rb_w, r = rb_r; VIBE_ACQUIRE();
    if (w == r) return;
    uint32_t a = r & (RQ - 1), m = w - r; if (a + m > RQ) m = RQ - a; if (m > 16384) m = 16384;
    int e = vibe_media_append(rec_handle, &RB[a], (int)(m * 2));
    if (e == VIBE_MEDIA_PENDING) return;
    if (e < 0) { rec_on = 0; vibe_media_close(rec_handle, 1); rec_handle = 0; ui_toast("RECORDING STOPPED: CARD"); return; }
    rb_r = r + m;
  }
}
int io_recording(void) { return rec_on; }
float io_record_secs(void) { return (float)rec_frames / (float)rec_sr; }

/* ---- the pedal: the switch does what IO_PEDAL says, the expression pedal is the track's first macro --------------- */
void io_pedal(const vibe_event *e)
{
  if (e->id == VIBE_PEDAL_EXPR) { param_set(P_MAC0 + UI.track * 4, clampf(e->value, 0, 1)); return; }
  switch (IO[IO_PEDAL]) {
  case 0: if (e->down) REQ.play++; break;
  case 1: if (e->down) { REQ.build_req++; UI.builds++; } else REQ.drop_req++; break;
  case 2: ui_trick(TR_STUTTER, e->down); break;
  case 3: REQ.fill = e->down ? 1 : 0; break;
  }
}
