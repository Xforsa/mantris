#!/usr/bin/env python3
"""The demo projects: written here as bars, checked (every part exactly as long as its clip, at most eight pitches per
melodic clip), printed as C into firmware/mantris/demos.inc. Run: python3 tools/demos.py"""
import os, sys

SCALES = {'MAJOR': (0, [0, 2, 4, 5, 7, 9, 11]), 'MINOR': (1, [0, 2, 3, 5, 7, 8, 10]),
          'PHRYGIAN': (2, [0, 1, 3, 5, 7, 8, 10]), 'HARM MINOR': (7, [0, 2, 3, 5, 7, 8, 11]),
          'PHRYG DOM': (9, [0, 1, 4, 5, 7, 8, 10]), 'DOUBLE HARM': (10, [0, 1, 4, 5, 7, 8, 11]),
          'HUNGARIAN': (11, [0, 2, 3, 6, 7, 8, 11]), 'DORIAN': (3, [0, 2, 3, 5, 7, 9, 10]),
          'LYDIAN': (4, [0, 2, 4, 6, 7, 9, 11]), 'MIXOLYDIAN': (5, [0, 2, 4, 5, 7, 9, 10]), 'PENTA MINOR': (13, [0, 3, 5, 7, 10]),
          'HIRAJOSHI': (17, [0, 2, 3, 7, 8]), 'BLUES': (14, [0, 3, 5, 6, 7, 10])}
METER_16 = [16, 12, 20, 14, 12, 28, 18]
RATES = {'32': 'RT_32', '16T': 'RT_16T', '16': 'RT_16', '8T': 'RT_8T', '8': 'RT_8', '4': 'RT_4', '2': 'RT_2', '1': 'RT_1'}
ENG = {'DRUM': 'E_DRUM', 'BASS': 'E_BASS', 'WAVE': 'E_WAVE', 'SAW7': 'E_SAW7', 'FM4': 'E_FM4', 'VOICE': 'E_VOICE',
       'PLUCK': 'E_PLUCK', 'PAD': 'E_PAD', 'GRAIN': 'E_GRAIN', 'OBJ': 'E_OBJ', 'SWARM': 'E_SWARM', 'ORBIT': 'E_ORBIT',
       'RAIN': 'E_RAIN', 'INSECT': 'E_INSECT', 'BOW': 'E_BOW', 'BLOW': 'E_BLOW', 'CHAOS': 'E_CHAOS', 'BYTE': 'E_BYTE',
       'KEYS': 'E_KEYS', 'ORGAN': 'E_ORGAN', 'STRINGS': 'E_STRINGS', 'CHIP': 'E_CHIP', 'METAL': 'E_METAL', 'CHOP': 'E_CHOP',
       'CANVAS': 'E_CANVAS', 'COMPASS': 'E_COMPASS'}
DIRS = {'FWD': 'DIR_FWD', 'BACK': 'DIR_BACK', 'PING': 'DIR_PING', 'RAND': 'DIR_RAND', 'PEND': 'DIR_PEND', 'WALK': 'DIR_WALK'}
# the scenes every demo runs through, and their length in bars
INTRO, GROOVE, BUILD, DROP, BREAK, BUILD2, DROP2, TWIST = range(8)
BARS = [8, 8, 8, 16, 8, 8, 16, 8]
TRICK = {'.': 1, 'F': 2, 'A': 3, 'D': 4, 'S': 5, 'L': 6, 'U': 7, 'T': 8, 'W': 9, '1': 10, '2': 11, '3': 12, '4': 13,
         'l': 14, 'h': 15, 'R': 16, 'P': 17, 'B': 18}


def steps(s):
    return len(s.replace('^', ''))


def deg_of(ch):
    return ord(ch) - 48 if ch.isdigit() else 10 + ord(ch) - 97


def deg_ch(d):
    return chr(48 + d) if d < 10 else chr(97 + d - 10)


BAD = []


def bars(*b):
    for i, x in enumerate(b):
        if steps(x) != 16: BAD.append('bar %d "%s": %d steps' % (i + 1, x, steps(x)))
    return ''.join(b)


