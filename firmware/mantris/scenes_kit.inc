/* scenes, the kit: anti-aliased shapes clipped to the picture, the state every scene reads, the knobs' colours and tags */
#define ZX 6
#define ZY 94
#define ZW 468
#define ZH 122
#define ZB (ZY + ZH)
#define ZHM 152
#define ZWW 150      /* the wave now, left in the strip under the scene; the spectrum right of it */
static int ZHC = ZH;      /* how much of it is drawn in: the drums take the spectrum's strip as well */
static uint16_t *ZFB;
static const uint32_t KC[4] = { 0xFFB23C, 0x4FD8FF, 0xFF6FB5, 0xB79CFF };
static float zac[(ZW + 4) * ZHM], zx_[600], zy_[600]; static int zn_, zr0, zr1, zc0, zc1;
static float zS(float x) { x -= (float)(int)x; if (x < 0) x += 1; return vd_sin(x); }
static float zC(float x) { return zS(x + 0.25f); }
static float zh(int k) { uint32_t h = (uint32_t)(k + 1) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (float)(h & 0xFFFF) / 65535.0f; }
static float zmin(float a, float b) { return a < b ? a : b; }
static float zmax(float a, float b) { return a > b ? a : b; }
static uint32_t zm(uint32_t a, uint32_t b, float t) { return vg_mix(a, b, clampf(t, 0, 1)); }
static void z_edge(float x0, float y0, float x1, float y1)
{
  if (y0 == y1) return; float dir = 1; if (y0 > y1) { float q = y0; y0 = y1; y1 = q; q = x0; x0 = x1; x1 = q; dir = -1; }
  if (y1 <= 0 || y0 >= ZHC) return;
  float k = (x1 - x0) / (y1 - y0), x = x0; if (y0 < 0) { x -= y0 * k; y0 = 0; } if (y1 > ZHC) y1 = ZHC;
  int ys = (int)y0, ye = (int)y1; if ((float)ye < y1) ye++;
  if (ys < zr0) zr0 = ys; if (ye > zr1) zr1 = ye;
  for (int y = ys; y < ye; y++) {
    float *a = zac + y * (ZW + 4), ya = zmax((float)y, y0), yb = zmin((float)(y + 1), y1), dy = yb - ya; if (dy <= 0) continue;
    float xn = x + k * dy, d = dy * dir, xa = clampf(zmin(x, xn), 0, ZW), xb = clampf(zmax(x, xn), 0, ZW); x = xn;
    int i0 = (int)xa, i1 = (int)xb; if ((float)i1 < xb) i1++; if (i0 < zc0) zc0 = i0; if (i1 > zc1) zc1 = i1;
    if (i1 <= i0 + 1) { float m = 0.5f * (xa + xb) - (float)i0; a[i0] += d - d * m; a[i0 + 1] += d * m; }
    else { float s = 1.0f / (xb - xa), f0 = xa - (float)i0, a0 = 0.5f * s * (1 - f0) * (1 - f0), f1 = xb - (float)i1 + 1, am = 0.5f * s * f1 * f1;
      a[i0] += d * a0;
      if (i1 == i0 + 2) a[i0 + 1] += d * (1 - a0 - am);
      else { float a1 = s * (1.5f - f0); a[i0 + 1] += d * (a1 - a0); for (int i = i0 + 2; i < i1 - 1; i++) a[i] += d * s; float a2 = a1 + (float)(i1 - i0 - 3) * s; a[i1 - 1] += d * (1 - a2 - am); }
      a[i1] += d * am; }
  }
}
static const uint8_t ZBY[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
static void z_px(uint16_t *p, int r, int g, int b, int ia, int th)      /* th: the dither 0..15, 8 = none */
{
  int d = *p, dr = (d >> 11) * 33 >> 2, dg = (d >> 5 & 63) * 65 >> 4, db = (d & 31) * 33 >> 2, o = th * 16;
  dr += ((r - dr) * ia) >> 8; dg += ((g - dg) * ia) >> 8; db += ((b - db) * ia) >> 8; dr = (dr * 31 + o) >> 8; dg = (dg * 63 + o) >> 8; db = (db * 31 + o) >> 8;
  *p = (uint16_t)((dr > 31 ? 31 : dr) << 11 | (dg > 63 ? 63 : dg) << 5 | (db > 31 ? 31 : db));
}
static void zb(void) { zn_ = 0; }
static void zp(float x, float y) { if (zn_ < 600) { zx_[zn_] = x - ZX; zy_[zn_++] = y - ZY; } }
static void zq(float cx, float cy, float x, float y) { if (!zn_) return; float ax = zx_[zn_ - 1] + ZX, ay = zy_[zn_ - 1] + ZY; for (int i = 1; i <= 8; i++) { float u = (float)i / 8, v = 1 - u; zp(v * v * ax + 2 * u * v * cx + u * u * x, v * v * ay + 2 * u * v * cy + u * u * y); } }
static void zfga(uint32_t c0, uint32_t c1, float al)
{
  if (zn_ < 3 || !ZFB || al <= 0.004f) return; zr0 = ZHC; zr1 = 0; zc0 = ZW; zc1 = 0;
  for (int i = 0, j = zn_ - 1; i < zn_; j = i++) z_edge(zx_[j], zy_[j], zx_[i], zy_[i]);
  int gr = c0 != c1, ia = (int)(clampf(al, 0, 1) * 256.0f);
  for (int y = zr0; y < zr1; y++) { float s = 0, *a = zac + y * (ZW + 4); uint32_t c = gr ? vg_mix(c0, c1, ((float)(y - zr0) + 0.5f) / (float)(zr1 - zr0)) : c0;
    int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255); uint16_t *p = ZFB + (ZY + y) * VIBE_SCREEN_W + ZX;
    for (int x = zc0, xe = zc1 + 2 < ZW + 4 ? zc1 + 2 : ZW + 4; x < xe; x++) { s += a[x]; a[x] = 0; if (x >= ZW) continue; float q = s < 0 ? -s : s; if (q > 1) q = 1; int k = (int)(q * (float)ia); if (k > 1) z_px(p + x, r, g, b, k > 253 ? 256 : k, gr ? ZBY[y & 3][x & 3] : 8); } }
}
static void zf(uint32_t c) { zfga(c, c, 1); }
static void zfa(uint32_t c, float a) { zfga(c, c, a); }
static void z_oval(float x, float y, float rx, float ry, float an) { zb(); float m = zmax(rx, ry); int n = (int)(10 + m * 0.7f); if (n > 48) n = 48; float c = zC(an), s = zS(an); for (int i = 0; i < n; i++) { float a = (float)i / (float)n, u = zC(a) * rx, v = zS(a) * ry; zp(x + u * c - v * s, y + u * s + v * c); } }
static void ze(float x, float y, float rx, float ry, uint32_t c) { if (rx < 0.3f || ry < 0.3f) return; z_oval(x, y, rx, ry, 0); zf(c); }
static void zer(float x, float y, float rx, float ry, float an, uint32_t c) { if (rx < 0.3f || ry < 0.3f) return; z_oval(x, y, rx, ry, an); zf(c); }
static void zea(float x, float y, float rx, float ry, uint32_t c, float al) { if (rx < 0.3f || ry < 0.3f) return; z_oval(x, y, rx, ry, 0); zfa(c, al); }
static void zc(float x, float y, float r, uint32_t c) { ze(x, y, r, r, c); }
static void zring(float x, float y, float rx, float ry, float w, uint32_t c, float al) { int n = (int)(12 + zmax(rx, ry) * 0.6f); if (n > 56) n = 56; zb(); for (int i = 0; i <= n; i++) zp(x + zC((float)i / (float)n) * rx, y + zS((float)i / (float)n) * ry); for (int i = n; i >= 0; i--) zp(x + zC((float)i / (float)n) * zmax(rx - w, 0), y + zS((float)i / (float)n) * zmax(ry - w, 0)); zfa(c, al); }
static void zla(float x0, float y0, float x1, float y1, float w, uint32_t c, float al)
{
  float dx = x1 - x0, dy = y1 - y0, l = vd_sqrt(dx * dx + dy * dy); if (l < 0.01f) { if (w > 1) zea(x0, y0, w * 0.5f, w * 0.5f, c, al); return; } dx /= l; dy /= l; float h = w * 0.5f;
  zb(); zp(x0 - dy * h, y0 + dx * h); if (w > 2.2f) { zp(x0 - dx * h * 0.7f - dy * h * 0.7f, y0 - dy * h * 0.7f + dx * h * 0.7f); zp(x0 - dx * h, y0 - dy * h); zp(x0 - dx * h * 0.7f + dy * h * 0.7f, y0 - dy * h * 0.7f - dx * h * 0.7f); }
  zp(x0 + dy * h, y0 - dx * h); zp(x1 + dy * h, y1 - dx * h); if (w > 2.2f) { zp(x1 + dx * h * 0.7f + dy * h * 0.7f, y1 + dy * h * 0.7f - dx * h * 0.7f); zp(x1 + dx * h, y1 + dy * h); zp(x1 + dx * h * 0.7f - dy * h * 0.7f, y1 + dy * h * 0.7f + dx * h * 0.7f); }
  zp(x1 - dy * h, y1 + dx * h); zfa(c, al);
}
static void zrra(float x, float y, float w, float h, float r, uint32_t c0, uint32_t c1, float al) { if (w <= 0 || h <= 0) return; r = zmin(r, zmin(w, h) * 0.5f); zb(); static const float QX[4] = { 1, 0, 0, 1 }, QY[4] = { 1, 1, 0, 0 };
  for (int q = 0; q < 4; q++) for (int i = 0; i <= 4; i++) { float a = ((float)q + (float)i / 4) * 0.25f; zp(x + (QX[q] > 0.5f ? w - r : r) + zC(a) * r, y + (QY[q] > 0.5f ? h - r : r) + zS(a) * r); } zfga(c0, c1, al); }
