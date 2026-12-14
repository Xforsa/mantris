#!/usr/bin/env python3
"""MANTRIS logo: a neon tarot card, the cat and the mantis side by side under the moon.

One set of lines makes every picture: firmware/mantris/icon.png, docs/card.png, site/media/logo.png and the icons,
and firmware/mantris/logo_lines.h, which the start screen draws on the device."""
import math, os
from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageChops

os.chdir(os.path.join(os.path.dirname(__file__), '..'))
BG, CARD = (11, 8, 24), (20, 12, 42)
PINK, CYAN, LIME, VIOLET = (255, 46, 140), (80, 240, 230), (196, 250, 96), (122, 60, 255)

# ---- shapes: polylines in card space (the card is 340 x 422, its corner at 0,0) -----------------------------------------
LINES = []      # (points, colour, width, closed)
DOTS = []       # (x, y, r, colour)
FILLS = []      # (points, colour): closed shapes drawn filled


def quad(p0, p1, p2, n=10):
    return [((1-t)**2*p0[0] + 2*(1-t)*t*p1[0] + t*t*p2[0], (1-t)**2*p0[1] + 2*(1-t)*t*p1[1] + t*t*p2[1]) for t in (i / n for i in range(n + 1))]


def cubic(p0, p1, p2, p3, n=14):
    return [((1-t)**3*p0[0] + 3*(1-t)**2*t*p1[0] + 3*(1-t)*t*t*p2[0] + t**3*p3[0],
             (1-t)**3*p0[1] + 3*(1-t)**2*t*p1[1] + 3*(1-t)*t*t*p2[1] + t**3*p3[1]) for t in (i / n for i in range(n + 1))]


def arc(cx, cy, r, a0, a1, n=24):
    return [(cx + r * math.cos(a0 + (a1 - a0) * i / n), cy + r * math.sin(a0 + (a1 - a0) * i / n)) for i in range(n + 1)]


def rrect(x, y, w, h, r):
    p = []
    for cx, cy, a in [(x + w - r, y + r, -math.pi / 2), (x + w - r, y + h - r, 0), (x + r, y + h - r, math.pi / 2), (x + r, y + r, math.pi)]:
        p += arc(cx, cy, r, a, a + math.pi / 2, 6)
    return p


def line(pts, c, w, closed=False): LINES.append(([(round(x, 1), round(y, 1)) for x, y in pts], c, w, closed))


def local(x, y, sx, sy):
    return lambda pts: [(x + sx * a, y + sy * b) for a, b in pts]


# the card
line(rrect(0, 0, 340, 422, 14), PINK, 4, True)
line(rrect(14, 14, 312, 394, 8), PINK, 1.6, True)
for cx, cy, dx, dy in [(14, 14, 1, 1), (326, 14, -1, 1), (14, 408, 1, -1), (326, 408, -1, -1)]:
    line(quad((cx, cy + dy * 26), (cx + dx * 4, cy + dy * 4), (cx + dx * 26, cy), 6), PINK, 1.6)
    DOTS.append((cx + dx * 10, cy + dy * 10, 2.8, PINK))
# the moon in its ring of rays
SX, SY, SR = 170, 104, 46
line(arc(SX, SY, SR, 0, 2 * math.pi, 40), CYAN, 2, True)
for i in range(16):
    a = i * math.pi / 8; r2 = SR + (26 if i % 2 else 18)
    line([(SX + (SR + 10) * math.cos(a), SY + (SR + 10) * math.sin(a)), (SX + r2 * math.cos(a), SY + r2 * math.sin(a))], CYAN, 2)
