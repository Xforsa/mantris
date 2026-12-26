/* ---- the scenes drawn with light: thin bright lines, a glow that stays behind and is fed back into itself, as on the stage.
   The figure is made of the wave itself; the oscilloscope and the spectrum stand under it as they always did ---- */
static int nhh = 104;      /* its height; the drums take the strip under it as well */
#define NH nhh
#define GW 234
#define GH 76
#define GV (nhh / 2)
static float GL_[2][GH][GW][3]; static int gli;
/* everything here moves by the time that has passed, not by the picture: a host that draws 20 or 60 times a second, evenly or not, shows the same motion */
static float nsp[NSPX], nsb[NSB], ndt = 1.0f / 60, nw_[129], nrow[8], nenv, nraw; static float ZV_[NP];
static float nf(float k) { return vd_exp2(ndt * 60 * vd_log2(k)); }      /* "times k every sixtieth" */
static float nb(float k) { return 1 - nf(1 - k); }                        /* "k of the way every sixtieth" */
static float nwv(float u) { u = clampf(u, 0, 1) * 128; int i = (int)u; if (i > 127) i = 127; float m = u - (float)i; return nw_[i] * (1 - m) + nw_[i + 1] * m; }
static float NBT[8];      /* the unison voices beat against the middle one: as fast as they do, but never faster than an eye can follow */
static void n_time(const track_t *tr)      /* after z_begin: the state of the scene again, by time */
{
  static uint64_t lf; static int lt = -1, le = -1; static float T[NT], lv, aw, ht, pn, op, lk; static uint32_t seen[NT], rs[NT][8]; static float rt[8], sp[NSPX]; int t = zt, e = tr->engine, fresh = t != lt || e != le; lt = t; le = e;
  uint64_t f = vibe_frames(); ndt = f > lf ? (float)(uint32_t)(f - lf) / SR_IO : 1.0f / 60; if (ndt > 0.1f) ndt = 0.1f; lf = f;
  float ev = SIG.env[t], l = clampf(vd_sqrt(ev) * 1.5f, 0, 1), a = ev > 0.003f ? 1 : 0; nenv += (vd_sqrt(ev) - nenv) * nb(vd_sqrt(ev) > nenv ? 0.45f : 0.15f); lv += (l - lv) * nb(l > lv ? 0.35f : 0.12f); if (l < 0.03f && lv < 0.03f) lv = 0; aw += (a - aw) * nb(a > aw ? 0.22f : 0.05f); if (a < 0.5f && aw < 0.04f) aw = 0;
  if (VZ.hits[t] != seen[t]) { seen[t] = VZ.hits[t]; ht = 1; } ht *= nf(0.88f); if (fresh) { ht = 0; nenv = vd_sqrt(ev); } static float hs; hs += (ht - hs) * nb(0.40f); zhit = hs * 1.25f > 1 ? 1 : hs * 1.25f; nraw = ht;      /* a hit swells in two pictures, it does not jump */
  float p = clampf(((PLIVE_ON[t] ? PNOW[t] : (float)VZ.last_note[t]) - 36) / 48, 0, 1); pn += (p - pn) * nb(0.16f); lk += ((pn * 2 - 1) - lk) * nb(0.12f); float fc = ev > 0.003f ? VFCUT[t] : 20.0f * vd_exp2(tr->p[SL_CUT] * 10.0f); op += (clampf(vd_log2(fc / 60 + 0.001f) / 7.5f, 0, 1) - op) * nb(0.25f);
  T[t] += clampf(ev * 300.0f, 0, 1) * ndt; if (T[t] > 4000) T[t] -= 4000; zT = T[t]; zlv = lv; zaw = aw; zpn = pn; zlook = lk; zop = op;
  { float k = fresh ? 1 : nb(0.22f); for (int i = 0; i < 129; i++) nw_[i] += (ZWV[i] - nw_[i]) * k; } { float up = nb(0.35f), dn = nb(0.14f); for (int i = 0; i < NSPX; i++) sp[i] += (SPECP[i] - sp[i]) * (fresh ? 1 : SPECP[i] > sp[i] ? up : dn); for (int i = 0; i < NSPX; i++) nsp[i] = sp[i]; int w = SPEC_W > 0 ? SPEC_W : NSPX; for (int b = 0; b < NSB; b++) { int x0 = b * w / NSB, x1 = (b + 1) * w / NSB; float v = 0; for (int i = x0; i < x1; i++) v = zmax(v, sp[i]); nsb[b] = v; } }
  for (int r = 0; r < 8; r++) { if (VZ.row_hits[t][r] != rs[t][r]) { rs[t][r] = VZ.row_hits[t][r]; if (!fresh) rt[r] = 1; } rt[r] *= nf(0.87f); if (fresh) rt[r] = nrow[r] = 0; nrow[r] += (rt[r] - nrow[r]) * nb(0.5f); }
  if (ev > 0.003f) { float hz = vd_mtof(PLIVE_ON[t] ? PNOW[t] : (float)VZ.last_note[t]), dt = PLIVE_ON[t] ? PLIVE[t][SL_DETUNE] : tr->p[SL_DETUNE]; for (int u = 0; u < 8; u++) { float bt = hz * (vd_exp2(dt * dt * 0.9f * (0.3f + 0.1f * (float)u) / 12) - 1); NBT[u] = fr1(NBT[u] + ndt * bt / (1 + bt * 1.1f)); } }
  const bank *b = cur_bank(0); static const bank *lb; int all = fresh || b != lb; lb = b; float m[4]; int sl[4]; for (int i = 0; i < 4; i++) { const ctl *c = &b->c[i]; sl[i] = !all && c->name && !c->ch && (c->fmt == F_PCT || c->fmt == F_BIP) && (c->kind == K_TP || c->kind == K_DP) ? c->slot + (c->kind == K_DP ? UI.row * DSLOTS : 0) : -1; if (sl[i] >= 0) m[i] = ZV_[sl[i]] + (tr->p[sl[i]] - ZV_[sl[i]]) * nb(0.22f); }
  for (int i = 0; i < NP; i++) ZV_[i] = tr->p[i]; for (int i = 0; i < 4; i++) if (sl[i] >= 0) ZV_[sl[i]] = vd_absf(m[i] - tr->p[sl[i]]) < 0.002f ? tr->p[sl[i]] : m[i]; zv = ZV_;      /* a knob goes in steps, its picture glides */
}
static void n_put(float x, float y, float r, float g, float b)
{
  x = (x - ZX) * 0.5f; y = (y - ZY) * 0.5f; if (x < 0 || y < 0) return; int i = (int)x, j = (int)y; if (i >= GW - 1 || j >= GV - 1) return; float fx = x - (float)i, fy = y - (float)j;
  float w[4] = { (1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy }; for (int k = 0; k < 4; k++) { float *p = GL_[gli][j + (k >> 1)][i + (k & 1)]; p[0] += r * w[k]; p[1] += g * w[k]; p[2] += b * w[k]; }
}
static void n_gl(float x0, float y0, float x1, float y1, uint32_t c, float a)
{
  float dx = x1 - x0, dy = y1 - y0, l = vd_sqrt(dx * dx + dy * dy); int n = (int)(l * 0.5f) + 1; if (n > 240) n = 240; a *= l / (float)n * 1.35f / 255.0f; float r = (float)(c >> 16 & 255) * a, g = (float)(c >> 8 & 255) * a, b = (float)(c & 255) * a;
  for (int i = 0; i < n; i++) { float k = ((float)i + 0.5f) / (float)n; n_put(x0 + dx * k, y0 + dy * k, r, g, b); }
}
/* a: how bright the line is, g: how much light it leaves */
static void n_l(float x0, float y0, float x1, float y1, float w, uint32_t c, float a, float g) { zla(x0, y0, x1, y1, w, zm(c, 0xFFFFFF, 0.25f * a), a); if (g > 0.003f) n_gl(x0, y0, x1, y1, c, g); }
static float npx, npy; static void n_m(float x, float y) { npx = x; npy = y; } static void n_t(float x, float y, float w, uint32_t c, float a, float g) { n_l(npx, npy, x, y, w, c, a, g); npx = x; npy = y; }
static void n_q(float cx, float cy, float x, float y, float w, uint32_t c, float a, float g) { float ax = npx, ay = npy; for (int i = 1; i <= 10; i++) { float u = (float)i / 10, v = 1 - u; n_t(v * v * ax + 2 * u * v * cx + u * u * x, v * v * ay + 2 * u * v * cy + u * u * y, w, c, a, g); } }
static void n_o(float x, float y, float rx, float ry, float w, uint32_t c, float a, float g) { zring(x, y, rx + w * 0.5f, ry + w * 0.5f, w, zm(c, 0xFFFFFF, 0.25f * a), a); int n = (int)(10 + rx * 0.5f); for (int i = 0; i < n; i++) { float p = (float)i / (float)n, q = (float)(i + 1) / (float)n; n_gl(x + zC(p) * rx, y + zS(p) * ry, x + zC(q) * rx, y + zS(q) * ry, c, g); } }
static void n_dot(float x, float y, float r, uint32_t c, float a, float g) { zea(x, y, r, r, zm(c, 0xFFFFFF, 0.5f), a); n_gl(x - r, y, x + r, y, c, g * 2); n_gl(x, y - r, x, y + r, c, g * 2); }
static uint32_t n_pal(float t) { float r, g, b; viz_palette(t, &r, &g, &b); r = clampf(r, 0, 1); g = clampf(g, 0, 1); b = clampf(b, 0, 1); return (uint32_t)(r * 255) << 16 | (uint32_t)(g * 255) << 8 | (uint32_t)(b * 255); }
/* what is left of the last pictures, zoomed and turned about (cx, cy), its colours running into each other; it moves only while something sounds */
static float NBEND = 1.2f, NFINE = 1;      /* how much the light is bent by the sines, and how finely */
static void n_feed(float cx, float cy, float zoom, float rot, float dy_, float dec, float shift)
{
  float fr = ndt * 60, wa = NBEND * zaw * (0.35f + 0.65f * zlv) * fr, wr[GH], wc_[GW]; for (int j = 0; j < GV; j++) wr[j] = wa * zS((float)j * 0.031f * NFINE + zT * 0.21f); for (int i = 0; i < GW; i++) wc_[i] = wa * zS((float)i * 0.017f * NFINE - zT * 0.17f);
  static int le = -1, lt = -1, dark; int e = SONG.trk[zt].engine; if (e != le || zt != lt) { le = e; lt = zt; dark = 0; for (int q = 0; q < 2 * GH * GW * 3; q++) ((float *)GL_)[q] = 0; }
  if (zaw > 0) dark = 0; else if (dark > 40) { for (int q = 0; q < GV * GW * 3; q++) ((float *)GL_[gli])[q] = 0; return; } else dark++;      /* long silent: nothing left to feed */
  float mv = zaw * fr; zoom = 1 + (zoom - 1) * mv; rot *= mv; dy_ *= mv; dec = nf(dec); shift = zmin(shift * fr, 0.3f); cx = (cx - ZX) * 0.5f; cy = (cy - ZY) * 0.5f; float c = zC(rot) / zoom, s = zS(rot) / zoom, sm = zmin(0.32f * fr, 0.5f), s0 = (1 - sm) * dec, s1 = sm * 0.25f * dec, us = 1 - shift; int o = gli; gli ^= 1; const float *A = GL_[o][0][0];
  for (int j = 0; j < GV; j++) { float dy = (float)j - cy, x0 = cx - cx * c - dy * s + wr[j], y0 = cy - cx * s + dy * c - dy_; float *d = GL_[gli][j][0];
    for (int i = 0; i < GW; i++, d += 3) { float x = x0 + (float)i * c, y = y0 + (float)i * s + wc_[i]; x = x < 1 ? 1 : x > GW - 2.01f ? GW - 2.01f : x; y = y < 1 ? 1 : y > (float)GV - 2.01f ? (float)GV - 2.01f : y; int ix = (int)x, iy = (int)y; float fx = x - (float)ix, fy = y - (float)iy, a = (1 - fx) * (1 - fy) * s0, b = fx * (1 - fy) * s0, e2 = (1 - fx) * fy * s0, f = fx * fy * s0; const float *q = A + (iy * GW + ix) * 3;
      float r = q[0] * a + q[3] * b + q[GW * 3] * e2 + q[GW * 3 + 3] * f + (q[-3] + q[3] + q[-GW * 3] + q[GW * 3]) * s1, g = q[1] * a + q[4] * b + q[GW * 3 + 1] * e2 + q[GW * 3 + 4] * f + (q[-2] + q[4] + q[1 - GW * 3] + q[GW * 3 + 1]) * s1, bl = q[2] * a + q[5] * b + q[GW * 3 + 2] * e2 + q[GW * 3 + 5] * f + (q[-1] + q[5] + q[2 - GW * 3] + q[GW * 3 + 2]) * s1;
      float h0 = r * us + g * shift, h1 = g * us + bl * shift, h2 = bl * us + r * shift, lo = zmin(h0, zmin(h1, h2)) * 0.05f; d[0] = h0 - lo; d[1] = h1 - lo; d[2] = h2 - lo; } }
}
static uint16_t LT_[GH][GW][3];
static void n_light(void)      /* the light over the lines: its brightness once a cell, then whole numbers */
{
  float (*A)[GW][3] = GL_[gli]; for (int j = 0; j < GV; j++) for (int i = 0; i < GW; i++) for (int k = 0; k < 3; k++) { float m = A[j][i][k]; LT_[j][i][k] = (uint16_t)(m / (1 + m * 0.8f) * 256.0f); }
  for (int y = 0; y < NH; y++) { uint16_t *p = ZFB + (ZY + y) * VIBE_SCREEN_W + ZX; int j = y >> 1; if (j > GV - 2) j = GV - 2; const uint16_t *a = LT_[j][0], *b = LT_[y & 1 ? j + 1 : j][0]; const uint8_t *by = ZBY[y & 3];
    for (int i = 0; i < GW; i++, a += 3, b += 3) { int e = i < GW - 1 ? 3 : 0, r0 = a[0] + b[0], g0 = a[1] + b[1], b0 = a[2] + b[2], r1 = a[e] + b[e], g1 = a[e + 1] + b[e + 1], b1 = a[e + 2] + b[e + 2]; if (r0 + g0 + b0 + r1 + g1 + b1 < 12) continue;
      for (int h = 0; h < 2; h++) { int lr = h ? (r0 + r1) >> 2 : r0 >> 1, lg = h ? (g0 + g1) >> 2 : g0 >> 1, lb = h ? (b0 + b1) >> 2 : b0 >> 1, x = i * 2 + h, d = p[x], o = by[x & 3] * 16, r = (d >> 11) * 33 >> 2, g = (d >> 5 & 63) * 65 >> 4, bl = (d & 31) * 33 >> 2;
        r += lr * (256 - r) >> 8; g += lg * (256 - g) >> 8; bl += lb * (256 - bl) >> 8; r = (r * 31 + o) >> 8; g = (g * 63 + o) >> 8; bl = (bl * 31 + o) >> 8; p[x] = (uint16_t)((r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (bl > 31 ? 31 : bl)); } } }
}
static void n_begin(void) { vg_rect(ZX, ZY, ZW, NH, 0x07050E); }
static float n_amp(void) { return zaw * (0.25f + 0.75f * zlv); }
/* what every instrument's pages have in common, as numbers only: each scene shows them in parts of its own. They stand at rest (0, mode -1) on the pages without that knob */
static float vG, vV, vA, vK, vF, vR, zSu, zNo; static int vM, zOc;      /* glide, velocity, accent, key track, filter envelope -1..1, release; sub, noise; mode; octave */
static int zk(int slot) { return KN(slot) >= 0; }
static void n_common(const track_t *tr)
{
  int e = tr->engine; vG = vV = vA = vK = vF = vR = zSu = zNo = 0; vM = -1; zOc = 0; if (e == E_OBJ || e == E_DRUM) return;
  if (zk(SL_GLIDE)) vG = zv[SL_GLIDE]; if (zk(SL_VELS)) vV = zv[SL_VELS]; if (zk(SL_ACCENT)) vA = zv[SL_ACCENT]; if (zk(SL_KEYTRK)) vK = zv[SL_KEYTRK]; if (zk(SL_FENV)) vF = zv[SL_FENV] * 2 - 1; if (zk(SL_R1)) vR = zv[SL_R1]; if (zk(SL_VMODE)) vM = choice(zv[SL_VMODE], 3);
  if (e != E_CANVAS) { zSu = zv[SL_SUB]; zNo = zv[SL_NOISE]; } if (e == E_BASS || e == E_WAVE || e == E_SAW7 || e == E_PAD) zOc = choice(zv[SL_A_OCT], 7) - 3;
}
static float njt(int i) { return zh(i * 7 + (int)(zT * 18) * 131) * 2 - 1; }      /* noise: new eighteen times a second while it sounds, still in silence */
static float n_vel(float u) { return 1 - vV * (1 - u) * 0.88f; }                  /* soft on the left, hard on the right: how much smaller soft is */
static float n_acc(int i, int k) { return i % k == k / 2 ? vA : 0; }              /* one of k stands out */
static int n_gap(float u, float k) { return vM == 1 && fr1(u * k) > 0.70f; }      /* MONO: every note cuts the line */
static float n_gli(float u) { return u < 0.25f ? 0 : 1 - vd_exp2(-(u - 0.25f) / (0.004f + vG * vG * 0.30f)); }      /* from the last note to this one */
/* the way from one wave to another: the wave itself, changing from the left one to the right one, lit where the knob stands */
static float n_tooth(float f, float sh);
static void n_morphf(float (*fn)(float, float), float x0, float x1, float y, float h, int N, int slot, uint32_t c, const char *a, const char *b)
{
  float pos = zv[slot], wa = (float)vg_text_width(a, VG_SMALL) + 6, wb = (float)vg_text_width(b, VG_SMALL) + 6, xa = x0 + wa, xb = x1 - wb, X = xa + pos * (xb - xa); vg_rect_a((int)x0 - 3, (int)(y - h) - 5, (int)(x1 - x0) + 6, (int)h + 13, 0x07050E, 0.6f); z_keep(x0 - 3, y - h - 5, x1 - x0 + 6, h + 14);
  for (int i = 0; i <= N * 14; i++) { float u = (float)i / (float)(N * 14), x = xa + u * (xb - xa), yy = y - fn(fr1((float)i / 14.0f * 0.9999f), u) * h, on = clampf(1.25f - vd_absf(u - pos) * 5, 0, 1); if (!i) n_m(x, yy); else n_t(x, yy, 1 + 1.2f * on, zm(c, 0xFFFFFF, 0.5f * on), 0.38f + 0.62f * on, 0.10f * on); }
  ztx(a, x0, y - h * 0.5f - 7, VG_SMALL, zm(0x7A7290, 0xFFFFFF, 1 - pos), 0); ztx(b, x1, y - h * 0.5f - 7, VG_SMALL, zm(0x7A7290, 0xFFFFFF, pos), 2); tg(slot, X, y + 5);
}
static void n_morph(float x0, float x1, float y, float h, int N, int slot, uint32_t c, const char *a, const char *b) { n_morphf(n_tooth, x0, x1, y, h, N, slot, c, a, b); }