static void zrr(float x, float y, float w, float h, float r, uint32_t c) { zrra(x, y, w, h, r, c, c, 1); }
static void zre(float x, float y, float w, float h, uint32_t c) { if (w <= 0 || h <= 0) return; zb(); zp(x, y); zp(x + w, y); zp(x + w, y + h); zp(x, y + h); zf(c); }
#define Z_DARK 0x14101C
static void ztx(const char *s, float x, float y, int f, uint32_t c, int al) { if ((c >> 8 & 255) > 150 && f != VG_BIG) vg_text(s, (int)x + 1, (int)y + 1, f, 0x100C18, al); vg_text(s, (int)x, (int)y, f, c, al); }

/* ---- what every scene reads ---- */
static int zt; static uint32_t zcol; static float zlv, zaw, zhit, zT, zpn, zop, zlook; static const float *zv;
static float KHOT[4]; static struct { int k, l; float x, y; } ZTG[12]; static int ztn; static int ZKP[4][4], zkn; static void z_keep(float x, float y, float w, float h) { if (zkn < 4) { int *k = ZKP[zkn++]; k[0] = (int)x; k[1] = (int)y; k[2] = (int)w; k[3] = (int)h; } }      /* a place no label may cover: the waves of a morph, the title */
static int KN(int slot) { const bank *b = cur_bank(0); for (int i = 0; i < 4; i++) if ((b->c[i].kind == K_TP || b->c[i].kind == K_DP) && b->c[i].slot == slot) return i; return -1; }
static uint32_t kc(int slot, uint32_t base) { int k = KN(slot); return k < 0 ? base : zm(base, KC[k], 0.5f + 0.5f * clampf(KHOT[k], 0, 1)); }      /* the part this knob moves wears the knob's colour */
static void tg(int slot, float x, float y) { int k = KN(slot); if (k < 0 || ztn >= 12) return; ZTG[ztn].k = k; ZTG[ztn].l = 0; ZTG[ztn].x = clampf(x, ZX + 5, ZX + ZW - 5); ZTG[ztn++].y = clampf(y, ZY + 5, ZY + ZHC - 5); }
static void tgl(int slot, float x, float y) { int n = ztn; tg(slot, x, y); if (ztn > n) ZTG[n].l = 1; }      /* its label goes to the left, off the face */
static void tgk(int k, float x, float y) { if (ztn >= 12) return; ZTG[ztn].k = k; ZTG[ztn].l = 0; ZTG[ztn].x = clampf(x, ZX + 5, ZX + ZW - 5); ZTG[ztn++].y = clampf(y, ZY + 5, ZY + ZHC - 5); }      /* the same by the knob, not by its slot */
static float ZWV[129]; static int ZWON;
static void z_wave(int t)      /* the wave now, two periods, held still: -1 .. 1 */
{
  static float was[64], oct; static int agree, had, lt = -1; enum { M = 64 }; ZWON = SIG.env[t] > 0.003f; if (t != lt) { lt = t; oct = 1; had = 0; }
  if (!ZWON) { for (int i = 0; i < 129; i++) ZWV[i] *= 0.85f; return; }
  int per = sig_period(t); float now = SR_IO / vd_mtof(PLIVE_ON[t] ? PNOW[t] : (float)VZ.last_note[t]), k0 = 0;
  static const float K[7] = { 0.25f, 0.5f, 1, 2, 4, 1.0f / 3.0f, 3 }; for (int k = 0; k < 7; k++) { float q = (float)per / (now * K[k]); if (q > 0.95f && q < 1.05f) k0 = K[k]; }
  if (SIG.hit[t] > 0.9f) { had = 0; agree = 3; } if (k0 > 0 && k0 != oct) { if (++agree > 5) { oct = k0; agree = 0; had = 0; } } else if (k0 > 0) agree = 0;
  per = clampi((int)(now * oct), 24, 1500); int win = clampi(per * 2, 48, 2500); uint32_t st = VZ.ring_w - 64u - (uint32_t)win - (uint32_t)per;
  if (had) { float best = -1e9f; int at = 0, sp = per / 200 + 1; for (int o = 0; o < per; o += sp) { float c = 0; for (int q = 0; q < M; q++) c += was[q] * SRING[t][(st + (uint32_t)(o + q * win / M)) & (TRN - 1)]; if (c > best) { best = c; at = o; } } st += (uint32_t)at; }
  else for (int i = 0; i < per; i++) if (SRING[t][(st + (uint32_t)i) & (TRN - 1)] <= 0 && SRING[t][(st + (uint32_t)i + 1) & (TRN - 1)] > 0) { st += (uint32_t)i; break; }
  float pk = 0.02f; for (int i = 0; i < win; i++) { float a = vd_absf(SRING[t][(st + (uint32_t)i) & (TRN - 1)]); if (a > pk) pk = a; }
  { float a = had ? 0.35f : 1; for (int q = 0; q < M; q++) was[q] += (SRING[t][(st + (uint32_t)(q * win / M)) & (TRN - 1)] / pk - was[q]) * a; had = 1; }
  for (int i = 0; i < 129; i++) ZWV[i] = SRING[t][(st + (uint32_t)(i * win / 128)) & (TRN - 1)] / pk;
}
static void z_begin(const track_t *tr)
{
  static const bank *lb; static int lt = -1; static float lk[4]; const bank *b = cur_bank(0); int t = UI.track; int same = b == lb && t == lt; lb = b; lt = t;
  int mv = 0; for (int i = 0; i < 4; i++) mv += vd_absf((b->c[i].name ? ctl_get(&b->c[i]) : 0) - lk[i]) > 0.0005f; if (mv > 2) same = 0;      /* a preset, not a hand */
  for (int i = 0; i < 4; i++) { float f = b->c[i].name ? ctl_get(&b->c[i]) : 0; KHOT[i] = !same ? 0 : vd_absf(f - lk[i]) > 0.0005f ? 1.6f : KHOT[i] * 0.975f; lk[i] = f; }
  zt = t; zcol = TCOL[t]; zv = tr->p; ztn = 0; zT = SIG.tt[t]; zhit = SIG.hit[t];
  float l = clampf(vd_sqrt(SIG.env[t]) * 1.5f, 0, 1); zlv += (l - zlv) * (l > zlv ? 0.6f : 0.2f); if (l < 0.03f && zlv < 0.03f) zlv = 0;
  float a = SIG.env[t] > 0.003f ? 1 : 0; zaw += (a - zaw) * (a > zaw ? 0.35f : 0.05f); if (a < 0.5f && zaw < 0.04f) zaw = 0;
  float pn = clampf(((PLIVE_ON[t] ? PNOW[t] : (float)VZ.last_note[t]) - 36) / 48, 0, 1); zpn += (pn - zpn) * 0.35f; zlook += ((zpn * 2 - 1) - zlook) * 0.2f;
  float fc = SIG.env[t] > 0.003f ? VFCUT[t] : 20.0f * vd_exp2(tr->p[SL_CUT] * 10.0f), o = clampf(vd_log2(fc / 60 + 0.001f) / 7.5f, 0, 1); zop += (o - zop) * 0.5f;
  z_wave(t); spec_now(t, ZW - 4 - ZWW);
}
static void z_title(const char *s) { static char m[32]; if (KN(SL_VMODE) >= 0 && SONG.trk[zt].engine != E_OBJ) { int n = 0; for (int k = 0; k < 8; k++) n += VVOX[zt][k][0] >= 0; scpy(m, VMODE_NAMES[choice(zv[SL_VMODE], 3)]); if (n && zaw > 0.1f) { scat(m, ", "); scat(m, vg_itoa(n, (char[8]){0})); scat(m, n > 1 ? " NOTES" : " NOTE"); } s = m; if (SONG.trk[zt].engine == E_BASS) { ztx(s, 240, ZY + 4, VG_SMALL, 0xD8D0E8, 1); return; } } z_keep(ZX + 5, ZY + 2, (float)vg_text_width(s, VG_SMALL) + 4, 16); ztx(s, ZX + 7, ZY + 4, VG_SMALL, 0xC8C0D8, 0); }
static void z_tags(void)
{
  int zh0 = ZHC; ZHC = 150;
  for (int i = 0; i < ztn; i++) { zc(ZTG[i].x, ZTG[i].y, 4.2f, Z_DARK); zc(ZTG[i].x, ZTG[i].y, 3, KC[ZTG[i].k]); }
  int bx[8], by[8], bw[8], bh[8], bn = 0; for (int i = 0; i < zkn; i++) { bx[bn] = ZKP[i][0]; by[bn] = ZKP[i][1]; bw[bn] = ZKP[i][2]; bh[bn++] = ZKP[i][3]; } zkn = 0;
  for (int k = 0; k < 4; k++) { int has = 0; for (int i = 0; i < ztn; i++) has |= ZTG[i].k == k; if (!has && ztn < 12 && cur_bank(0)->c[k].name && KHOT[k] > 0.02f && cur_bank(0)->c[k].kind != 0) { ZTG[ztn].k = k; ZTG[ztn].l = 0; ZTG[ztn].x = ZX + 50 + (float)k * 115; ZTG[ztn++].y = ZY + (zh0 == ZH ? ZH + 16 : 140); } }      /* a knob with no part of its own moves the sound under the scene */
  for (int i = 0; i < ztn; i++) { int k = ZTG[i].k; float h2 = clampf(KHOT[k] * 2.0f, 0, 1); if (h2 < 0.05f) continue; const ctl *c = &cur_bank(0)->c[k]; char v[24], b2[48]; ctl_text(c, v); scpy(b2, c->name); scat(b2, "  "); scat(b2, v);
    int w = vg_text_width(b2, VG_BOLD) + 14, x = (int)ZTG[i].x + 9, yy = (int)ZTG[i].y - 22; if (x + w > ZX + ZW - 4 || (ZTG[i].l && ZTG[i].x - 9 - (float)w > ZX + 3)) x = (int)ZTG[i].x - 9 - w; if (yy < ZY + 3) yy = (int)ZTG[i].y + 6; int dup = 0; for (int j = 0; j < i; j++) dup |= ZTG[j].k == k; if (dup) continue;
    for (int q = 0, m = 0; q < 12 && m < bn; ) { if (x < bx[m] + bw[m] + 3 && bx[m] < x + w + 3 && yy < by[m] + bh[m] && by[m] < yy + 22) { yy = by[m] + bh[m] > ZY + 128 ? by[m] - 22 : by[m] + bh[m]; if (++q > 6 && yy < ZY) yy = ZY + 3; m = 0; } else m++; } if (bn < 8) { bx[bn] = x; by[bn] = yy; bh[bn] = 22; bw[bn++] = w; }
    zla(ZTG[i].x, ZTG[i].y, (float)x + (x < ZTG[i].x ? (float)w : 0), (float)yy + 10, 2, KC[k], h2); zrra((float)x, (float)yy, (float)w, 20, 7, KC[k], KC[k], h2); if (h2 > 0.45f) vg_text(b2, x + 7, yy + 3, VG_BOLD, Z_DARK, 0); }
}
static float zcurve(float a, float b, float k) { return a + (b - a) * k; }
static int zuni(void) { return 1 + choice(zv[SL_UNI], 7); }
static void z_note(int nt, char *b) { char o[6]; scpy(b, KEY_NAMES[((nt % 12) + 12) % 12]); scat(b, vg_itoa(nt / 12 - 1, o)); }