def crescent(c1, r1, c2, r2, n=180):
    """The part of disc 1 outside disc 2, as one closed outline."""
    def run(c, r, keep):
        a = [i * 2 * math.pi / n for i in range(n)]; ok = [keep(c[0] + r * math.cos(t), c[1] + r * math.sin(t)) for t in a]
        s0 = next(i for i in range(n) if ok[i] and not ok[i - 1])
        out = []; i = s0
        while ok[i % n]: t = a[i % n]; out.append((c[0] + r * math.cos(t), c[1] + r * math.sin(t))); i += 1
        return out[::3] + [out[-1]]
    o = run(c1, r1, lambda x, y: (x - c2[0]) ** 2 + (y - c2[1]) ** 2 > r2 * r2)
    b = run(c2, r2, lambda x, y: (x - c1[0]) ** 2 + (y - c1[1]) ** 2 < r1 * r1)
    global MOON_OUTER
    MOON_OUTER = len(o)
    return o + b[::-1]


moon = crescent((SX - 3, SY + 1), 24, (SX + 9, SY - 9), 20)
FILLS.append((moon, LIME))
# the ground
line(quad((38, 304), (170, 292), (302, 304), 12), VIOLET, 2)
# the cat, sitting, side view, looking right at the mantis
cat = local(126, 302, 64, 64)
line(cat(cubic((-0.62, 0), (-0.8, -0.5), (-0.62, -1.02), (-0.2, -1.2)) + cubic((-0.2, -1.2), (0.02, -1.3), (0.12, -1.26), (0.1, -1.18), 4)), PINK, 4.5)
line(cat(cubic((0.36, -1.2), (0.36, -0.8), (0.3, -0.5), (0.34, -0.3), 8) + cubic((0.34, -0.3), (0.38, -0.16), (0.46, -0.06), (0.44, 0), 4) + [(-0.62, 0)]), PINK, 4.5)
head = [(0.0, -1.62), (0.04, -2.0), (0.22, -1.79)] + quad((0.22, -1.79), (0.3, -1.8), (0.36, -1.78), 3)[1:] + [(0.46, -2.0), (0.5, -1.6)] \
    + quad((0.5, -1.6), (0.66, -1.42), (0.56, -1.28), 5)[1:] + quad((0.56, -1.28), (0.4, -1.12), (0.2, -1.13), 5)[1:] \
    + quad((0.2, -1.13), (-0.12, -1.16), (-0.1, -1.45), 6)[1:] + quad((-0.1, -1.45), (-0.1, -1.56), (0.0, -1.62), 3)[1:]
line(cat(head), PINK, 4.5, True)
line(cat(cubic((-0.6, -0.06), (-1.05, 0), (-1.15, -0.42), (-0.92, -0.72))), PINK, 4.5)
line(cat(quad((0.3, -1.48), (0.36, -1.54), (0.42, -1.48), 4)), PINK, 4.5)
for a, b in [((-0.45, -0.85), (-0.25, -0.8)), ((-0.55, -0.6), (-0.32, -0.56)), ((-0.6, -0.35), (-0.38, -0.32))]:
    line(cat([a, b]), PINK, 4.5)
# the mantis, side view, looking left at the cat
MS = 47
man = local(228, 302, MS, MS)
k = 4 / MS
for p in [[(0.1, -0.74), (0.3, -0.38), (0.42, 0)], [(0.05, -0.8), (-0.15, -0.42), (-0.22, 0)],
          [(0.12, -0.72), (0.45, -0.4), (0.66, 0)], [(0, -0.82), (-0.3, -0.45), (-0.4, 0)]]:
    line(man(p), CYAN, 4)
ra = math.radians(18)
ab = [(0.58 + 0.62 * math.cos(t) * math.cos(ra) - 0.17 * math.sin(t) * math.sin(ra), -0.66 + 0.62 * math.cos(t) * math.sin(ra) + 0.17 * math.sin(t) * math.cos(ra))
      for t in (i * 2 * math.pi / 28 for i in range(28))]