class Demo:
    def __init__(s, fn, title, bpm, key, scale, swing=0.0, bars=None, meter=0, tune=0, loop=1):
        s.fn, s.title, s.bpm, s.key, s.scale = fn, title, bpm, key, scale
        s.bars, s.meter, s.tune, s.loop = (bars or BARS), meter, tune, loop
        s.custom = bars is not None
        s.bpb = METER_16[meter]
        s.sc, s.iv = SCALES[scale]
        s.swing = swing
        s.out = []
        s.roles = ''
        s.lv = {}
        s.levels = LEVELS.get(fn, {})
        s.err = []

    def len(s, c):
        """a scene's clip: the whole scene, or the longest whole number of bars that fits 128 steps and divides it"""
        n = s.bars[c]
        if n * s.bpb <= 128: return n * s.bpb
        k = max(k for k in range(1, n + 1) if n % k == 0 and k * s.bpb <= 128)
        return k * s.bpb

    def bar(s, *b):
        for i, x in enumerate(b):
            if steps(x) != s.bpb: s.err.append('%s bar %d "%s": %d steps, wants %d' % (s.title, i + 1, x, steps(x), s.bpb))
        return ''.join(b)

    def slices(s, t, c, rows, rate='16'):
        """a CHOP track: rows = {slice: pattern}, the note picks the slice"""
        for r, (k, pat) in enumerate(sorted(rows.items())):
            if rate == '16': s.check('slices %d/%d' % (t, c), len(pat), s.len(c))
            s.c('row_set(%d, %d, %d, %d, %s, "%s")' % (t, c, r, 48 + k, RATES[rate], pat))

    def dir(s, t, c, r, d):
        s.c('{ row_t *w = &SONG.clip[%d][%d].row[%d]; w->a = r_pack_a(R_LEN(*w), R_RATE(*w), %s, R_SWING(*w)); }' % (t, c, r, DIRS[d]))

    def c(s, line):
        s.out.append('  ' + line + ';')

    def check(s, what, st, n):
        if st != n:
            s.err.append('%s %s: %d steps, wants %d' % (s.title, what, st, n))

    # tracks
    def kit(s, t, k, lvl, name, pan=0.0):
        if t: lvl = s.levels.get(str(t), lvl)
        s.lv[t] = lvl
        s.c('kit(%d, %d, %.2ff, "%s")' % (t, k, lvl, name))
        if pan: s.c('SONG.trk[%d].pan = %.2ff' % (t, pan))

    def tk(s, t, eng, pre, lvl, dly, rev, name, pan=0.0):
        lvl = s.levels.get(str(t), lvl)
        s.lv[t] = lvl
        s.c('tk(%d, %s, %d, %.2ff, %.2ff, %.2ff, "%s")' % (t, ENG[eng], pre, lvl, dly, rev, name))
        x = s.levels.get(str(t) + 'x')
        if x: s.c('{ float *v = &SONG.trk[%d].p[SL_LEVEL]; *v = clampf((*v > 0 ? *v : 0.5f) + %.3ff, 0, 1); }' % (t, x))
        if pan: s.c('SONG.trk[%d].pan = %.2ff' % (t, pan))

    def p(s, t, slot, v):
        s.c('SONG.trk[%d].p[%s] = %.3ff' % (t, slot, v))

    def fx(s, t, slot, typ, a, b, c, d):
        s.c('fx_set(%d, %d, %s, %.2ff, %.2ff, %.2ff, %.2ff)' % (t, slot, typ, a, b, c, d))

    def master(s, k, v):
        s.c('SONG.master[%s] = %.3ff' % (k, v))

    # clips
    def drum(s, t, c, r, pat, rate='16'):
        if rate == '16': s.check('drum %d/%d/%d' % (t, c, r), len(pat), s.len(c))
        s.c('row_set(%d, %d, %d, 0, %s, "%s")' % (t, c, r, RATES[rate], pat))

    def mel(s, t, c, base, pat, rate='16', n=None):
        st = steps(pat)
        want = n if n is not None else (s.len(c) if rate == '16' else st)
        s.check('mel %d/%d' % (t, c), st, want)
        ds = {ch for ch in pat if ch not in '.-^'}
        if len(ds) > 8: s.err.append('%s mel %d/%d: %d pitches' % (s.title, t, c, len(ds)))
        s.c('mel_clip(%d, %d, %d, %d, %d, %s, "%s")' % (t, c, base, s.sc, s.key, RATES[rate], pat))

    def chords(s, t, c, base, prog, rate='1', voicing=(0, 2, 4)):
        """held chords, one per bar (or per step of rate): prog is a degree string, '-' holds"""
        for vc in (voicing, (0, 2), (0,)):
            notes = s._chord_rows(prog, vc)
            if len(notes) <= 8: break
        s._chord_emit(t, c, base, prog, rate, notes)

    def _chord_rows(s, prog, voicing):
        notes = {}
        for j, ch in enumerate(prog):
            if ch in '.-': continue
            for v in voicing:
                d = deg_of(ch) + v
                notes.setdefault(d, []).append(j)
        return notes

    def _chord_emit(s, t, c, base, prog, rate, notes):
        for r, (d, js) in enumerate(sorted(notes.items())):
            row = ['.'] * len(prog)
            for j in js:
                row[j] = 'x'
                k = j + 1
                while k < len(prog) and prog[k] == '-':
                    row[k] = '-'; k += 1
            s.c('row_set(%d, %d, %d, %d, %s, "%s")' % (t, c, r, s.note(d, base), RATES[rate], ''.join(row)))

    def note(s, d, base):
        n = len(s.iv); o = d // n
        return base - base % 12 + s.key + o * 12 + s.iv[d % n]

    def roll(s, t, c, base, degs, pat='.xxx.xxx.xxx.xxx', last=None):
        """a bass line: pat per bar, x = the bar's degree, o = its octave, n = a step below"""
        out = ''
        for i, ch in enumerate(degs):
            d = deg_of(ch); p = last if (last and i == len(degs) - 1) else pat
            for q in p:
                if q == 'x': out += ch
                elif q == 'o': out += deg_ch(d + 7)
                elif q == 'n': out += deg_ch(max(0, d - 1)) if d else deg_ch(d + 6)
                elif q == 'u': out += deg_ch(d + 1)
                else: out += q
        s.mel(t, c, base, out)

    def lane(s, t, c, k, slot, a, b, curve=1):
        s.c('aut_ramp(%d, %d, %d, %s, %.2ff, %.2ff, %d, %d)' % (t, c, k, slot, a, b, s.len(c), curve))

    def wave(s, t, c, k, slot, a, b, period):
        s.c('aut_wave(%d, %d, %d, %s, %.2ff, %.2ff, %d, %d)' % (t, c, k, slot, a, b, period, s.len(c)))

    def tricks(s, t, c, pat):
        """the tricks lane on lane 1: . none, F freeze, A freeze all, D dive, S stutter, L alt, U up, T talk, W down,
        1-4 gates, l low pass, h high pass, R reverse, P tape stop, B build"""
        n = s.len(c)
        s.check('tricks %d/%d' % (t, c), len(pat), n)
        codes = ','.join(str(TRICK[ch]) for ch in pat)
        s.c('{ static const uint8_t L[%d] = { %s }; tricks_lane(%d, %d, L, %d); }' % (len(pat), codes, t, c, len(pat)))

    def mind(s, length, degs, colour, fol):
        s.c('mind_chords(%d, "%s", %s, "%s")' % (length, degs, colour, fol))

    def emit(s):
        h = '/* %s: %s %s, %d */\nstatic void %s(void)\n{\n  song_base(%d, %d, %d);\n  SONG.swing = %.2ff;\n' % (
            s.title, ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'][s.key], s.scale.lower(), s.bpm,
            s.fn, s.bpm, s.key, s.sc, s.swing)
        if s.meter: h += '  SONG_METER = %d;\n' % s.meter
        if s.tune: h += '  SONG_TUNE = %d;\n' % s.tune
        arr = '  arrange();\n' if not s.custom else '  { static const int B[%d] = { %s }; arrange_n(B, %d, %d); }\n' % (
            len(s.bars), ', '.join(str(x) for x in s.bars), len(s.bars), s.loop)
        return h + '\n'.join(s.out) + '\n' + arr + '}\n'


# ---- drums: the same skeleton, a flavour each -------------------------------------------------------------------
def R(p, n):
    return p * n


FILLS = ['X...X...X.X.X.4.', 'X...X...X...X.X2', 'X...X...XX.XX.X.', 'X...X...X...3.3.', 'X..XX...X.X.X...',
         'X...X.X.X.X.X2X2', 'X...X...X..X..X.', 'X...X...X...XXXX']
OHAT = ['..x...x...x...x.', '..x...x...x...xx', '..X...x...X...x.', '..x..xx...x..x.x', '..x...x.o.x...x.',
        '..xo..x...xo..x.', '..x...X...x...X.', '.ox..ox..ox..ox.']
CHAT = ['o.oo', 'oo.o', 'o.o.', 'xooo', '.oo.', 'o.oo', 'oooo', 'o..o']
PERC = ['......x.......x.', '...x......x..x..', '.x....x..x....x.', '......x...x...x.', '...x..x.......xx',
        '.......x.x....x.', '..x.....x.x.....', '....x......x.x..']


