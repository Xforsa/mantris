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
RATES = {'32': 'RT_32', '16T': 'RT_16T', '16': 'RT_16', '8T': 'RT_8T', '8': 'RT_8', '4T': 'RT_4T', '4': 'RT_4', '2': 'RT_2', '1': 'RT_1'}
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
    def __init__(s, fn, title, bpm, key, scale, swing=0.0, bars=None, meter=0, tune=0, loop=1, fit=False, drop=0):
        s.fn, s.title, s.bpm, s.key, s.scale = fn, title, bpm, key, scale
        s.drop = drop       # the way into the drop: 0 BOOM, 1 CUT, 2 SWEEP, 3 DEEP, 4 NONE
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
        s.fit = fit          # parts written in bars of 16, fitted to the meter: cut short, or the bar's start again

    def tok(s, pat):
        out, i = [], 0
        while i < len(pat):
            if pat[i] == '^': out.append(pat[i:i + 2]); i += 2
            else: out.append(pat[i]); i += 1
        return out

    def fitp(s, pat, c=None):
        """a part in bars of 16 into this meter: 12 or 14 steps cut the bar short, 18, 20, 28 play its start again"""
        if not s.fit or s.bpb == 16: return pat
        t = s.tok(pat)
        if len(t) % 16 or (c is not None and len(t) == s.len(c)): return pat     # written in the meter already
        out = []
        for b in range(len(t) // 16):
            bar = t[b * 16:(b + 1) * 16]
            out += bar[:s.bpb] if s.bpb <= 16 else bar + bar[:s.bpb - 16]
        if c is not None: out = out[:s.len(c)]
        return ''.join(out)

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
            pat = s.fitp(pat, c)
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
        if rate == '16': pat = s.fitp(pat, c)
        if rate == '16': s.check('drum %d/%d/%d' % (t, c, r), len(pat), s.len(c))
        s.c('row_set(%d, %d, %d, 0, %s, "%s")' % (t, c, r, RATES[rate], pat))

    def mel(s, t, c, base, pat, rate='16', n=None):
        if rate == '16' and n is None: pat = s.fitp(pat, c)
        st = steps(pat)
        want = n if n is not None else (s.len(c) if rate == '16' else st)
        s.check('mel %d/%d' % (t, c), st, want)
        ds = {ch for ch in pat if ch not in '.-^'}
        if len(ds) > 8: s.err.append('%s mel %d/%d: %d pitches' % (s.title, t, c, len(ds)))
        s.c('mel_clip(%d, %d, %d, %d, %d, %s, "%s")' % (t, c, base, s.sc, s.key, RATES[rate], pat))

    def chords(s, t, c, base, prog, rate='1', voicing=(0, 2, 4)):
        """held chords, one per bar (or per step of rate): prog is a degree string, '-' holds"""
        if s.fit and s.bpb != 16 and rate in ('1', '2'):        # a chord a bar (or half bar): sixteenths, fitted
            k = 16 if rate == '1' else 8
            prog = s.fitp(''.join(ch * k if ch in '.-' else ch + '-' * (k - 1) for ch in prog), c); rate = '16'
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
        pat = s.fitp(pat, c)
        n = s.len(c)
        s.check('tricks %d/%d' % (t, c), len(pat), n)
        codes = ','.join(str(TRICK[ch]) for ch in pat)
        s.c('{ static const uint8_t L[%d] = { %s }; tricks_lane(%d, %d, L, %d); }' % (len(pat), codes, t, c, len(pat)))

    def mind(s, length, degs, colour, fol, style=None):
        s.c('mind_chords(%d, "%s", %s, "%s")' % (length, degs, colour, fol))
        if style is not None: s.c('mind_label(%d)' % style)

    # the sequencer's finer things, on rows already written
    def steps_mod(s, t, c, r, every=1, start=0, chance=-1, cond=-1, dev=-1, off=-99):
        """every `every`-th note from note `start`: chance %, a condition (C_...), velocity deviation, offset (1/64 step)"""
        s.c('st_mod(%d, %d, %d, %d, %d, %d, %s, %d, %d)' % (t, c, r, start, every, chance, cond if isinstance(cond, str) else str(cond), dev, off))

    def row(s, t, c, r, rate=None, dir=None, swing=-1, group=-1):
        s.c('row_mod(%d, %d, %d, %s, %s, %d, %d)' % (t, c, r, RATES[rate] if rate else '-1', DIRS[dir] if dir else '-1', swing, group))

    def lock(s, t, c, r, step, slot, v):
        """a parameter lock on one step (the step must have a note)"""
        s.c('lock_set(%d, %d, %d, %d, %s, %.3ff)' % (t, c, r, step, slot, v))

    def fade(s, t, a, b=0):
        """LFO 1 / LFO 2 fade in, 0..255"""
        s.c('lfo_fade(%d, %d, %d)' % (t, a, b))

    def conds(s, t, c, r, *cs):
        """the notes of a row take these conditions in turn (C_...)"""
        s.c('{ static const uint8_t cs[] = { %s }; st_conds(%d, %d, %d, cs, %d); }' % (', '.join(cs), t, c, r, len(cs)))

    def lock_notes(s, t, c, r, slot, v, every=1, start=0):
        s.c('lock_notes(%d, %d, %d, %d, %d, %s, %.3ff)' % (t, c, r, start, every, slot, v))

    def fxd(s, t, slot, typ):
        s.c('fx_def(%d, %d, %s)' % (t, slot, typ))

    def gates(s, a, b, c, d):
        s.c('gates(%d, %d, %d, %d)' % (a, b, c, d))

    def emit(s):
        h = '/* %s: %s %s, %d */\nstatic void %s(void)\n{\n  song_base(%d, %d, %d);\n  SONG.swing = %.2ff;\n' % (
            s.title, ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'][s.key], s.scale.lower(), s.bpm,
            s.fn, s.bpm, s.key, s.sc, s.swing)
        if s.meter: h += '  SONG_METER = %d;\n' % s.meter
        if s.tune: h += '  SONG_TUNE = %d;\n' % s.tune
        if s.drop: h += '  SONG_DROP = %d;\n' % s.drop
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


def drums(d, t, fl, clap=True, snare_roll=1, twist_hat='8T', kick='X...X...X...X...'):
    """the whole arrangement for a drum track; fl picks the flavour, snare_roll the build's roll row"""
    f = fl % 8
    # the percussion row as a low conga: the kits' blips and bells ring too high over a rolling bass
    d.c('drum_voice(SONG.trk[%d].p, 6, DT_TOM, 2, 0.40f, 0.40f, 0.45f, 0.60f, 0.50f, 0.55f)' % t)
    # INTRO: the kick alone, the hats come in
    d.drum(t, INTRO, 0, R(kick, 7) + FILLS[f])
    d.drum(t, INTRO, 3, R('.' * 16, 4) + R(OHAT[f], 4))
    d.drum(t, INTRO, 7, 'X' + '.' * 127)
    # GROOVE
    d.drum(t, GROOVE, 0, R(kick, 7) + FILLS[(f + 1) % 8])
    d.drum(t, GROOVE, 3, R(OHAT[f], 8))
    d.drum(t, GROOVE, 2, R(CHAT[f], 32))
    d.drum(t, GROOVE, 6, R('.' * 16, 4) + R(PERC[f], 4))
    # BUILD: the kick thins out, the roll speeds up
    roll = 'o...' * 8 + 'x.x.' * 8 + 'xxxx' * 8 + '2222' * 4 + '4444' * 3 + '....'
    d.drum(t, BUILD, 0, R(kick, 6) + 'X.......X.......' + '.' * 16)
    d.drum(t, BUILD, snare_roll, roll)
    d.drum(t, BUILD, 3, R(OHAT[f], 4) + '.' * 64)
    d.drum(t, BUILD, 7, 'X' + '.' * 127)
    # DROP
    d.drum(t, DROP, 0, R(kick, 7) + FILLS[(f + 2) % 8])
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
    d.drum(t, BUILD2, 0, R(kick, 7) + '.' * 16)
    d.drum(t, BUILD2, snare_roll, roll2)
    d.drum(t, BUILD2, 2, R(CHAT[f], 16) + '.' * 64)
    # DROP2: everything, the hats doubled at the turns
    d.drum(t, DROP2, 0, R(kick, 3) + FILLS[(f + 3) % 8] + R(kick, 3) + FILLS[(f + 4) % 8])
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
# helpers for the newer demos: chords voiced by hand, rows of their own length
def poly(d, t, c, r, note, pat, rate='16'):
    """a row of its own length: polymeter against the rest of the clip"""
    d.c('row_set(%d, %d, %d, %d, %s, "%s")' % (t, c, r, note, RATES[rate], pat))


def voiced(d, t, c, base, chords, rhythm=None):
    """chords as sets of degrees, one per bar, voice-led by hand; rhythm per bar: x strikes, - holds, . rests. A tone
    that stays from one chord to the next is held over, not struck again, when the rhythm holds the whole bar"""
    hold = 'x' + '-' * (d.bpb - 1)
    rh = d.fitp(rhythm) if rhythm else hold
    degs = sorted({g for ch in chords for g in ch})
    if len(degs) > 8: d.err.append('%s voiced %d/%d: %d pitches' % (d.title, t, c, len(degs)))
    total = len(chords) * d.bpb
    if d.len(c) % total: d.err.append('%s voiced %d/%d: %d steps do not fill %d' % (d.title, t, c, total, d.len(c)))
    for r, g in enumerate(degs):
        row = ''
        for i, ch in enumerate(chords):
            if g not in ch: row += '.' * d.bpb
            elif rh == hold and i and g in chords[i - 1]: row += '-' * d.bpb
            else: row += rh
        poly(d, t, c, r, d.note(g, base), row * (d.len(c) // total))


def arp(chords, shape=(0, 1, 2, 1)):
    """a bar of sixteenths through each chord"""
    return ''.join(''.join(deg_ch(ch[k]) for k in shape) * (16 // len(shape)) for ch in chords)



# =================================================================================================================
# 1. ELECTRIC MONK: E phrygian dominant, 145. A rolling bass, a snake of a sync lead, a monk who chants and talks,
#    sitar arps, laser zaps, tablas.
d = Demo('demo_monk', 'ELECTRIC MONK', 145, 4, 'PHRYG DOM', drop=0)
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
d.fxd(1, 1, 'FX_COMP')                                    # the rolling bass held tight
d.fx(5, 0, 'FX_MOTION', 0.60, 0.30, 0.40, 0.0)           # the pad's filter breathes
d.fxd(7, 0, 'FX_TRANSIENT')                               # tablas with more snap
d.conds(7, DROP, 6, 'C_ALWAYS', 'C_1_2', 'C_ALWAYS', 'C_2_2', 'C_1_4', 'C_ALWAYS', 'C_3_4')
d.row(0, GROOVE, 2, dir='PING')                            # the closed hats run back and forth
d.steps_mod(0, DROP, 4, every=2, start=1, off=6)          # every other clap a hair late
d.gates(0, 2, 4, 6)
d.mind(1, '0056', 'MC_TRIAD', '.mmmcc..')
DEMOS.append(d)

# =================================================================================================================
# NIGHT DRIVE: D phrygian, 3/4, 145. Full speed on an empty road in three: a squelching bass rolls three sixteenths
# after every kick, a screamer sings the hook, an acid line opens up, cut-up voices answer, a shout opens each drop.
d = Demo('demo_drive', 'NIGHT DRIVE', 145, 2, 'PHRYGIAN', meter=1, tune=1, fit=True, drop=1)
d.roles = 'DBLVlPVX'
d.kit(0, 2, 0.95, 'DRUMS')
d.tk(1, 'BASS', 2, 0.80, 0.0, 0.0, 'SQUELCH')
d.tk(2, 'SAW7', 12, 0.42, 0.40, 0.30, 'SCREAMER')
d.tk(3, 'CHOP', 1, 0.40, 0.35, 0.30, 'VOICE CUTS', -0.2)
d.tk(4, 'BASS', 6, 0.40, 0.30, 0.20, 'ACID LINE', 0.25)
d.tk(5, 'PAD', 6, 0.36, 0.10, 0.60, 'PWM PAD')
d.tk(6, 'VOICE', 6, 0.40, 0.30, 0.45, 'SHOUT', -0.15)
d.tk(7, 'CHIP', 4, 0.30, 0.20, 0.40, 'NOISE HITS', 0.3)
d.p(2, 'SL_VMODE', 1.0); d.p(2, 'SL_GLIDE', 0.15)
d.fx(2, 0, 'FX_DELAY', 0.25, 0.35, 0.22, 1.0)
d.fxd(5, 0, 'FX_WIDE')                                    # the pad around the listener
d.fx(6, 0, 'FX_SPACE', 0.60, 0.50, 0.30, 0.20)            # the shout in a big room
for t in (5,):
    d.p(t, 'SL_A1', 0.70); d.p(t, 'SL_R1', 0.86); d.p(t, 'SL_S1', 1.0)
d.master('M_DLY_TIME', 0.25)
drums(d, 0, 4, kick='X.....X...X.....')
for c in (DROP, DROP2): d.row(0, c, 2, group=1); d.row(0, c, 3, group=1)      # the open hat cuts the closed one
for c in range(8): d.drum(0, c, 6, '.' * d.len(c))           # no percussion: the kit's perc rings too high here
d.row(0, DROP2, 3, dir='BACK')
# the bass: in the gaps the broken kick leaves, a squelch that answers it
B = 38
RL = '..xx.o..x.ox'
d.roll(1, GROOVE, B, '00000000', pat=RL)
d.lane(1, GROOVE, 0, 'SL_CUT', 0.15, 0.42)
d.roll(1, BUILD, B, '00001111', pat=RL, last='.x.x.x......')
d.lane(1, BUILD, 0, 'SL_CUT', 0.35, 0.70, 2)
d.roll(1, DROP, B, '00001133', pat=RL, last='.xxx.xxo.ooo')
d.roll(1, BUILD2, B, '11110000', pat=RL, last='.xxx........')
d.roll(1, DROP2, B, '00001133', pat='..xx.ox.x.ox', last='..xx.ox.uuu.')
d.roll(1, TWIST, B, '00000000', pat='x-.x..x.x-..')
# the hook: the flat second pulls, the fifth screams
L = 62
HOOK = d.bar('4---3-4-1---', '0-------1-0-', '4---3-4-6---', '7-----6-4-3-',
             '4---3-4-1---', '0-------1-3-', '4-6-7-6-4-3-', '1-----0-----')
d.mel(2, DROP, L, HOOK)
d.mel(2, DROP2, L, d.bar('765476547654', '3-2-1-0-----', '765476547654', '1-0-1-3-4---',
                         '4.4.4.6.7.6.', '4-3-1-0-----', '^0-7-6-4-3-1-', '0-----------'))
d.mel(2, BREAK, L, d.bar('4-----------', '3-----1-----', '0-----------', '1-----------',
                         '4-----------', '6-----7-----', '4-----------', '3-----1-----'))
d.mel(2, TWIST, L, R('4---..1-0---', 4) + R('6---..4-3---', 4))
# the voices: cut up, answering the kick
d.slices(3, GROOVE, {0: R('x' + '.' * 23, 4)})
d.slices(3, DROP, {0: R('x' + '.' * 23, 4), 1: R('.' * 14 + 'x.' + '.' * 8, 4), 2: R('.' * 20 + 'x.x.', 4)})
d.slices(3, DROP2, {0: R('x.....x.' + '.' * 16, 4), 2: R('.' * 12 + 'x...' + '.' * 8, 4), 3: R('.' * 18 + 'x.x.x.', 4)})
d.slices(3, TWIST, {1: R('x' + '.' * 47, 2), 3: R('.' * 30 + 'x' + '.' * 17, 2)})
# the acid line: sixteenths around the root, the filter opens over the groove
d.mel(4, GROOVE, 50, R('0.00.1.0.30.', 8))
d.wave(4, GROOVE, 0, 'SL_CUT', 0.15, 0.65, 24)
d.mel(4, DROP2, 50, R('0.00.1.0.30.', 4) + R('0.00.4.3.10.', 4))
d.mel(4, TWIST, 50, R('0..0..1..0..', 8))
# the pad holds the drone in the intro and the break
d.mel(5, INTRO, 50, '0' + '-' * 95)
d.mel(5, BREAK, 50, '0' + '-' * 47 + '1' + '-' * 47)
# a shout opens each drop
for c in (DROP, DROP2): d.mel(6, c, 50, '0' + '.' * 95)
# noise hits: a sweep up the end of each build, a stutter in the twist
for c in (BUILD, BUILD2): d.mel(7, c, 50, '.' * 74 + '0.....0...0.0.0.0.0000')
d.mel(7, TWIST, 50, R('.' * 20 + '0.0.', 4))
# tricks right on the beat
d.tricks(0, DROP, '.' * 44 + 'SSSS' + '.' * 44 + 'PPPP')
d.tricks(0, BUILD, 'B' + '.' * 95)
d.tricks(0, BUILD2, 'B' + '.' * 95)
d.tricks(0, BREAK, '.' * 84 + 'RRRRRRRR' + 'FFFF')
d.tricks(0, DROP2, '.' * 20 + 'SSSS' + '.' * 20 + 'LLLL' + '.' * 20 + 'DDDD' + '.' * 16 + 'UUUUUUUU')
d.tricks(0, TWIST, '.' * 40 + 'TTTTTTTT' + '.' * 40 + 'PPPPPPPP')
d.row(0, BUILD2, 2, rate='32')                             # the hats run in thirty-seconds into the drop
d.row(7, TWIST, 0, rate='16T')                              # the noise stutters in triplets
d.row(0, GROOVE, 3, dir='WALK')
d.steps_mod(0, DROP, 2, dev=45)
d.drum(0, DROP2, 5, '.' * 72 + 'x.x.x.x.xxxx' + 'xxxx2222xxxx')   # a roll that only a fill plays
d.conds(0, DROP2, 5, 'C_FILL')
d.conds(0, DROP2, 7, 'C_NOFILL')                           # the crash waits while you fill
d.lock_notes(2, DROP, 0, 'SL_CUT', 0.85, every=4, start=2)  # every fourth lead note brighter
d.gates(1, 3, 5, 7)
d.mind(1, '0654', 'MC_TRIAD', '.m..m...', style=1)         # the bass and the acid walk down: D, C, Bb, A
DEMOS.append(d)

# =================================================================================================================
# 8. NEON SPIDER: F minor, 144. A gallop of FM in triplets, an overblown flute ripping over it, a saw blade of a bow,
#    a swarm of locusts in the build, a folded metal wavetable, the noise kit.
d = Demo('demo_spider', 'NEON SPIDER', 144, 5, 'MINOR', drop=2)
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
drums(d, 0, 7, kick='X..X..X...X.....')
B = 29
d.roll(1, GROOVE, B, '00000000', pat='.x.xx.ox..x.xxo.')
d.roll(1, BUILD, B, '00006666', pat='.xx.xx.xx.xx.xx.', last='.x.x.x.x........')
d.roll(1, DROP, B, '00005566', pat='.x.xx.ox..x.xxo.', last='.x.xx.ox.xxx.ooo')
d.roll(1, BUILD2, B, '55554444', last='.xxx.xxx........')
d.roll(1, DROP2, B, '00005566', pat='.x.xx.ox.x.xx.ox', last='.x.xx.ox.xxx.uuu')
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
d.gates(8, 9, 10, 11)
d.mind(1, '0056', 'MC_TRIAD', '.mm.mm..')
DEMOS.append(d)


# =================================================================================================================
# the newer demos: each its own arrangement, meter and drums
def every(d, c, pat):
    """a one-bar pattern over the whole clip of a scene"""
    pat = d.fitp(pat)
    n = d.len(c) // len(pat)
    return pat * n


# SERPENT: A hungarian minor, 147. A growling bass rolls on the off beats, a bent lead snakes low through the scale,
# marimbas answer, a choir opens the break, cut-up voices stutter on the drops, a gong lands every eight bars.
d = Demo('demo_serpent', 'SERPENT', 147, 9, 'HUNGARIAN', drop=3)
d.roles = 'DBLVlPMK'
d.kit(0, 7, 0.95, 'DRUMS')
d.tk(1, 'BASS', 4, 0.80, 0.0, 0.0, 'GROWLER')
d.tk(2, 'COMPASS', 3, 0.42, 0.40, 0.25, 'BENT LEAD')
d.tk(3, 'CHOP', 1, 0.40, 0.35, 0.30, 'VOICE CUTS', -0.2)
d.tk(4, 'PLUCK', 7, 0.40, 0.45, 0.30, 'MARIMBA', 0.3)
d.tk(5, 'STRINGS', 2, 0.36, 0.10, 0.60, 'CHOIR')
d.tk(6, 'METAL', 1, 0.36, 0.20, 0.55, 'GONG')
d.kit(7, 9, 0.50, 'TRIBAL', -0.25)
d.p(2, 'SL_VMODE', 1.0); d.p(2, 'SL_GLIDE', 0.22)
d.fx(2, 0, 'FX_DIST', 0.30, 0, 0.55, 0.45)
d.fx(4, 0, 'FX_DELAY', 0.25, 0.35, 0.25, 1.0)
for t in (5,):
    d.p(t, 'SL_A1', 0.70); d.p(t, 'SL_R1', 0.86); d.p(t, 'SL_S1', 1.0)
d.master('M_DLY_TIME', 0.25)
drums(d, 0, 3)
B = 33
d.roll(1, GROOVE, B, '00000000')
d.lane(1, GROOVE, 0, 'SL_CUT', 0.15, 0.40)
d.roll(1, BUILD, B, '00003333', last='.x.x.x.x........')
d.lane(1, BUILD, 0, 'SL_CUT', 0.35, 0.65, 2)
d.roll(1, DROP, B, '00000033', pat='.xxx.xxx.xxx.xxo', last='.xxx.xxx.xxo.ooo')
d.roll(1, BUILD2, B, '00004444', last='.xxx.xxx........')
d.roll(1, DROP2, B, '00000033', pat='.xxx.xxo.xxx.xxu', last='.xxx.xxx.xxx.uuu')
d.roll(1, TWIST, B, '00000000', pat='x-.x..x.x-.xx...')
L = 57
d.mel(2, DROP, L, bars('0.1.2.3.4.3.2.1.', '0.1.2.3.4---3-2-', '4.3.4.5.4.3.2.3.', '4-------2---1---',
                       '0.2.4.2.0.2.4.6.', '7-------6-4-3-2-', '3.4.3.2.1.2.1.0.', '^6-------0-------'))
d.mel(2, DROP2, L, bars('0123432101234321', '0-1-2-3-4-------', '4345434543454345', '6-5-4-3-2-------',
                        '7.6.4.3.7.6.4.3.', '2-3-4-6-7-------', '7654321076543210', '6-------^0-------'))
d.mel(2, BREAK, L, bars('0---------------', '1-------2-------', '3---------------', '4-------3-------',
                        '0---------------', '6-------7-------', '4---------------', '3-------2-------'))
d.mel(2, TWIST, L, R('0-..3-..4---3-2-', 4) + R('0-..3-..6---4-3-', 4))
d.mel(4, GROOVE, 57, R('0.2.4.2.0.2.4.2.', 4) + R('3.4.6.4.3.4.6.4.', 4))
d.mel(4, BUILD, 57, R('0.2.4.2.0.2.4.2.', 4) + R('3463346334633463', 4))
d.mel(4, DROP2, 57, R('0.2.4...0.2.4...', 4) + R('3.4.6...3.4.6...', 4))
d.mel(4, BREAK, 57, R('0...2...4...2...', 4) + R('3...4...6...4...', 4))
d.chords(5, INTRO, 45, '0---3---', '1')
d.chords(5, BREAK, 45, '0-3-0-4-', '1')
d.chords(5, BUILD2, 45, '0-3-4-4-', '1')
CUT = {0: R('x' + '.' * 31, 4), 1: R('.' * 14 + 'x.' + '.' * 16, 4), 2: R('.' * 28 + 'x.x.', 4)}
d.slices(3, DROP, CUT)
d.slices(3, DROP2, {0: R('x.....x.' + '.' * 24, 4), 2: R('.' * 12 + 'x...' + '.' * 16, 4), 3: R('.' * 26 + 'x.x.x.', 4)})
d.slices(3, TWIST, {1: R('x' + '.' * 63, 2), 3: R('.' * 40 + 'x' + '.' * 23, 2)})
for c in (DROP, DROP2): d.mel(6, c, 45, '0' + '.' * 127)
d.mel(6, BREAK, 45, '0' + '.' * 63 + '3' + '.' * 63)
d.drum(7, GROOVE, 6, R('..x..x..x...x..x', 8))
d.drum(7, DROP, 5, R('...x......x...x.', 8))
d.drum(7, DROP, 6, R('..x...x.x..x..x.', 8))
d.drum(7, BREAK, 6, R('x..x..x...x..x..', 8))
d.drum(7, DROP2, 6, R('..x..x..x.x.x..x', 8))
d.drum(7, TWIST, 5, R('x..x..x.', 16))
d.tricks(0, DROP, '.' * 60 + 'SSSS' + '.' * 60 + 'PPPP')
d.tricks(0, BUILD, 'B' + '.' * 127)
d.tricks(0, BUILD2, 'B' + '.' * 127)
d.tricks(0, BREAK, '.' * 112 + 'RRRRRRRR' + '....' + 'FFFF')
d.tricks(0, DROP2, '.' * 28 + 'SSSS' + '.' * 28 + 'LLLL' + '.' * 28 + 'DDDD' + '.' * 24 + 'UUUUUUUU')
d.tricks(0, TWIST, '.' * 56 + 'TTTTTTTT' + '.' * 56 + 'PPPPPPPP')
d.fx(1, 1, 'FX_EQ', 0.62, 0.42, 0.50, 0.50)              # more weight under the growl
d.conds(7, DROP, 6, 'C_1_3', 'C_ALWAYS', 'C_2_3', 'C_3_3')
d.row(0, GROOVE, 2, dir='RAND')                            # the closed hats in a random order
d.row(0, TWIST, 7, rate='2')
d.gates(12, 13, 14, 15)
d.mind(1, '0034', 'MC_TRIAD', '.mmmcc..')
DEMOS.append(d)

# ROTOR SERMON: C minor, 6/8, 100. An organ with its speaker spinning, a choir, piano answers, horns on the shout.
d = Demo('demo_sermon', 'ROTOR SERMON', 100, 0, 'MINOR', bars=[4, 8, 8, 8, 8, 8, 4], meter=4, tune=3, drop=4)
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
d.steps_mod(7, 5, 4, chance=50, every=3)
d.conds(7, 5, 4, 'C_ALWAYS', 'C_PREV', 'C_NOPREV')
d.gates(0, 5, 10, 15)
d.mind(0, '03625140', 'MC_TRIAD', '........', style=6)
DEMOS.append(d)

# IRON LOTUS: D double harmonic, 138. A rubber bass that bounces around the kick, a driven organ that sings the
# theme, a deep chant in the break, wooden mallets in fast patterns, a dark saw wall, clouds played backwards into
# the drops, a wood kit.
d = Demo('demo_lotus', 'IRON LOTUS', 138, 2, 'DOUBLE HARM', tune=2, drop=1)
d.roles = 'DBLVlPaK'
d.kit(0, 11, 0.95, 'DRUMS')
d.tk(1, 'BASS', 1, 0.80, 0.0, 0.0, 'RUBBER')
d.tk(2, 'ORGAN', 2, 0.40, 0.35, 0.30, 'DRIVEN ORGAN')
d.tk(3, 'VOICE', 3, 0.45, 0.30, 0.50, 'DEEP OM')
d.tk(4, 'FM4', 7, 0.40, 0.40, 0.30, 'MALLETS', -0.3)
d.tk(5, 'SAW7', 6, 0.34, 0.10, 0.55, 'DARK WALL')
d.tk(6, 'GRAIN', 6, 0.34, 0.20, 0.55, 'BACKWARDS', 0.3)
d.kit(7, 15, 0.50, 'WOOD', 0.25)
d.fx(2, 0, 'FX_DIST', 0.25, 0, 0.55, 0.40)
d.fx(2, 1, 'FX_CHORUS', 0.25, 0.50, 0.35, 0.8)
d.fx(4, 0, 'FX_DELAY', 0.25, 0.40, 0.25, 1.0)
for t in (5, 6):
    d.p(t, 'SL_A1', 0.72); d.p(t, 'SL_R1', 0.86); d.p(t, 'SL_S1', 1.0)
d.master('M_DLY_TIME', 0.25)
drums(d, 0, 5, twist_hat='16')
B = 38
d.roll(1, GROOVE, B, '00000000', pat='.xxo.xxx.xxo.xxx')
d.lane(1, GROOVE, 0, 'SL_CUT', 0.20, 0.45)
d.roll(1, BUILD, B, '00001111', pat='.xxo.xxx.xxo.xxx', last='.x.x.x.x........')
d.lane(1, BUILD, 0, 'SL_CUT', 0.35, 0.70, 2)
d.roll(1, DROP, B, '00110044', pat='.xxo.xxx.xxo.xxx', last='.xxo.xxo.xxo.ooo')
d.roll(1, BUILD2, B, '44441111', last='.xxx.xxx........')
d.roll(1, DROP2, B, '00110044', pat='.xxo.xxo.xxo.xxo', last='.xxx.xxx.xxx.uuu')
d.roll(1, TWIST, B, '00000000', pat='x---..x.x-..x.o.')
L = 62
THEME = bars('4-------5-4-1---', '0-------1-------', '4-------5-7-5---', '4-----5-4-1-0---',
             '7-------6-5-4---', '5-4-1-----0-1---', '4-----5-7---5-4-', '4---------------')
d.mel(2, DROP, L, THEME)
d.mel(2, DROP2, L, bars('4.4.5.4.1.0.1.4.', '5-------4-------', '4.4.5.7.5.4.5.7.', '8-------7-------',
                        '7.6.5.4.5.6.7.8.', '7-5-4-1-0-------', '4.5.7.5.4.5.7.8.', '7---------------'))
d.mel(2, TWIST, L, R('4---..1-0---....', 4) + R('5---..4-1---0...', 4))
d.mel(3, BREAK, 38, bars('0---------------', '0-------1-------', '0---------------', '4-------1-------',
                         '0---------------', '0-------1-------', '4---------------', '5-------4-------'))
d.mel(3, DROP, 38, R('0-------........', 4) + R('4-------........', 4))
d.mel(4, GROOVE, 50, R('0.1.4.1.0.1.4.5.', 8))
d.mel(4, BUILD, 50, R('0.1.4.1.0.1.4.5.', 4) + R('0141014501410145', 4))
d.mel(4, DROP, 50, R('0..1..4..1..0..5', 8))
d.mel(4, DROP2, 50, R('0.1.4.1.0.1.4.5.', 4) + R('4.5.7.5.4.5.7.8.', 4))
d.mel(4, BREAK, 50, R('0...1...4...1...', 8))
d.chords(5, INTRO, 50, '0---4---', '1')
d.chords(5, BREAK, 50, '0-1-0-4-', '1')
d.chords(5, DROP2, 50, '0-1-0-4-', '1')
for c in (BUILD, BUILD2): d.mel(6, c, 50, '.' * 64 + '0' + '-' * 63)
d.mel(6, INTRO, 50, '0' + '-' * 127)
d.drum(7, GROOVE, 6, R('x..x..x.x..x..x.', 8))
d.drum(7, DROP, 5, R('..x...x...x..x..', 8))
d.drum(7, DROP, 6, R('x..x..x.x..x..x.', 8))
d.drum(7, BREAK, 6, R('x.....x...x.....', 8))
d.drum(7, DROP2, 5, R('..x.x.x...x.x.x.', 8))
d.drum(7, DROP2, 6, R('x..x..x.x..x..x.', 8))
d.drum(7, TWIST, 6, R('x..x..x...x..x..', 8))
d.tricks(0, DROP, '.' * 56 + 'SSSSSSSS' + '.' * 56 + 'RRRRRRRR')
d.tricks(0, BUILD, 'B' + '.' * 127)
d.tricks(0, BUILD2, 'B' + '.' * 127)
d.tricks(0, BREAK, '.' * 120 + 'FFFFFFFF')
d.tricks(0, DROP2, '.' * 60 + 'LLLL' + '.' * 56 + 'PPPPPPPP')
d.tricks(0, TWIST, '.' * 24 + 'SSSSSSSS' + '.' * 24 + 'DDDDDDDD' + '.' * 56 + 'TTTTTTTT')
d.conds(7, DROP, 5, 'C_2_4', 'C_ALWAYS', 'C_4_4')
d.row(0, GROOVE, 2, dir='PEND')                            # the closed hats swing back and forth
d.row(0, BREAK, 7, rate='4')
d.steps_mod(7, DROP2, 6, chance=60, every=2)
d.gates(1, 6, 11, 14)
d.mind(1, '0014', 'MC_TRIAD', '.m.mcc..')
DEMOS.append(d)

# VECTOR TIDE: E lydian, 5/4, 92. A vector synth drifts between its corners, emitters walk a canvas, felt piano,
# a slow swell, bells that spiral up.
d = Demo('demo_tide', 'VECTOR TIDE', 92, 4, 'LYDIAN', bars=[4, 8, 8, 4, 8, 8, 4], meter=2, drop=4)
d.roles = 'DBVCFSbs'
def tm(t, c, base, pat):
    """5/4: eight bars are 160 steps, more than a clip holds; slow parts go in eighths"""
    if steps(pat) > 128: d.mel(t, c, base, pat[::2], '8')
    else: d.mel(t, c, base, pat)
d.kit(0, 6, 0.70, 'DRUMS')
d.tk(1, 'COMPASS', 4, 0.60, 0.0, 0.05, 'BASS')
d.tk(2, 'COMPASS', 0, 0.36, 0.20, 0.45, 'VECTOR')
d.tk(3, 'CANVAS', 3, 0.34, 0.10, 0.55, 'CANVAS')
d.tk(4, 'ORBIT', 3, 0.40, 0.25, 0.40, 'GOLDEN DRIFT', -0.2)
d.tk(5, 'STRINGS', 7, 0.30, 0.10, 0.60, 'SWELL')
d.tk(6, 'RAIN', 3, 0.30, 0.40, 0.45, 'GLASS HOUSE', 0.3)
d.tk(7, 'CHAOS', 8, 0.28, 0.20, 0.60, 'CALM ATTRACTOR')
d.fx(4, 0, 'FX_BLUR', 0.5, 0.5, 0.4, 0.35)
d.fx(6, 0, 'FX_SPIRAL', 0.4, 0.7, 0.55, 0.45)
d.fx(2, 0, 'FX_TAPE', 0.2, 0.35, 0.3, 0.25)
for t in (3, 5, 7):                       # the background breathes in and out, never starts or stops at once
    d.p(t, 'SL_A1', 0.72); d.p(t, 'SL_R1', 0.88); d.p(t, 'SL_S1', 1.0)
for t in (3, 7): d.p(t, 'SL_VMODE', 1.0); d.p(t, 'SL_GLIDE', 0.35)      # one voice that glides from note to note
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
d.conds(0, 2, 1, 'C_FIRST', 'C_NOFIRST')
d.row(0, 4, 2, rate='4T')
d.p(3, 'SL_MSRC0+7', 2.0 / 13); d.p(3, 'SL_MDST0+7', 2.0 / 28); d.p(3, 'SL_MAMT0+7', 0.72); d.p(3, 'SL_L1RATE', 0.35)
d.fade(3, 220)                                             # the canvas wobble comes in slowly with each note
d.gates(2, 7, 12, 13)
d.mind(0, '01', 'MC_TRIAD', '........', style=5)
DEMOS.append(d)

# GOLDEN HOUR: C# minor, 136. Morning after a long night: a bass that rolls, chords chopped by a gate, a harp that
# runs up and down the chords, a wide lead that sings the hook, a choir that answers it, a grand piano alone in the
# break, fifths swelling up into the drops.
d = Demo('demo_golden', 'GOLDEN HOUR', 136, 1, 'MINOR', tune=7, drop=2)
d.roles = 'DBclLVKa'
d.kit(0, 0, 0.95, 'DRUMS')
d.tk(1, 'BASS', 5, 0.80, 0.0, 0.0, 'PLASTIC')
d.tk(2, 'SAW7', 5, 0.36, 0.20, 0.40, 'GATED CHORDS')
d.tk(3, 'PLUCK', 6, 0.38, 0.45, 0.35, 'HARP', 0.3)
d.tk(4, 'WAVE', 15, 0.40, 0.40, 0.40, 'HALO LEAD')
d.tk(5, 'VOICE', 7, 0.40, 0.30, 0.55, 'CHOIR', -0.2)
d.tk(6, 'KEYS', 5, 0.40, 0.25, 0.50, 'GRAND')
d.tk(7, 'SWARM', 6, 0.32, 0.15, 0.60, 'FIFTH SKY', -0.3)
d.fx(2, 0, 'FX_CHORUS', 0.25, 0.55, 0.35, 0.9)
d.fx(4, 0, 'FX_CHORUS', 0.30, 0.50, 0.35, 0.9)
d.fx(3, 0, 'FX_DELAY', 0.375, 0.40, 0.25, 1.0)
d.p(4, 'SL_VMODE', 1.0); d.p(4, 'SL_GLIDE', 0.18); d.p(4, 'SL_CUT', 0.55)
d.p(2, 'SL_CUT', 0.50)
for t in (5, 7):
    d.p(t, 'SL_A1', 0.70); d.p(t, 'SL_R1', 0.86); d.p(t, 'SL_S1', 1.0)
d.master('M_DLY_TIME', 0.375)
drums(d, 0, 6)
PROG = [(0, 2, 4), (0, 2, 5), (2, 4, 7), (1, 3, 6)]          # C#m, A/C#, E/G#, B/D#: i VI III VII, voice-led
ROOTS = '0526'
B = 37
d.roll(1, GROOVE, B, ROOTS * 2)
d.lane(1, GROOVE, 0, 'SL_CUT', 0.15, 0.40)
d.roll(1, BUILD, B, ROOTS * 2, last='.x.x.x.x........')
d.lane(1, BUILD, 0, 'SL_CUT', 0.35, 0.65, 2)
d.roll(1, DROP, B, ROOTS * 2, last='.xxx.xxx.xxo.ooo')
d.roll(1, BUILD2, B, '55556666', last='.xxx.xxx........')
d.roll(1, DROP2, B, ROOTS * 2, pat='.xxx.xxo.xxx.xxx', last='.xxx.xxx.xxx.uuu')
d.roll(1, TWIST, B, ROOTS * 2, pat='x-.x..x.x-.x....')
# the gated chords: sixteenths with holes, the filter opens through the build
GATE = 'x.xx.xx.x.xx.x.x'
for c in (GROOVE, BUILD, DROP, DROP2): voiced(d, 2, c, 49, PROG * 2, rhythm=GATE)
d.lane(2, BUILD, 0, 'SL_CUT', 0.35, 0.80, 2)
voiced(d, 2, TWIST, 49, PROG * 2, rhythm='x-------x---x---')
# the harp: up and down each chord
for c in (INTRO, GROOVE, DROP2): d.mel(3, c, 61, arp(PROG * 2, (0, 1, 2, 1)))
d.mel(3, BREAK, 61, arp(PROG * 2, (0, 2, 1, 2)))
# the hook
HOOK = bars('4---2---0-2-4---', '5-------4-2-0---', '4---2---4-5-7---', '6-------5-4-3---',
            '4---2---0-2-4---', '5-------4-2-0---', '2---4---5-4-2---', '1-------0-------')
d.mel(4, DROP, 61, HOOK)
d.mel(4, DROP2, 61, HOOK)
d.mel(4, TWIST, 61, bars('4-------------..', '5-------4-------', '2-------------..', '1-------0-------') * 2)
# the choir answers in long notes
d.mel(5, DROP, 49, bars('................', '0---------------', '................', '1---------------',
                        '................', '0---------------', '................', '6---------------'))
d.mel(5, DROP2, 49, bars('0---------------', '2---------------', '2---------------', '1---------------',
                         '0---------------', '2---------------', '4---------------', '3---------------'))
# the piano alone in the break
voiced(d, 6, BREAK, 49, PROG * 2, rhythm='x-------x-----x-')
# fifths swelling into the drops
for c in (BUILD, BUILD2): d.mel(7, c, 49, '0' + '-' * 127)
d.mel(7, INTRO, 49, '.' * 64 + '0' + '-' * 63)
d.tricks(0, DROP, '.' * 60 + 'SSSS' + '.' * 60 + 'RRRR')
d.tricks(0, BUILD, 'B' + '.' * 127)
d.tricks(0, BUILD2, 'B' + '.' * 127)
d.tricks(0, BREAK, '.' * 120 + 'FFFFFFFF')
d.tricks(0, DROP2, '.' * 56 + 'LLLLLLLL' + '.' * 56 + 'PPPPPPPP')
d.tricks(0, TWIST, '.' * 56 + 'DDDDDDDD' + '.' * 56 + 'TTTTTTTT')
d.steps_mod(0, DROP, 2, every=4, start=3, chance=85, dev=25)    # now and then an off-beat hat drops out
d.row(0, GROOVE, 2, swing=30)
d.lock_notes(4, DROP, 0, 'SL_CUT', 0.80, every=4, start=3)
d.gates(3, 4, 8, 9)
d.mind(1, '0526', 'MC_TRIAD', '.cc.....', style=4)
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