line(man(ab), CYAN, 4, True)
line(man(quad((0.05, -0.8), (0.6, -0.82), (1.05, -0.5), 10)), CYAN, 2.8)
line(man([(0.04, -0.78), (-0.12, -1.5)]), CYAN, 5.6)
line(man([(-0.1, -1.38), (-0.44, -1.1), (-0.36, -1.52)]), CYAN, 4.6)
line(man(quad((-0.2, -1.7), (-0.3, -2.1), (-0.55, -2.25), 8)), CYAN, 2)
line(man(quad((-0.12, -1.72), (-0.12, -2.15), (-0.3, -2.35), 8)), CYAN, 2)
line(man([(-0.36, -1.6), (-0.02, -1.76), (-0.1, -1.46)]), CYAN, 4, True)
DOTS.append((228 - 0.31 * MS, 302 - 1.65 * MS, 3.5, CYAN))

TEXT = [('MANTRIS', 170, 354, 40, 6, LIME, 'outline'), ('GROOVEBOX FOR VIBE', 170, 382, 12, 5, CYAN, 'fill'), ('XI', 170, 38, 18, 0, PINK, 'fill')]   # text, centre x, baseline, size, spacing


# ---- pictures --------------------------------------------------------------------------------------------------------------
FONT = '/System/Library/Fonts/Supplemental/Futura.ttc'


def draw_text(d, t, cx, base, size, spacing, col, mode, S):
    f = ImageFont.truetype(FONT, int(size * S), index=0)
    w = sum(f.getlength(ch) for ch in t) + spacing * S * (len(t) - 1)
    x = cx * S - w / 2; asc = f.getmetrics()[0]
    for ch in t:
        if mode == 'outline': d.text((x, base * S - asc), ch, font=f, fill=(0, 0, 0, 0), stroke_width=max(1, int(1.2 * S)), stroke_fill=col + (255,))
        else: d.text((x, base * S - asc), ch, font=f, fill=col + (255,))
        x += f.getlength(ch) + spacing * S


