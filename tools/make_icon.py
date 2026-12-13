#!/usr/bin/env python3
"""MANTRIS pixel-art logo: drawn pixel by pixel at 320x180, upscaled x3 to 960x540."""
import math, random, sys
from PIL import Image, ImageDraw, ImageFilter, ImageChops

W, H, SCALE = 320, 180, 3
random.seed(7)

PAL = dict(
    ink=(18, 12, 32), night=(30, 18, 54), night2=(44, 26, 78), star=(200, 190, 255),
    ring=(255, 46, 140), ring2=(150, 30, 110),
    g0=(222, 222, 232), g1=(176, 176, 192), g2=(132, 132, 150), g3=(92, 92, 112), g4=(58, 56, 76),
    pink=(246, 140, 176), pink2=(196, 84, 128), mouth=(92, 18, 44), tongue=(236, 96, 128), white=(250, 250, 255),
    m0=(196, 250, 96), m1=(132, 214, 52), m2=(76, 150, 36), m3=(40, 90, 26),
    wing=(170, 240, 200), eye=(24, 40, 20), cyan=(80, 240, 230), cyan2=(40, 150, 190),
)

img = Image.new('RGB', (W, H), PAL['night'])
px = img.load()


def mask():
    return Image.new('L', (W, H), 0)


def paint(m, color, outline=None, dither=None):
    """Fill mask m with color; optional 1px outline outside it; optional checker dither colour."""
    if outline:
        o = ImageChops.subtract(m.filter(ImageFilter.MaxFilter(3)), m)
        img.paste(PAL[outline], (0, 0), o)
    img.paste(PAL[color], (0, 0), m)
    if dither:
        dm = mask(); dp = dm.load(); mp = m.load()
        for y in range(H):
            for x in range(W):
                if mp[x, y] and (x + y) % 2 == 0: dp[x, y] = 255
        img.paste(PAL[dither], (0, 0), dm)


def poly(pts):
    m = mask(); ImageDraw.Draw(m).polygon([(round(x), round(y)) for x, y in pts], fill=255); return m


def ell(x0, y0, x1, y1):
    m = mask(); ImageDraw.Draw(m).ellipse([x0, y0, x1, y1], fill=255); return m


def line(pts, w=1):
    m = mask(); ImageDraw.Draw(m).line([(round(x), round(y)) for x, y in pts], fill=255, width=w); return m


def band(m, y0, y1):
    """Part of mask between rows y0..y1."""
    b = mask(); ImageDraw.Draw(b).rectangle([0, y0, W, y1], fill=255); return ImageChops.multiply(m, b)


def union(*ms):
    r = ms[0]
    for m in ms[1:]: r = ImageChops.lighter(r, m)
    return r


# --- background: dithered vertical gradient and stars
for y in range(H):
    t = y / H
    for x in range(W):
        if t > 0.55 and (x + y) % 2 == 0 and random.random() < (t - 0.55) * 2.2:
            px[x, y] = PAL['night2']
for _ in range(70):
    x, y = random.randrange(W), random.randrange(H)
    px[x, y] = PAL['star'] if random.random() < 0.4 else PAL['night2']
for x, y in [(250, 20), (300, 140), (210, 150), (30, 22), (178, 18)]:
    for dx, dy in [(0, 0), (1, 0), (-1, 0), (0, 1), (0, -1)]: px[x + dx, y + dy] = PAL['star']

# --- badge behind the cat
CX, CY, R = 92, 100, 76
paint(ell(CX - R, CY - R, CX + R, CY + R), 'night2', dither='night')
ring = ImageChops.subtract(ell(CX - R, CY - R, CX + R, CY + R), ell(CX - R + 3, CY - R + 3, CX + R - 3, CY + R - 3))
paint(ring, 'ring')
paint(ImageChops.subtract(ell(CX - R + 3, CY - R + 3, CX + R - 3, CY + R - 3), ell(CX - R + 4, CY - R + 4, CX + R - 4, CY + R - 4)), 'ring2')

# --- cat
ears_o = union(poly([(44, 82), (54, 28), (86, 62)]), poly([(100, 62), (132, 28), (142, 82)]))
head = union(ell(38, 58, 148, 150), poly([(38, 112), (30, 134), (52, 146), (92, 152), (134, 146), (156, 134), (148, 112)]))
paint(union(ears_o, head), 'g2', outline='ink')
paint(band(head, 58, 82), 'g1')                       # top of head lighter
paint(band(ears_o, 20, 52), 'g1')
paint(union(poly([(52, 76), (57, 40), (78, 64)]), poly([(108, 64), (129, 40), (134, 76)])), 'pink', dither='pink2')
# cheek fur tufts
for sx in (1, -1):
    x0 = 92 - sx * 62
    paint(poly([(x0, 120), (x0 - sx * 10, 128), (x0 + sx * 2, 130), (x0 - sx * 8, 138), (x0 + sx * 6, 138)]), 'g2')