def drums(d, t, fl, clap=True, snare_roll=1, twist_hat='8T'):
    """the whole arrangement for a drum track; fl picks the flavour, snare_roll the build's roll row"""
    f = fl % 8
    # INTRO: the kick alone, the hats come in
    d.drum(t, INTRO, 0, R('X...', 28) + FILLS[f])
    d.drum(t, INTRO, 3, R('.' * 16, 4) + R(OHAT[f], 4))
    d.drum(t, INTRO, 7, 'X' + '.' * 127)
    # GROOVE
    d.drum(t, GROOVE, 0, R('X...', 28) + FILLS[(f + 1) % 8])
    d.drum(t, GROOVE, 3, R(OHAT[f], 8))
    d.drum(t, GROOVE, 2, R(CHAT[f], 32))
    d.drum(t, GROOVE, 6, R('.' * 16, 4) + R(PERC[f], 4))
    # BUILD: the kick thins out, the roll speeds up
    roll = 'o...' * 8 + 'x.x.' * 8 + 'xxxx' * 8 + '2222' * 4 + '4444' * 3 + '....'
    d.drum(t, BUILD, 0, R('X...', 24) + 'X.......X.......' + '.' * 16)
    d.drum(t, BUILD, snare_roll, roll)
    d.drum(t, BUILD, 3, R(OHAT[f], 4) + '.' * 64)
    d.drum(t, BUILD, 7, 'X' + '.' * 127)
    # DROP
    d.drum(t, DROP, 0, R('X...', 28) + FILLS[(f + 2) % 8])
    d.drum(t, DROP, 3, R(OHAT[f], 8))
    d.drum(t, DROP, 2, R(CHAT[(f + 1) % 8], 32))
    if clap: d.drum(t, DROP, 4, R('....X.......X...', 8))
    d.drum(t, DROP, 6, R(PERC[f], 8))
    d.drum(t, DROP, 7, 'X' + '.' * 127)
    # BREAK: no kick, perc and a short roll into the build
    d.drum(t, BREAK, 6, R(PERC[(f + 3) % 8].replace('x', 'o'), 7) + '................')
    d.drum(t, BREAK, 2, R('.' * 16, 4) + R('....o.......o...', 3) + 'o.o.o.o.xxxx2222')
    d.drum(t, BREAK, 7, 'X' + '.' * 127)
    # BUILD2: faster from the start
    roll2 = 'x.x.' * 8 + 'xxxx' * 12 + '2222' * 8 + '4444' * 3 + '....'
    d.drum(t, BUILD2, 0, R('X...', 28) + '.' * 16)
    d.drum(t, BUILD2, snare_roll, roll2)
    d.drum(t, BUILD2, 2, R(CHAT[f], 16) + '.' * 64)
    # DROP2: everything, the hats doubled at the turns
    d.drum(t, DROP2, 0, R('X...', 12) + FILLS[(f + 3) % 8] + R('X...', 12) + FILLS[(f + 4) % 8])
    d.drum(t, DROP2, 3, R(OHAT[(f + 1) % 8], 8))
    d.drum(t, DROP2, 2, R(R(CHAT[(f + 2) % 8], 3) + '2222', 8))
    if clap: d.drum(t, DROP2, 4, R('....X.......X...', 7) + '....X.......X.X2')
    d.drum(t, DROP2, 6, R(PERC[(f + 1) % 8], 8))
    d.drum(t, DROP2, 7, 'X' + '.' * 127)
    # TWIST: half time
    d.drum(t, TWIST, 0, R('X.........X.....', 7) + 'X.........X.X.X.')
    d.drum(t, TWIST, 1, R('........X.......', 7) + '........X...2222')
    d.drum(t, TWIST, 3, 'x.xx.x', '8T') if twist_hat == '8T' else d.drum(t, TWIST, 3, R('..x.', 32))
    d.drum(t, TWIST, 7, 'X' + '.' * 127)


import json
LEVELS = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'demo_levels.json'))) \
    if os.path.exists(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'demo_levels.json')) else {}
DEMOS = []

# =================================================================================================================
# 1. ELECTRIC MONK: E phrygian dominant, 145. A rolling bass, a snake of a sync lead, a monk who chants and talks,
#    sitar arps, laser zaps, tablas.
d = Demo('demo_monk', 'ELECTRIC MONK', 145, 4, 'PHRYG DOM')
d.roles = 'DBLVlPFK'
d.kit(0, 1, 0.95, 'DRUMS')
d.tk(1, 'BASS', 0, 0.80, 0.0, 0.0, 'ROLLER')
d.tk(2, 'WAVE', 2, 0.42, 0.40, 0.25, 'SNAKE LEAD')
d.tk(3, 'VOICE', 5, 0.50, 0.30, 0.45, 'MONK')
d.tk(4, 'PLUCK', 10, 0.42, 0.45, 0.30, 'SITAR', -0.3)
d.tk(5, 'PAD', 1, 0.38, 0.10, 0.60, 'CLOUD')
d.tk(6, 'FM4', 8, 0.30, 0.50, 0.30, 'ZAPS', 0.35)
d.kit(7, 9, 0.55, 'TABLAS', 0.2)
d.fx(2, 0, 'FX_DIST', 0.35, 0, 0.7, 0.5)
d.fx(4, 0, 'FX_PHASER', 0.3, 0.6, 0.4, 0.4)
d.master('M_DLY_TIME', 0.25)
drums(d, 0, 0)
B = 36
d.roll(1, GROOVE, B, '00000000')
d.lane(1, GROOVE, 0, 'SL_CUT', 0.12, 0.33)
d.roll(1, BUILD, B, '00000055', last='.x.x.x.x........')
d.lane(1, BUILD, 0, 'SL_CUT', 0.33, 0.6, 2)
d.roll(1, DROP, B, '00000000', last='.xxx.xxx.xxo.ooo')
d.roll(1, BUILD2, B, '00000011', last='.xxx.xxx........')
d.roll(1, DROP2, B, '00000000', pat='.^xxx.xxx.^xxx.xxo', last='.xxx.xxx.xxx.uuu')
d.roll(1, TWIST, B, '00000000', pat='x-.x..x.x-.x....')
L = 64
d.mel(2, DROP, L, bars('^7.6.7.5.7.4.7.2.', '^7.6.7.5.4.2.1.0.', '^7.6.7.5.7.4.7.2.', '1.2.4.5.4.2.^1---',
                       '^0.1.2.0.1.2.4.1.', '2.4.5.2.4.5.7.4.', '^5.7.6.5.4.2.1.2.', '^1---0-------....'))
d.mel(2, DROP2, L, bars('^7654765476547652', '1245124512457---', '^7654765476547652', '^5421542154210---',
                        '^0.0.1.0.2.0.4.0.', '^5.0.4.0.2.0.1.0.', '^7.6.5.4.2.1.2.4.', '^7-------7.6.5.4.'))
d.mel(2, BREAK, L, bars('0-------1-------', '2-------1---0---', '4-------5-------', '4---2---1-------',
                        '0-------1-------', '2-------4---5---', '7---------------', '6---5---4---2---'))
d.lane(2, BREAK, 0, 'SL_A_WARP', 0.1, 0.7)
d.mel(3, GROOVE, 52, bars('0-------........', '................', '4-------........', '................',
                          '0-------........', '................', '5-------4-------', '................'))
d.mel(3, DROP, 52, R('^0...0.0...4...2.', 4) + R('^0.0.0...5...4...', 4))
d.mel(3, BREAK, 52, bars('0---------------', '1-------0-------', '0---------------', '2-------1-------',
                         '0---------------', '1-------0-------', '4---------------', '2-------1-------'))
d.mel(3, TWIST, 52, R('^0.....0.....4...', 8))
d.mel(4, GROOVE, 64, R('0.4.7.4.1.4.7.4.', 8))
d.mel(4, BUILD, 64, R('0.4.7.4.1.4.7.4.', 4) + R('0474147401471474', 4))
d.mel(4, BREAK, 64, R('0...4...7...4...', 4) + R('1...4...7...5...', 4))
d.mel(4, DROP2, 76, R('0.4.7.4.1.4.7.4.', 8))
d.chords(5, INTRO, 48, '0---------------'[:8], '1')
d.chords(5, BREAK, 48, '0-5-0-6-', '1')
d.chords(5, BUILD2, 48, '0-5-6-1-', '1')
d.mel(6, DROP, 72, R('..............x.' .replace('x', '0'), 3) + '..........0...0.' + R('..............x.'.replace('x', '4'), 3) + '......0...0.0.0.')
d.mel(6, DROP2, 72, R('......0.......0.', 4) + R('..0.......0...0.', 4))
d.mel(6, TWIST, 72, R('0.......4.......', 8))
d.drum(7, GROOVE, 6, R('..x...x.x..x..x.', 8))
d.drum(7, DROP, 5, R('...x......x...x.', 8))
d.drum(7, DROP, 6, R('..x..x..x...x..x', 8))
d.drum(7, BREAK, 6, R('x..x..x...x..x..', 8))
d.drum(7, DROP2, 6, R('..x..x..x.x.x..x', 8))
d.drum(7, DROP2, 2, R('x..x..x.', 16))
d.tricks(0, DROP, '.' * 60 + 'SSSS' + '.' * 60 + 'PPPP')
d.tricks(0, BUILD, 'B' + '.' * 127)
d.tricks(0, BUILD2, 'B' + '.' * 127)
d.tricks(0, BREAK, '.' * 112 + 'RRRRRRRR' + '....' + 'FFFF')
d.tricks(0, DROP2, '.' * 28 + '1111' + '.' * 28 + 'LLLL' + '.' * 28 + 'SSSS' + '.' * 24 + 'UUUUUUUU')
d.tricks(0, TWIST, '.' * 56 + 'TTTTTTTT' + '.' * 56 + 'DDDDDDDD')
d.mind(1, '0056', 'MC_TRIAD', '.mmmcc..')
DEMOS.append(d)