def card_layer(scale, S=4, text=True):
    """The card at `scale`, drawn at S times and brought down: (glow layer, sharp layer) as RGBA."""
    w, h = int(340 * scale * S) + 4, int(422 * scale * S) + 4
    im = Image.new('RGBA', (w, h), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    f = scale * S
    d.rounded_rectangle([0, 0, 340 * f, 422 * f], radius=14 * f, fill=CARD + (255,))
    sharp = Image.new('RGBA', (w, h), (0, 0, 0, 0)); ds = ImageDraw.Draw(sharp)
    for pts, c, wd, closed in LINES:
        p = [(x * f, y * f) for x, y in pts] + ([(pts[0][0] * f, pts[0][1] * f)] if closed else [])
        ds.line(p, fill=c + (255,), width=max(1, round(wd * f)), joint='curve')
        r = wd * f / 2
        for x, y in (p[0], p[-1]): ds.ellipse([x - r, y - r, x + r, y + r], fill=c + (255,))
    for pts, c in FILLS: ds.polygon([(x * f, y * f) for x, y in pts], fill=c + (255,))
    for x, y, r, c in DOTS: ds.ellipse([(x - r) * f, (y - r) * f, (x + r) * f, (y + r) * f], fill=c + (255,))
    if text:
        for t in TEXT: draw_text(ds, *t[:6], t[6], f)
    sharp = sharp.resize((w // S, h // S), Image.LANCZOS); base = im.resize((w // S, h // S), Image.LANCZOS)
    glow = sharp.filter(ImageFilter.GaussianBlur(5 * scale))
    out = base.copy()
    for _ in range(2): out = Image.alpha_composite(out, glow)
    return Image.alpha_composite(out, sharp)


def sky(w, h, seed=7):
    import random
    rnd = random.Random(seed)
    im = Image.new('RGBA', (w, h), BG + (255,)); d = ImageDraw.Draw(im)
    for i in range(int(w * h / 6000)):
        x, y, r = rnd.uniform(0, w), rnd.uniform(0, h), rnd.choice((0.8, 1.1, 1.5))
        d.ellipse([x - r, y - r, x + r, y + r], fill=(200, 190, 255, rnd.randint(70, 170)))
    return im


def put(bg, layer, cx, cy):
    bg.alpha_composite(layer, (int(cx - layer.width / 2), int(cy - layer.height / 2))); return bg


wide = put(sky(960, 540), card_layer(1.2), 480, 270).convert('RGB')
wide.save('firmware/mantris/icon.png', optimize=True)
wide.save('site/media/logo.png', optimize=True)
put(sky(512, 512), card_layer(1.13), 256, 256).convert('RGB').save('docs/card.png', optimize=True)


# the small icons: the cat and the mantis under the moon in a neon square, no words
def icon(n, k):
    S = 8; s = n * S / 340
    im = Image.new('RGBA', (n * S, n * S), BG + (255,)); d = ImageDraw.Draw(im)
    d.rounded_rectangle([3 * s * 3, 3 * s * 3, n * S - 9 * s, n * S - 9 * s], radius=40 * s, outline=PINK + (255,), width=max(1, int(14 * s)))
    keep = [L for L in LINES if (L[1] == PINK and L[2] == 4.5) or (L[1] == CYAN and L[2] != 2 or L[1] == CYAN and len(L[0]) == 9)]
    keep = [L for L in keep if not (L[1] == CYAN and L[2] == 2 and len(L[0]) == 2)]          # no rays
    keep = [L for L in keep if not (L[1] == CYAN and len(L[0]) > 40)]                          # no ring
    for pts, c, wd, closed in keep:
        p = [((x - 165) * k * s + n * S / 2, (y - 236) * k * s + n * S / 2) for x, y in pts]
        if closed: p.append(p[0])
        d.line(p, fill=c + (255,), width=max(1, round(wd * (1.2 + 0.25 * k) * s)), joint='curve')
    # (no moon: at this size it only crowds the two of them)
    im = im.resize((n, n), Image.LANCZOS)
    g = im.filter(ImageFilter.GaussianBlur(max(0.6, n / 60)))
    return Image.alpha_composite(Image.alpha_composite(Image.new('RGBA', (n, n), BG + (255,)), g), im).convert('RGB')


icon(180, 1.2).save('site/media/icon-180.png', optimize=True)
icon(32, 1.25).save('site/media/icon-32.png', optimize=True)

# ---- the lines for the device ------------------------------------------------------------------------------------------------
hx = lambda c: '0x%02X%02X%02X' % c
pts, idx = [], []
for p, c, wd, closed in LINES:
    idx.append(f'{{{len(pts) // 2}, {len(p)}, {hx(c)}, {wd:.2f}f, {int(closed)}}}')
    for x, y in p: pts += [x, y]
fill = []
for p, c in FILLS:
    for x, y in p: fill += [x, y]
with open('firmware/mantris/logo_lines.h', 'w') as f:
    f.write('/* MANTRIS - the logo card as lines, made by tools/make_logo.py. Card space: 340 x 422. MIT License. */\n')
    f.write('typedef struct { short at, n; unsigned col; float w; char closed; } logo_line;\n')
    f.write(f'static const float LOGO_PT[{len(pts)}] = {{' + ','.join(f'{v:g}' for v in pts) + '};\n')
    f.write(f'static const logo_line LOGO_LN[{len(idx)}] = {{' + ','.join(idx) + '};\n')
    f.write(f'static const float LOGO_MOON[{len(fill)}] = {{' + ','.join(f'{v:g}' for v in fill) + '};\n')
    f.write(f'#define LOGO_MOON_OUTER {MOON_OUTER}\n')
    f.write(f'static const float LOGO_DOT[{len(DOTS) * 3}] = {{' + ','.join(f'{x:g},{y:g},{r:g}' for x, y, r, c in DOTS) + '};\n')
    f.write('static const unsigned LOGO_DOTC[%d] = {%s};\n' % (len(DOTS), ','.join(hx(c) for *_, c in DOTS)))
print('logo: icon.png, card.png, site media, logo_lines.h', len(LINES), 'lines', len(pts) // 2, 'points')