# tabby: M on the forehead, side stripes, cheek stripes
paint(line([(80, 86), (83, 70), (92, 79), (101, 70), (104, 86)], 3), 'g4')
for x in (72, 112):
    paint(line([(x, 66), (x + (2 if x > 92 else -2), 78)], 2), 'g4')
paint(line([(92, 62), (92, 70)], 2), 'g4')
for sx in (1, -1):
    for i, y in enumerate((100, 110, 120)):
        xa = 92 - sx * 54; xb = xa + sx * (14 - i * 2)
        paint(line([(xa, y), (xb, y + 2)], 2), 'g4')
    # side-of-head stripes
    paint(line([(92 - sx * 48, 74), (92 - sx * 40, 82)], 2), 'g3')
    paint(line([(92 - sx * 52, 84), (92 - sx * 44, 90)], 2), 'g3')
muzzle = ell(62, 100, 122, 146)
paint(muzzle, 'g0')
paint(band(muzzle, 136, 146), 'g1')
# squeezed eyes > <
paint(line([(62, 88), (72, 94), (62, 100)], 3), 'ink')
paint(line([(122, 88), (112, 94), (122, 100)], 3), 'ink')
# mouth wide open
mouth = ell(72, 108, 112, 148)
paint(mouth, 'mouth', outline='ink')
paint(ImageChops.multiply(ell(76, 128, 108, 152), mouth), 'tongue')
paint(ImageChops.multiply(line([(92, 132), (92, 146)], 1), mouth), 'pink2')
# nose
paint(poly([(87, 101), (97, 101), (92, 106)]), 'pink', outline='ink')
paint(line([(92, 106), (92, 108)], 1), 'ink')
# whiskers
for sx in (1, -1):
    for i, dy in enumerate((-4, 2, 8)):
        x0 = 92 - sx * 30
        paint(line([(x0, 116 + dy // 2), (x0 - sx * 46, 110 + dy * 2)], 1), 'white')

# fangs: upper and lower, clipped to the mouth so they never sit on the lip
inner = mouth
for x in (86, 98):
    paint(ImageChops.multiply(poly([(x - 2, 108), (x + 2, 108), (x, 115)]), inner), 'white')
for x in (86, 98):
    paint(ImageChops.multiply(poly([(x - 2, 150), (x + 2, 150), (x, 142)]), inner), 'white')

# --- mantis, flying out of the mouth up and to the right
ux, uy = math.cos(-0.72), math.sin(-0.72)      # body axis
vx, vy = -uy, ux                                # perpendicular (points down-right)


def P(base, a, b):
    return (base[0] + ux * a + vx * b, base[1] + uy * a + vy * b)


tail = (93, 134)
waist = P(tail, 38, 0)
neck = P(waist, 44, 0)
# back legs (two pairs), drawn first so the body sits on top
legs = [
    [P(waist, -2, 3), P(waist, 6, 18), P(waist, -6, 32)],
    [P(waist, -10, 4), P(waist, -12, 20), P(waist, -26, 30)],
    [P(waist, -2, -3), P(waist, 4, -9), P(waist, 0, -13)],
    [P(waist, -10, -4), P(waist, -6, -16), P(waist, -16, -22)],
]
for lg in legs:
    paint(line(lg, 2), 'm2', outline='ink')
    paint(line([lg[-1], P(lg[-1], -3, 0)], 1), 'm3')
# wings, half open, translucent
wings = union(poly([waist, P(waist, -30, 12), P(waist, -40, 6), P(waist, -10, 2)]),
              poly([waist, P(waist, -30, -12), P(waist, -40, -6), P(waist, -10, -2)]))
paint(wings, 'wing', outline='m3', dither='m1')
# abdomen: segmented, tapering into the mouth
abd = mask(); da = ImageDraw.Draw(abd)
for i in range(9):
    t = i / 8
    c = P(tail, 38 * t, 0); r = 3 + 3.5 * math.sin(math.pi * (0.25 + 0.6 * t))
    da.ellipse([c[0] - r, c[1] - r, c[0] + r, c[1] + r], fill=255)
paint(abd, 'm1', outline='ink')
for i in range(1, 7):
    c = P(tail, 38 * i / 7, 0)
    paint(line([P(c, 0, -5), P(c, 0, 5)], 1), 'm2')
paint(ImageChops.multiply(line([P(tail, 4, -2), P(waist, -2, -3)], 1), abd), 'm0')
# long thorax
paint(line([waist, neck], 5), 'm1', outline='ink')
paint(line([P(waist, 2, -1), P(neck, -2, -1)], 1), 'm0')
# head: wide triangle with bulging eyes
hb = P(neck, 3, 0)
e1, e2 = P(neck, 12, -8), P(neck, 12, 8)
paint(poly([hb, e1, P(neck, 16, 0), e2]), 'm1', outline='ink')
for e in (e1, e2):
    paint(ell(e[0] - 3, e[1] - 3, e[0] + 3, e[1] + 3), 'eye', outline='ink')
    px[round(e[0]) - 1, round(e[1]) - 1] = PAL['white']
paint(poly([P(neck, 16, -2), P(neck, 20, 0), P(neck, 16, 2)]), 'm2')   # mandibles
# antennae
for s in (-1, 1):
    a0 = P(neck, 14, s * 4)
    paint(line([a0, P(neck, 30, s * 9), P(neck, 44, s * 6)], 1), 'm0')
# raptorial forelegs, folded with spikes (the classic mantis pose)
for s, k in ((1, 0), (-1, 1)):
    sh = P(neck, -6, s * 2)
    knee = P(neck, 6, s * 13)
    claw = P(neck, -4 - k * 2, s * 18)
    paint(line([sh, knee], 3), 'm1', outline='ink')
    paint(line([knee, claw], 2), 'm1', outline='ink')
    for t in (0.35, 0.6, 0.85):
        b = (sh[0] + (knee[0] - sh[0]) * t, sh[1] + (knee[1] - sh[1]) * t)
        paint(line([b, P(b, -2, s * 3)], 1), 'm3')
    paint(line([claw, P(claw, 3, s * 2)], 1), 'm3')


# --- spit and speed lines
for a, d in [(0.2, 10), (-0.4, 14), (0.6, 18), (-1.0, 22), (0.0, 26)]:
    c = P(tail, d, a * 14)
    px[round(c[0]), round(c[1])] = PAL['cyan']
for x, y in [(118, 140), (124, 146), (128, 136), (112, 152), (134, 150)]:
    for dx, dy in [(0, 0), (1, 0), (0, 1), (1, 1)]: px[x + dx, y + dy] = PAL['cyan']
    px[x, y] = PAL['white']
for off in (-14, 14, 0):
    a = P(neck, -30, off + 20); b = P(a, -14, 0)
    paint(line([a, b], 1), 'cyan2')

# --- pixel font
F = {
    'M': ["10001", "11011", "10101", "10101", "10001", "10001", "10001"],
    'A': ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    'N': ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
    'T': ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    'R': ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    'I': ["111", "010", "010", "010", "010", "010", "111"],
    'S': ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    'G': ["01111", "10000", "10000", "10011", "10001", "10001", "01110"],
    'O': ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    'V': ["10001", "10001", "10001", "10001", "01010", "01010", "00100"],
    'E': ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    'B': ["11110", "10001", "10001", "11110", "10001", "10001", "11110"],
    'X': ["10001", "10001", "01010", "00100", "01010", "10001", "10001"],
    'F': ["11111", "10000", "10000", "11110", "10000", "10000", "10000"],
    ' ': ["000", "000", "000", "000", "000", "000", "000"],
}


def text_mask(s, x, y, sc, gap):
    m = mask(); d = ImageDraw.Draw(m)
    for ch in s:
        g = F[ch]
        for r, row in enumerate(g):
            for c, bit in enumerate(row):
                if bit == '1': d.rectangle([x + c * sc, y + r * sc, x + c * sc + sc - 1, y + r * sc + sc - 1], fill=255)
        x += len(g[0]) * sc + gap
    return m, x - gap


def text_w(s, sc, gap):
    return sum(len(F[c][0]) * sc + gap for c in s) - gap


title = 'MANTRIS'
sc = 3; tw = text_w(title, sc, 2); tx = 258 - tw // 2; ty = 56
sh_m, _ = text_mask(title, tx + 2, ty + 2, sc, 2)
paint(sh_m, 'cyan2', outline='ink')
tm, _ = text_mask(title, tx, ty, sc, 2)
paint(tm, 'ring', outline='ink')
paint(band(tm, ty, ty + sc - 1), 'pink')
paint(band(tm, ty + sc * 5, ty + sc * 7), 'ring2')
sub = 'GROOVEBOX FOR VIBE'
sw = text_w(sub, 1, 1); sx0 = 258 - sw // 2
sm, _ = text_mask(sub, sx0, 92, 1, 1)
paint(sm, 'cyan')
paint(line([(tx, 84), (tx + tw, 84)], 1), 'ring2')
paint(line([(tx, 104), (tx + tw, 104)], 1), 'ring2')

out = sys.argv[1] if len(sys.argv) > 1 else 'logo-pixel.png'
img.resize((W * SCALE, H * SCALE), Image.NEAREST).save(out)
img.save(out.replace('.png', '-1x.png'))
print(out)
