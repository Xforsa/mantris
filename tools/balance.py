#!/usr/bin/env python3
"""Balance the demos: render every track of every demo alone, measure its loudness where it plays (the build scenes
are left out: the riser is on the master), and set its level so that it meets the loudness of its role.
Writes tools/demo_levels.json; then run tools/demos.py and build again. Run from the repo: python3 tools/balance.py"""
import json, math, os, struct, subprocess, sys, wave
from concurrent.futures import ThreadPoolExecutor
NODE = os.environ.get('NODE', '/opt/homebrew/opt/node/bin/node')
TARGET = {'B': 0.15, 'L': 0.10, 'A': 0.085, 'a': 0.07, 'l': 0.065, 'V': 0.065, 'P': 0.05, 'F': 0.05, 'K': 0.05,
          'J': 0.11, 'G': 0.07, 'S': 0.065, 'C': 0.05, 'O': 0.075, 'H': 0.06, 'b': 0.10, 'X': 0.04, 'N': 0.045, 's': 0.04,
          'M': 0.065, 'c': 0.05}
CHECK = 'check' in sys.argv                     # measure and print, write nothing
ONLY = [int(x) for x in sys.argv[1:] if x != 'check']   # balance only these demos (by number); all when none given
BARS = [8, 8, 8, 16, 8, 8, 16, 8]
roles = json.load(open('build/demo_roles.json'))
os.makedirs('build/bal', exist_ok=True)
lv_path = 'tools/demo_levels.json'
levels = json.load(open(lv_path)) if os.path.exists(lv_path) else {}


def render(k, t):
    ev = ''.join('%.3f,4,6,0,1;' % (0.01 + i * 0.002) for i in range(k))      # the start screen: DATA to demo k, ENTER
    ev += '0.03,3,9,1,0;0.035,3,9,0,0;0.05,3,13,1,0;0.055,3,13,0,0'      # and K4: MIX, where a pad solos a track
    ev += ';0.6,1,%d,1,1;0.65,1,%d,0,0' % (8 + t, 8 + t)
    out = 'build/bal/d%d_t%d.wav' % (k, t)
    sc = roles[k].get('scenes', BARS); bar = 240.0 / roles[k]['bpm'] * roles[k].get('bpb', 16) / 16
    subprocess.run([NODE, 'tools/render.mjs', 'build/mantris.wasm', out, '%.1f' % (sum(sc) * bar + 1), ev, ''],
                   stdout=subprocess.DEVNULL, check=True)
    w = wave.open(out); sr = w.getframerate(); n = w.getnframes()
    d = struct.unpack('<%dh' % (n * 2), w.readframes(n)); M = [(d[i] + d[i + 1]) / 65536 for i in range(0, len(d), 2)]
    best, start = 0.0, 0.0
    if 'scenes' in roles[k]:                    # the newer demos: per bar, the loud end of where the track plays
        per = []; rise = set(); at = 0           # the build scenes and the bar after: the riser on the master sounds there for every track
        for i, b in enumerate(sc):
            if len(sc) == 8 and i in (2, 5): rise |= set(range(int(at), int(at + b) + 1))
            at += b
        for b0 in range(1, int(sum(sc))):
            if b0 in rise: continue
            x = M[int(b0 * bar * sr):int((b0 + 1) * bar * sr):4]
            if x: per.append(math.sqrt(sum(v * v for v in x) / len(x)))
        per = sorted(v for v in per if v > 0.002)
        return k, t, per[int(len(per) * 0.8)] if per else 0.0
    for s, b in enumerate(sc):
        if 'scenes' not in roles[k] and s in (2, 5): start += b * bar; continue
        x = M[max(int(start * sr), sr):int((start + b * bar) * sr)]
        if x: best = max(best, math.sqrt(sum(v * v for v in x) / len(x)))
        start += b * bar
    return k, t, best


jobs = [(k, t) for k in range(len(roles)) for t in range(1, 8) if not ONLY or k in ONLY]
with ThreadPoolExecutor(8) as ex:
    res = list(ex.map(lambda a: render(*a), jobs))
for k, t, r in res:
    d = roles[k]; role = d['roles'][t]; cur = d['levels'][str(t)]
    if role == 'D': continue
    want = TARGET.get(role)
    if not want or r < 1e-4: print('%-15s %d %s silent' % (d['fn'], t, role)); continue
    full = cur * want / r
    new = max(0.05, min(1.0, full))
    levels.setdefault(d['fn'], {})[str(t)] = round(new, 3)
    if 'scenes' in d and role not in 'Dc' and full > 1.0:     # a sound too quiet at full level: its trim goes up
        boost = levels[d['fn']].get(str(t) + 'x', 0.0) + math.log2(full) / 8
        levels[d['fn']][str(t) + 'x'] = round(min(0.4, boost), 3)
    flag = '  <- capped' if new >= 1.0 else ''
    print('%-15s %d %s rms %.3f level %.2f -> %.2f%s' % (d['fn'], t, role, r, cur, new, flag))
if not CHECK: json.dump(levels, open(lv_path, 'w'), indent=1, sort_keys=True)