# =================================================================================================================
# 2. ACID CATHEDRAL: A harmonic minor, 140. Two acid lines answer each other over the roller, an organ blooms out of
#    a swarm, temple bells and a soprano in the break.
d = Demo('demo_cathedral', 'ACID CATHEDRAL', 140, 9, 'HARM MINOR')
d.roles = 'DBAaPFVP'
d.kit(0, 0, 0.95, 'DRUMS')
d.tk(1, 'BASS', 0, 0.78, 0.0, 0.0, 'ROLLER')
d.tk(2, 'BASS', 6, 0.50, 0.35, 0.15, 'ACID ONE', -0.25)
d.tk(3, 'BASS', 2, 0.42, 0.40, 0.20, 'ACID TWO', 0.25)
d.tk(4, 'SWARM', 2, 0.40, 0.10, 0.55, 'ORGAN')
d.tk(5, 'OBJ', 13, 0.35, 0.40, 0.60, 'BELLS')
d.tk(6, 'VOICE', 4, 0.40, 0.35, 0.60, 'SOPRANO')
d.tk(7, 'GRAIN', 0, 0.40, 0.20, 0.60, 'CHOIR')
d.fx(2, 0, 'FX_DIST', 0.45, 1, 0.6, 0.5)
d.fx(3, 0, 'FX_PHASER', 0.4, 0.7, 0.5, 0.5)
d.master('M_DLY_TIME', 0.25)
drums(d, 0, 1)
B = 33
d.roll(1, GROOVE, B, '00000000')
d.roll(1, BUILD, B, '00003344', last='.x.x.x.x........')
d.roll(1, DROP, B, '00003344', last='.xxx.xxx.xxx.ooo')
d.roll(1, BUILD2, B, '55554444', last='.xxx.xxx........')
d.roll(1, DROP2, B, '00003344', pat='.xxx.xxx.xxo.xxx', last='.xxx.xxx.xxx.uuu')
d.roll(1, TWIST, B, '00005544', pat='x-..x-..x-.xx-..')
A1 = '^0.0^7.0.^2.0^3.0.^4.3.^2.0'
d.mel(2, GROOVE, 45, R('^0.0.3.0.^4.0.3.2', 8)[:0] + R('0.0.3.0.4.0.3.2.', 8))
d.wave(2, GROOVE, 0, 'SL_CUT', 0.15, 0.55, 22)
d.mel(2, DROP, 45, '^0.0^7.0.^2.0^3.0.2.' + R('0.0.3.0.4.0.3.2.', 7))
d.wave(2, DROP, 0, 'SL_CUT', 0.2, 0.75, 30)
d.mel(2, DROP2, 45, '^0^07^0^2^03^0^4^32^00703' + R('0703040302070304', 7))
d.wave(2, DROP2, 0, 'SL_RES', 0.4, 0.9, 18)
d.mel(3, DROP, 57, R('.' * 16, 1) + R('......4.3.2.0...', 1) + R('.' * 16, 1) + R('......5.4.3.2...', 1) +
      R('.' * 16, 1) + R('......4.3.2.0...', 1) + R('.' * 16, 1) + '..7.6.5.4.3.2.0.')
d.wave(3, DROP, 0, 'SL_CUT', 0.3, 0.8, 40)
d.mel(3, DROP2, 57, R('......4.3.2.0...', 2) + R('..7.6.5.4.3.2.0.', 2) + R('......4.3.2.0...', 2) + '..7.6.5.4.6.7.^7.' + '7---------------')
d.mel(3, TWIST, 45, R('0..0..3.0..0..4.', 8))
d.chords(4, INTRO, 45, '0---0---', '1')
d.chords(4, BREAK, 45, '0-5-3-4-', '1')
d.chords(4, BUILD2, 45, '5-4-3-4-', '1')
d.chords(4, DROP2, 45, '0-3-5-4-', '1')
d.mel(5, BREAK, 69, bars('0.......4.......', '2.......0.......', '5.......4.......', '6.......7.......',
                         '0.......4.......', '2.......0.......', '3.......2.......', '6---------------'))
d.mel(5, DROP, 81, R('0.......' + '.' * 8, 4) + R('4.......' + '.' * 8, 4))
d.mel(6, BREAK, 69, bars('4---------------', '5-------4---2---', '0---------------', '6-------7-------',
                         '4---------------', '5-------4---2---', '3-------2-------', '0---------------'))
d.mel(6, DROP2, 69, R('4-------5---4---', 4) + R('2-------0-------', 4))
d.mel(7, INTRO, 57, R('0---------------', 8))
d.mel(7, BREAK, 57, R('0---------------', 4) + R('4---------------', 4))
d.tricks(0, DROP, '.' * 56 + '22222222' + '.' * 56 + 'SSSSDDDD')
d.tricks(0, BUILD, 'B' + '.' * 127)
d.tricks(0, BUILD2, 'B' + '.' * 127)
d.tricks(0, BREAK, '.' * 120 + 'AAAAAAAA')
d.tricks(0, DROP2, '.' * 24 + 'LLLLLLLL' + '.' * 24 + '33333333' + '.' * 24 + 'SSSSSSSS' + '.' * 16 + 'TTTTTTTTRRRRRRRR')
d.tricks(0, TWIST, '.' * 60 + 'WWWW' + '.' * 60 + 'PPPP')
d.mind(1, '0035', 'MC_TRIAD', '.m..c.c.')
DEMOS.append(d)

# =================================================================================================================
# 8. NEON SPIDER: F minor, 144. A gallop of FM in triplets, an overblown flute ripping over it, a saw blade of a bow,
#    a swarm of locusts in the build, a folded metal wavetable, the noise kit.
d = Demo('demo_spider', 'NEON SPIDER', 144, 5, 'MINOR')
d.roles = 'DBllaPLK'
d.kit(0, 10, 0.95, 'DRUMS')
d.tk(1, 'BASS', 8, 0.80, 0.0, 0.0, 'FM THUMP')
d.tk(2, 'FM4', 3, 0.36, 0.45, 0.25, 'FM PLUCK', -0.25)
d.tk(3, 'BOW', 4, 0.36, 0.30, 0.30, 'SAW BLADE', 0.25)
d.tk(4, 'WAVE', 12, 0.32, 0.40, 0.25, 'METAL FOLD')
d.tk(5, 'SWARM', 7, 0.34, 0.20, 0.50, 'LOCUSTS')
d.tk(6, 'BLOW', 6, 0.44, 0.40, 0.35, 'FLUTE')
d.kit(7, 14, 0.45, 'NOISE KIT', 0.2)
d.p(6, 'SL_GLIDE', 0.2)
d.fx(6, 0, 'FX_DIST', 0.2, 0, 0.7, 0.5)
d.master('M_DLY_TIME', 0.25)
drums(d, 0, 7)
B = 29
d.roll(1, GROOVE, B, '00000000', pat='.xx.xx.xx.xx.xx.')
d.roll(1, BUILD, B, '00006666', pat='.xx.xx.xx.xx.xx.', last='.x.x.x.x........')
d.roll(1, DROP, B, '00005566', pat='.xx.xx.xx.xx.xx.', last='.xxx.xxx.xxx.ooo')
d.roll(1, BUILD2, B, '55554444', last='.xxx.xxx........')
d.roll(1, DROP2, B, '00005566', pat='.xxx.xxx.xxx.xxx', last='.xxx.xxx.xxx.uuu')
d.roll(1, TWIST, B, '00000000', pat='x..x..x..x..xx..')
d.mel(2, GROOVE, 65, R('0..2..4..2..0..5', 8))
d.mel(2, DROP, 65, R('0..2..4..2..0..5', 4) + R('0..3..4..6..7..6', 4))
d.mel(2, DROP2, 77, R('0.2.4.2.0.5.4.2.', 8))
d.mel(3, BREAK, 53, bars('0---------------', '1---------------', '2---------------', '4-------3-------',
                         '0---------------', '6---------------', '5---------------', '4---------------'))
