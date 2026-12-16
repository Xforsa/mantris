#!/usr/bin/env python3
"""Every instrument, every preset: does the SOUND picture follow the sound?

Plays the first demo, puts each engine on track 7, steps DATA through its presets, plays a note on each and shoots the
screen. Then it compares the picture area between neighbouring presets and flags engines whose picture hardly changes
while the preset does. Writes contact sheets (one row of five per engine) to look at by eye.

  python3 tools/audit_pictures.py [build/mantris.wasm] [build/audit]
"""
import os, subprocess, sys
from PIL import Image, ImageChops, ImageStat

ENGINES = ("DRUM BASS WAVE SAW7 FM4 VOICE PLUCK PAD GRAIN OBJECTS SWARM ORBIT RAIN INSECT BOW BLOW CHAOS BYTE "
           "KEYS ORGAN STRINGS CHIP METAL CHOP CANVAS COMPASS").split()
N = 10            # presets per engine
LOW = 3.0         # mean pixel difference under this between two presets: the picture did not follow

wasm = sys.argv[1] if len(sys.argv) > 1 else 'build/mantris.wasm'
out = sys.argv[2] if len(sys.argv) > 2 else 'build/audit'
os.makedirs(out, exist_ok=True)
for f in os.listdir(out):
    if f.endswith('.png'): os.remove(os.path.join(out, f))

lines = ['PUSH', 'WAIT 4', 'A 6']
for e, n in enumerate(ENGINES):
    if e == 0: continue
    x, y = (e % 5) * 96 + 48, 88 + (e // 5) * 21 + 10          # the instrument grid on SOUND
    lines += ['K 2', 'PUSH', f'TAP {x} {y}', f'TAP {x} {y}', 'F 1', 'WAIT 0.5']
    for k in range(N):
        lines += ['DATA 1', 'WAIT 1.2', 'KEY 52', f'SHOT {n}-{k}']
scen = os.path.join(out, 'audit.txt')
open(scen, 'w').write('\n'.join(lines) + '\n')
node = '/opt/homebrew/opt/node/bin/node'
subprocess.run([node, 'tools/scenario.mjs', wasm, scen, out], check=True, stdout=subprocess.DEVNULL)
for f in os.listdir(out):                                     # 01-NAME-k.png -> NAME-k.png
    if f.endswith('.png') and f[:2].isdigit(): os.rename(os.path.join(out, f), os.path.join(out, f.split('-', 1)[1]))

box = (0, 96, 480, 246)                                       # the picture
def pic(n, k): return Image.open(f'{out}/{n}-{k}.png').convert('L').crop(box)
flag = []
for i, n in enumerate(ENGINES[1:]):
    d = [ImageStat.Stat(ImageChops.difference(pic(n, k), pic(n, k + 1))).mean[0] for k in range(N - 1)]
    same = sum(1 for v in d if v < LOW)
    print(f'{n:8s} change between presets: mean {sum(d) / len(d):5.2f}, min {min(d):5.2f}, {same} of {N - 1} look the same')
    if same > (N - 1) // 3: flag.append(n)
    if i % 5 == 0: sheet = Image.new('RGB', (5 * 192, 5 * 2 * 92))
    for k in range(N):
        a = Image.open(f'{out}/{n}-{k}.png').convert('RGB').crop((0, 66, 480, 296)).resize((192, 92))
        sheet.paste(a, ((k % 5) * 192, ((i % 5) * 2 + k // 5) * 92))
    if i % 5 == 4: sheet.save(f'{out}/sheet-{i // 5}.png')
print('look again at:', ' '.join(flag) if flag else 'none')