d.mel(3, DROP2, 53, R('0-------0-------', 4) + R('5-------6-------', 4))
d.mel(4, GROOVE, 53, R('0.....0.....0...', 8))
d.wave(4, GROOVE, 0, 'SL_A_POS', 0.0, 1.0, 14)
d.mel(4, TWIST, 53, R('0.0.0...0.0.3.0.', 8))
d.mel(5, BUILD, 65, R('0---------------', 8))
d.mel(5, BUILD2, 65, R('0---------------', 8))
d.mel(5, BREAK, 65, R('0---------------', 8))
d.mel(6, DROP, 77, bars('^4-3-4-2-4-1-4-0-', '1-2-3---2-------', '^4-3-4-2-4-1-4-0-', '6-5-4---3-------',
                        '^7-------6-5-4-3-', '4-------3-2-1-0-', '^3-4-3-2-3-4-5-6-', '7---------------'))
d.mel(6, DROP2, 77, bars('^7654765476547654', '3-2-1-0---------', '^7654765476547655', '6-5-4-3---------',
                         '^0-1-2-3-4-5-6-7-', '6-4-3-2-1-0-----', '^7---4---7---4---', '7---------------'))
d.mel(6, BREAK, 77, bars('4---------------', '3-------2-------', '0---------------', '1-------2-------',
                         '4---------------', '5-------6-------', '7---------------', '6-------5-------'))
d.drum(7, DROP, 6, R('..x..x..x..x..x.', 8))
d.drum(7, DROP2, 6, R('.xx.xx.xx.xx.xx.', 8))
d.drum(7, TWIST, 2, R('x.x.xx.x', 16))
d.tricks(0, DROP, '.' * 56 + '44444444' + '.' * 56 + 'SSSSDDDD')
d.tricks(0, BUILD, 'B' + '.' * 127)
d.tricks(0, BUILD2, 'B' + '.' * 127)
d.tricks(0, BREAK, '.' * 112 + 'RRRRRRRRFFFFFFFF')
d.tricks(0, DROP2, '.' * 28 + 'SSSS' + '.' * 28 + 'LLLL' + '.' * 28 + 'TTTTTTTT' + '.' * 20 + 'UUUUSSSS')
d.tricks(0, TWIST, '.' * 24 + 'SSSSSSSS' + '.' * 24 + 'RRRRRRRR' + '.' * 24 + 'DDDDDDDD' + '.' * 24 + 'PPPPPPPP')
d.mind(1, '0056', 'MC_TRIAD', '.mm.mm..')
DEMOS.append(d)


# =================================================================================================================
# the newer demos: each its own arrangement, meter and drums
def kotekan(core, groups, figure=(0, 2, 1, 2, 1, 2)):
    """two parts that lock together: the figure walks around each core note; polos takes the even steps, sangsih the odd"""
    po, sa = '', ''
    for bar in core:
        for n, L in zip(bar, groups):
            for j in range(L):
                ch = deg_ch(n + figure[j % len(figure)])
                if j % 2 == 0: po += ch; sa += '.'
                else: po += '.'; sa += ch
    return po, sa


def every(d, c, pat):
    """a one-bar pattern over the whole clip of a scene"""
    n = d.len(c) // len(pat)
    return pat * n


# GLASS GAMELAN: D, pelog tuning, 7/8, 118. Gongs mark the cycle, two metal parts interlock over a slow core,
# drums lead the changes, singing bowls and a bamboo flute in the middle.
d = Demo('demo_gamelan', 'GLASS GAMELAN', 118, 2, 'PHRYGIAN', bars=[4, 8, 8, 8, 4, 8, 8, 4], meter=3, tune=6)
d.roles = 'DGPSFBJA'
d.kit(0, 9, 0.80, 'KENDANG')
d.tk(1, 'METAL', 1, 0.55, 0.0, 0.45, 'GONG')
d.tk(2, 'METAL', 0, 0.42, 0.15, 0.35, 'POLOS', -0.35)
d.tk(3, 'METAL', 6, 0.38, 0.15, 0.35, 'SANGSIH', 0.35)
d.tk(4, 'BLOW', 5, 0.40, 0.35, 0.50, 'SULING')
d.tk(5, 'METAL', 4, 0.40, 0.10, 0.60, 'BOWLS')
d.tk(6, 'COMPASS', 4, 0.55, 0.0, 0.20, 'JEGOGAN')
d.tk(7, 'CANVAS', 2, 0.30, 0.20, 0.60, 'AIR')
d.fx(2, 0, 'FX_DELAY', 0.4, 0.25, 0.15, 0.6)
d.fx(3, 0, 'FX_TREMOLO', 0.6, 0.25, 0.0, 0.5)
d.fx(4, 0, 'FX_SPIRAL', 0.6, 0.6, 0.45, 0.3)
G = [4, 4, 6]
CORE = [[2, 1, 0], [1, 2, 4], [5, 4, 2], [1, 0, 0], [2, 4, 5], [4, 2, 1], [2, 1, 0], [1, 0, 0]]
gong4 = '0' + '.' * 27 + '4' + '.' * 27
for c in range(8): d.mel(1, c, 36, gong4 * (d.len(c) // 56))
d.mel(7, 0, 50, '0' + '-' * 55)
d.mel(7, 4, 50, '4' + '-' * 27 + '2' + '-' * 27)
d.mel(7, 7, 50, '0' + '-' * 55)
# the core: slow, low, one note per group
core_s = ''.join(''.join(deg_ch(n) + '.' * (L - 1) for n, L in zip(bar, G)) for bar in CORE)
for c in (1, 2, 3, 5, 6): d.mel(6, c, 38, core_s)
d.mel(6, 7, 38, core_s[:56])
d.mel(2, 1, 62, core_s)
po, sa = kotekan(CORE, G)
for c in (2, 3, 6): d.mel(2, c, 62, po); d.mel(3, c, 62, sa)
po2, sa2 = kotekan(CORE, G, figure=(0, 1, 2, 1))
d.mel(2, 5, 62, po2); d.mel(3, 5, 62, sa2)
# the drums: they come in, then lead the rise
K0, K5, K6, K2 = 'X.....o...X...', '..o.o...o...o.', '.x..x..x.x..x.', 'x.x.x.x.x.x.x.'
d.drum(0, 2, 6, every(d, 2, K6))
for c in (3, 6):
    d.drum(0, c, 0, every(d, c, K0)); d.drum(0, c, 5, every(d, c, K5)); d.drum(0, c, 6, every(d, c, K6))
d.drum(0, 6, 2, every(d, 6, K2))
d.drum(0, 5, 0, every(d, 5, K0))
d.drum(0, 5, 1, '.' * 56 + 'o.....o.....o.' + 'o...o...o...o.' + 'x.x.x.x.x.x.x.' + 'xxxxxxxx222244')
d.drum(0, 7, 0, 'X' + '.' * 55)
d.tricks(0, 5, 'B' + '.' * 111)
# bowls and the flute in the middle
d.mel(5, 4, 50, '0' + '-' * 13 + '.' * 14 + '4' + '-' * 13 + '2' + '-' * 13)
d.mel(5, 7, 50, '0' + '-' * 27 + '4' + '-' * 27)
d.mel(4, 4, 62, d.bar('4-----5-------', '4-------2-----', '1-----2-------', '0-------------'))
d.mel(4, 6, 74, d.bar('0-----1-------', '2-------1-----', '4-----5---4---', '2-------------',
                      '5-----4-------', '2-------1-----', '2-----1---0---', '0-------------'))
d.mind(0, '0', 'MC_TRIAD', '........')
DEMOS.append(d)

# ROTOR SERMON: C minor, 6/8, 100. An organ with its speaker spinning, a choir, piano answers, horns on the shout.
d = Demo('demo_sermon', 'ROTOR SERMON', 100, 0, 'MINOR', bars=[4, 8, 8, 8, 8, 8, 4], meter=4)
d.roles = 'DBOCKHLc'
d.kit(0, 5, 0.85, 'DRUMS')
d.tk(1, 'BASS', 1, 0.70, 0.0, 0.0, 'BASS')
d.tk(2, 'ORGAN', 1, 0.42, 0.0, 0.35, 'ORGAN')
d.tk(3, 'STRINGS', 2, 0.36, 0.10, 0.55, 'CHOIR')
d.tk(4, 'KEYS', 5, 0.42, 0.15, 0.35, 'PIANO', 0.2)
d.tk(5, 'STRINGS', 4, 0.36, 0.10, 0.40, 'HORNS', -0.2)
d.tk(6, 'ORGAN', 6, 0.34, 0.25, 0.35, 'LEAD ORGAN')
d.kit(7, 0, 0.50, 'CLAPS')
d.fx(6, 0, 'FX_AMP', 0.5, 0.5, 0.55, 0.6)
d.fx(4, 0, 'FX_TAPE', 0.15, 0.2, 0.2, 0.2)
PROG = '0-5-3-4-'          # a chord every bar
for c in range(7):
    n = d.bars[c]
    prog = (PROG * 2)[:n] if c != 4 else '5-3-0-4-'[:n]
    if c in (0, 4): d.chords(2, c, 48, prog.replace('-', '-'), '1')
d.chords(2, 1, 48, '0-5-3-4-', '1')
for c in (2, 3, 5): d.chords(2, c, 48, '0-5-3-4-', '1')
d.chords(2, 6, 48, '0-4-', '1')
d.chords(3, 2, 60, '0-5-3-4-', '1'); d.chords(3, 4, 60, '5-3-0-4-', '1'); d.chords(3, 5, 60, '0-5-3-4-', '1')
d.lane(2, 5, 0, 'XO_ROTOR', 0.3, 1.0)
# bass: on the one and the four of the bar
BL = {'0': '0', '5': '5', '3': '3', '4': '4'}
def sermon_bass(prog, pat='0.....0...4.'):
    out = ''
    for ch in prog:
        n = deg_of(ch)
        out += ''.join(deg_ch(n + 4) if q == '4' else (deg_ch(n) if q == '0' else '.') for q in pat)
    return out
for c in (1, 2, 3, 5): d.mel(1, c, 36, sermon_bass('05340534'))
d.mel(1, 4, 36, sermon_bass('53045304', '0-----------'))
d.mel(1, 6, 36, sermon_bass('0404', '0-----------'))
# 6/8 drums: kick on one, snare on four, the hats in eighths
D0, D1, D2 = 'X.....x...x.', '......X.....', 'x.x.x.x.x.x.'
for c in (1, 2, 3, 5):
    d.drum(0, c, 0, every(d, c, D0)); d.drum(0, c, 2, every(d, c, D2))
    if c != 1: d.drum(0, c, 1, every(d, c, D1)[:-12] + '......X.o.X2')
d.drum(0, 5, 7, 'X' + '.' * 95)
d.drum(0, 6, 0, 'X' + '.' * 47)
d.drum(7, 3, 4, every(d, 3, '......X.....')); d.drum(7, 5, 4, every(d, 5, '...X..X..X..'))
# the piano answers, the horns shout, the lead organ sings
d.mel(4, 3, 60, d.bar('....0.2.4...', '5.4.2.......', '....0.2.4...', '7.5.4.2.0...',
                      '....4.5.7...', '5.4.2.......', '....2.4.5...', '4.2.0.......'))
d.mel(4, 2, 60, every(d, 2, '..4...4.....'))
d.mel(5, 5, 60, d.bar('0-..0-..2-..', '4-----......', '0-..0-..2-..', '5-----......',
                      '4-..4-..5-..', '7-----......', '5-..4-..2-..', '0-----......'))
d.mel(6, 5, 72, d.bar('4-----2-0---', '2-----......', '4-----5-7---', '5-----4-2---',
                      '7-----5-4---', '2-----4-5---', '4-----2-1---', '0-----------'))
d.mel(6, 3, 72, d.bar('............', '............', '............', '............',
                      '4-----2-0---', '2-----......', '4---5-7-----', '5-----------'))
d.tricks(0, 4, '.' * 84 + 'FFFFFFFFFFFF')
d.mind(0, '0', 'MC_TRIAD', '........')
DEMOS.append(d)

# PIXEL HEIST: A minor, 172. A chopped break under square-wave arps, a chip bass, lasers, a string machine in the break.
d = Demo('demo_heist', 'PIXEL HEIST', 172, 9, 'MINOR', bars=[8, 8, 8, 16, 8, 8, 16, 8])
d.roles = 'DbBALXPN'
d.kit(0, 2, 0.75, 'DRUMS')
d.tk(1, 'CHOP', 2, 0.55, 0.0, 0.05, 'BREAK')
d.tk(2, 'CHIP', 3, 0.70, 0.0, 0.0, 'CHIP BASS')
d.tk(3, 'CHIP', 2, 0.34, 0.30, 0.15, 'ARP', -0.3)
d.tk(4, 'CHIP', 0, 0.36, 0.30, 0.15, 'LEAD', 0.2)
d.tk(5, 'CHIP', 7, 0.34, 0.40, 0.20, 'LASERS', 0.35)
d.tk(6, 'STRINGS', 0, 0.34, 0.10, 0.50, 'STRING MACHINE')
d.tk(7, 'CHIP', 4, 0.40, 0.0, 0.0, 'NOISE')
d.fx(1, 0, 'FX_GRIND', 0.35, 0.55, 0.3, 0.35)
d.fx(3, 0, 'FX_DELAY', 0.4, 0.35, 0.25, 0.8)
d.fx(5, 0, 'FX_SPIRAL', 0.6, 0.75, 0.5, 0.4)
def chops(seq):
    """a bar of the break as eight slices in eighths"""
    rows = {}
    for i, k in enumerate(seq):
        rows.setdefault(k, ['.'] * 16)[i * 2] = 'x'
    return {k: ''.join(v) for k, v in rows.items()}
def chop_clip(c, bars_seq):
    rows = {}
    for b, seq in enumerate(bars_seq):
        one = chops(seq)
        for k in range(8):
            rows.setdefault(k, '')
            rows[k] += one.get(k, '.' * 16)
    reps = d.len(c) // (16 * len(bars_seq))
    d.slices(1, c, {k: v * reps for k, v in rows.items() if 'x' in v})
STRAIGHT = [0, 1, 2, 3, 4, 5, 6, 7]
CUT = [[0, 1, 2, 3, 4, 5, 6, 7], [0, 1, 0, 3, 4, 4, 6, 7], [0, 1, 2, 3, 0, 1, 6, 6], [0, 2, 2, 3, 4, 7, 6, 5]]
chop_clip(1, [STRAIGHT])
for c in (2, 3, 6): chop_clip(c, CUT)
chop_clip(5, [[0, 0, 0, 0, 4, 4, 4, 4], [0, 0, 4, 4, 0, 4, 0, 4]])
chop_clip(7, [[0, 3, 6, 1, 4, 7, 2, 5]])
BK0, BK1, BK2 = 'X.........X.....', '....X.......X..o', 'x.x.x.x.x.x.x.xx'
for c in (3, 6):
    d.drum(0, c, 0, every(d, c, BK0)); d.drum(0, c, 1, every(d, c, BK1)); d.drum(0, c, 2, every(d, c, BK2))
d.drum(0, 2, 2, every(d, 2, BK2))
d.drum(0, 5, 1, '....X.......X...' * 4 + '..X...X...X...X.' * 2 + 'X.X.X.X.X.X.X.X.' + 'XXXXXXXX22224444')
d.tricks(0, 5, 'B' + '.' * 127)
ARP = '0.2.4.7.4.2.0.2.'
d.mel(3, 0, 69, every(d, 0, '0247024702470247'))
d.dir(3, 0, 0, 'PEND')
for c in (2, 3, 6): d.mel(3, c, 69, R('0247', 8) + R('5702', 8) + R('3570', 8) + R('4624', 8))
d.mel(2, 1, 33, R('0.....0.0.....0.', 4) + R('5.....5.5.....5.', 2) + R('3.....3.4.....4.', 2))
for c in (2, 3, 6): d.mel(2, c, 33, R('0.0...0.0.0...0.', 2) + R('5.5...5.5.5...5.', 2) + R('3.3...3.3.3...3.', 2) + R('4.4...4.4.4...6.', 2))
d.mel(4, 3, 69, d.bar('7-..7-..9-..7-..', '5-------4-------', '7-..7-..9-..b-..', 'c-------b---9---',
                      '7-..7-..9-..7-..', '5-------4---2---', '0-..2-..4-..5-..', '4---------------'))
d.mel(4, 6, 81, d.bar('0.2.4.0.2.4.5.4.', '2---0-----------', '0.2.4.0.2.4.7.5.', '4---2-----------',
                      '5.4.2.5.4.2.4.2.', '0---2-----------', '4.5.7.4.5.7.9.7.', '7---------------'))
d.mel(5, 3, 69, R('.' * 14 + '0.', 4) + R('.' * 12 + '0.0.', 4))
d.mel(5, 6, 69, R('......0.......0.', 8))
d.chords(6, 4, 57, '0-5-3-4-', '1'); d.chords(6, 7, 57, '0-5-3-4-', '1')
d.mel(7, 3, 60, every(d, 3, '..0...0...0...00'))
d.mel(7, 6, 60, every(d, 6, '..0...0.0.0...00'))
d.tricks(0, 3, '.' * 60 + 'SSSS' + '.' * 60 + 'RRRR')
d.tricks(0, 6, '.' * 56 + '22222222' + '.' * 56 + 'PPPPPPPP')
d.mind(0, '0', 'MC_TRIAD', '........')
DEMOS.append(d)

# VECTOR TIDE: E lydian, 5/4, 92. A vector synth drifts between its corners, emitters walk a canvas, felt piano,
# a slow swell, bells that spiral up.
d = Demo('demo_tide', 'VECTOR TIDE', 92, 4, 'LYDIAN', bars=[4, 8, 8, 4, 8, 8, 4], meter=2)
d.roles = 'DBVCFSbs'
def tm(t, c, base, pat):
    """5/4: eight bars are 160 steps, more than a clip holds; slow parts go in eighths"""
    if steps(pat) > 128: d.mel(t, c, base, pat[::2], '8')
    else: d.mel(t, c, base, pat)
d.kit(0, 6, 0.70, 'DRUMS')
d.tk(1, 'COMPASS', 4, 0.60, 0.0, 0.05, 'BASS')
d.tk(2, 'COMPASS', 0, 0.36, 0.20, 0.45, 'VECTOR')
d.tk(3, 'CANVAS', 3, 0.34, 0.10, 0.55, 'CANVAS')
d.tk(4, 'KEYS', 4, 0.40, 0.25, 0.40, 'FELT', -0.2)
d.tk(5, 'STRINGS', 7, 0.30, 0.10, 0.60, 'SWELL')
d.tk(6, 'COMPASS', 2, 0.30, 0.40, 0.45, 'BELLS', 0.3)
d.tk(7, 'CANVAS', 5, 0.28, 0.20, 0.60, 'SHIMMER')
d.fx(4, 0, 'FX_BLUR', 0.5, 0.5, 0.4, 0.35)
d.fx(6, 0, 'FX_SPIRAL', 0.4, 0.7, 0.55, 0.45)
d.fx(2, 0, 'FX_TAPE', 0.2, 0.35, 0.3, 0.25)
tm(3, 0, 52, '0' + '-' * 79)
tm(7, 0, 64, '.' * 40 + '4' + '-' * 39)
for c in (1, 2, 4, 5): tm(3, c, 52, '0' + '-' * 79 + '3' + '-' * 79)
tm(7, 3, 64, '4' + '-' * 79); tm(7, 6, 64, '0' + '-' * 79)
tm(3, 3, 52, '3' + '-' * 79); tm(3, 6, 52, '0' + '-' * 79)
d.chords(5, 3, 52, '3---', '1'); d.chords(5, 6, 52, '0---', '1')
tm(6, 3, 76, every(d, 3, '4.......7.......9...'))
tm(4, 6, 60, '0.......4.......7...' + '.' * 60)
tm(2, 3, 64, '3-------------------' + '4-------------------' + '6-------------------' + '7-------------------')
tm(2, 1, 64, d.bar('0---------2---------', '4-----------3-------', '0---------2---------', '4---------5---4-----',
                      '0---------2---------', '4-----------6-------', '7-------6-----4-----', '3-------------------'))
for c in (2, 5): tm(2, c, 64, d.bar('0---2---4-------3---', '4-------------------', '0---2---4-------6---', '7-------------------',
                                       '0---2---4-------3---', '4-------------------', '6---4---3-------2---', '0-------------------'))
d.wave(2, 2, 0, 'XP_X', 0.1, 0.9, 40); d.wave(2, 2, 1, 'XP_Y', 0.2, 0.8, 60)
FL = '0...4...7.....4.2...'
for c in (1, 2, 4, 5): tm(4, c, 60, every(d, c, FL)[:80] + every(d, c, '3...6...9.....6.4...')[:80])
tm(4, 3, 60, every(d, 3, '0.......4.....7.....'))
d.chords(5, 4, 52, '0-3-', '1'); d.chords(5, 5, 52, '0-3-', '1')
tm(6, 2, 76, every(d, 2, '..........4.......7.'))
tm(6, 5, 76, every(d, 5, '....4.....7.....9...'))
tm(1, 2, 28, every(d, 2, '0.....0.....0.......')[:80] + every(d, 2, '3.....3.....3.......')[:80])
tm(1, 5, 28, every(d, 5, '0...0.......0...2...')[:80] + every(d, 5, '3...3.......3...4...')[:80])
tm(1, 4, 28, '0' + '-' * 79 + '3' + '-' * 79)
F0, F1, F2 = 'X.....X.....X.......', '........X.........X.', 'x.o.x.o.x.o.x.o.x.o.'
for c in (2, 5):
    d.drum(0, c, 0, every(d, c, F0)); d.drum(0, c, 1, every(d, c, F1)); d.drum(0, c, 2, every(d, c, F2))
d.drum(0, 4, 2, every(d, 4, 'x...x...x...x...x...'))
d.drum(0, 6, 7, 'X' + '.' * 79)
d.mind(0, '0', 'MC_TRIAD', '........')
DEMOS.append(d)

# TAPE ROOM: G minor, 76, swung. A one drop, organ bubble and keys on the off beat, a melodica, a siren, voices,
# everything thrown into echoes that climb and tape that wobbles.
d = Demo('demo_tape', 'TAPE ROOM', 76, 7, 'MINOR', swing=0.3, bars=[4, 8, 8, 8, 8, 8, 4])
d.roles = 'DBKOMVSP'
d.kit(0, 4, 0.85, 'DRUMS')
d.tk(1, 'BASS', 3, 0.85, 0.0, 0.0, 'SUB')
d.tk(2, 'KEYS', 0, 0.40, 0.45, 0.20, 'SKANK', 0.25)
d.tk(3, 'ORGAN', 7, 0.34, 0.10, 0.20, 'BUBBLE', -0.25)
d.tk(4, 'BLOW', 3, 0.40, 0.50, 0.35, 'MELODICA')
d.tk(5, 'CHOP', 0, 0.40, 0.55, 0.35, 'VOICES')
d.tk(6, 'COMPASS', 1, 0.30, 0.60, 0.40, 'SIREN')
d.kit(7, 9, 0.45, 'PERC', 0.3)
d.fx(2, 0, 'FX_SPIRAL', 0.4, 0.55, 0.55, 0.35)
d.fx(2, 1, 'FX_TAPE', 0.3, 0.4, 0.3, 0.3)
d.fx(4, 0, 'FX_TAPE', 0.35, 0.5, 0.35, 0.4)
d.fx(5, 0, 'FX_DELAY', 0.6, 0.7, 0.5, 0.8)
d.fx(0, 0, 'FX_TRANSIENT', 0.75, 0.4, 0.2, 1.0)
DR0, DR1, DR2 = '........X.......', '........X.......', 'x.x.x.x.x.x.x.x.'
for c in (1, 2, 3, 5):
    d.drum(0, c, 0, every(d, c, DR0)); d.drum(0, c, 1, every(d, c, DR1)); d.drum(0, c, 2, every(d, c, DR2))
d.drum(0, 2, 6, every(d, 2, '......x.......x.'))
d.drum(0, 4, 0, every(d, 4, 'X.......X.......')[:-16] + '....X...X.X.X222')
d.drum(7, 3, 6, every(d, 3, '..x...x..x..x...')); d.drum(7, 5, 5, every(d, 5, '...x.....x...x..'))
d.drum(0, 6, 1, '........X' + '.' * 55)
SK = '....x.......x...'
def skank(degs):
    out = ''
    for ch in degs: out += SK.replace('x', ch)
    return out
d.chords(2, 0, 60, '0-3-', '1')
for c in (1, 2, 3, 5): d.chords(2, c, 60, ''.join(('....' + ch + '.......' + ch + '...') for ch in '00335544'), '16')
d.chords(3, 2, 48, ''.join(('..' + ch + '.' + ch + '...' + '..' + ch + '.' + ch + '...') for ch in '00335544'), '16')
d.chords(3, 5, 48, ''.join(('..' + ch + '.' + ch + '...' + '..' + ch + '.' + ch + '...') for ch in '00335544'), '16')
for c in (1, 2, 3, 5): d.mel(1, c, 31, d.bar('0-..0-....4-2-..', '0-..0-....4-5-..', '3-..3-....2-0-..', '3-..3-....5-4-..',
                                             '5-..5-....4-2-..', '5-..5-....7-5-..', '4-..4-....2-0-..', '4-..2-....0-....'))
d.mel(1, 4, 31, '0' + '-' * 63 + '3' + '-' * 63)
d.mel(4, 2, 67, d.bar('....0-2-3-------', '2-0-............', '....3-4-5-------', '4-3-2-..........',
                      '....5-4-2-------', '0-2-............', '....4-2-0-------', '0---------------'))
d.mel(4, 5, 67, d.bar('....7-5-4-------', '5-4-2-..........', '....3-4-5-------', '7---------------',
                      '....5-4-2-------', '0-2-3-..........', '....4-2-0-------', '0---------------'))
d.slices(5, 3, {0: '.' * 32 + 'x' + '.' * 31 + '.' * 32 + 'x...x' + '.' * 27, 2: '.' * 16 + 'x' + '.' * 47 + '.' * 48 + 'x' + '.' * 15})
d.slices(5, 4, {1: 'x' + '.' * 63 + 'x' + '.' * 63, 3: '.' * 40 + 'x' + '.' * 87})
d.mel(6, 4, 72, '0' + '-' * 31 + '4' + '-' * 31 + '0' + '-' * 31 + '7' + '-' * 31)
d.lane(6, 4, 0, 'XP_X', 0.0, 1.0)
d.tricks(0, 3, '.' * 60 + 'FFFF' + '.' * 56 + 'RRRRRRRR')
d.tricks(0, 4, '.' * 120 + 'PPPPPPPP')
d.tricks(0, 5, '.' * 28 + 'SSSS' + '.' * 60 + 'LLLL' + '.' * 28 + 'FFFF')
d.mind(0, '0', 'MC_TRIAD', '........')
DEMOS.append(d)

# ---- out ---------------------------------------------------------------------------------------------------------
errs = BAD + [e for d in DEMOS for e in d.err]
if errs:
    print('\n'.join(errs)); sys.exit(1)
here = os.path.dirname(os.path.abspath(__file__))
out = os.path.join(here, '..', 'firmware', 'mantris', 'demos.inc')
with open(out, 'w') as f:
    f.write('/* MANTRIS - the demo projects, made by tools/demos.py: do not edit here. MIT License. */\n\n')
    for d in DEMOS: f.write(d.emit() + '\n')
    f.write('const char *const DEMO_NAMES[NDEMO] = { %s };\n' % ', '.join('"%s"' % d.title for d in DEMOS))
    f.write('static void (*const DEMO_FN[NDEMO])(void) = { %s };\n' % ', '.join(d.fn for d in DEMOS))
with open(os.path.join(here, '..', 'build', 'demo_roles.json'), 'w') as f:
    json.dump([{'fn': d.fn, 'bpm': d.bpm, 'roles': d.roles, 'bars': sum(d.bars), 'bpb': d.bpb, 'title': d.title, 'scenes': d.bars,
                'levels': {str(t): v for t, v in d.lv.items()}}
               for d in DEMOS], f)
print('%d demos -> %s' % (len(DEMOS), os.path.relpath(out)))
