#!/bin/sh
# The demos for the site: each demo rendered through its arrangement, about 45 seconds up into the first drop kept, encoded as site/media/<name>.m4a (macOS afconvert). Also keeps the full renders in build/demos/.
set -e
cd "$(dirname "$0")/.."
NODE=${NODE:-/opt/homebrew/opt/node/bin/node}
mkdir -p build/demos
python3 - <<'P' > build/demos/list
import json
for k, d in enumerate(json.load(open('build/demo_roles.json'))): print(k, d['bpm'], d['fn'], '%.2f' % (d['bars'] * d['bpb'] / 16 * 240 / d['bpm']))
P
python3 - <<'P' > build/demos/names
import re
s = open('firmware/mantris/demos.inc').read()
for n in re.search(r'DEMO_NAMES\[NDEMO\] = \{ (.*) \};', s).group(1).split(', '): print(n.strip('"').lower().replace(' ', '-'))
P
while read k bpm fn len; do
  EV=""                    # the start screen opens on the first demo: DATA k steps down, then ENTER
  i=0; while [ $i -lt $k ]; do EV="$EV$(echo "0.01+$i*0.002" | bc),4,6,0,1;"; i=$((i+1)); done
  EV="${EV}0.03,3,9,1,1;0.035,3,9,0,1"
  secs=$(echo "$len+3" | bc)
  $NODE tools/render.mjs build/mantris.wasm build/demos/full$k.wav $secs "$EV" "" >/dev/null &
done < build/demos/list
wait
k=0; while read name; do
  len=$(sed -n "$((k+1))p" build/demos/list | cut -d' ' -f4)
  python3 - build/demos/full$k.wav build/demos/cut$k.wav $k <<'P'
import sys, wave, struct, json
# the site plays up to 45 seconds: whole bars from after the intro to eight bars into the first drop, faded in and out
src, dst, k = sys.argv[1], sys.argv[2], int(sys.argv[3])
r = json.load(open('build/demo_roles.json'))[k]; sc = r['scenes']; bar = 240.0 / r['bpm'] * r['bpb'] / 16
end = sum(sc[:3]) + min(8, sc[3]); start = max(sc[0], end - max(4, round(45.0 / bar / 4) * 4))     # never the intro
w = wave.open(src); sr = w.getframerate()
a, b = int((0.05 + start * bar) * sr), int((0.05 + end * bar + 1.5) * sr); b = min(b, w.getnframes()); w.setpos(a); n = b - a
d = list(struct.unpack('<%dh' % (n * 2), w.readframes(n))); f, fi = int(3.0 * sr), int((0.6 if start else 0.0) * sr)
for i in range(f):
    g = i / f; j = n - 1 - i; d[2 * j] = int(d[2 * j] * g); d[2 * j + 1] = int(d[2 * j + 1] * g)
for i in range(fi):
    g = i / fi; d[2 * i] = int(d[2 * i] * g); d[2 * i + 1] = int(d[2 * i + 1] * g)
o = wave.open(dst, 'w'); o.setnchannels(2); o.setsampwidth(2); o.setframerate(sr); o.writeframes(struct.pack('<%dh' % len(d), *d))
P
  afconvert -f m4af -d aac -b 160000 build/demos/cut$k.wav site/media/$name.m4a
  echo "site/media/$name.m4a"
  k=$((k+1))
done < build/demos/names
# the waveform the site's player draws: 300 bars per demo, one character each, and the length
python3 - <<'P'
import wave, struct, json
names = open('build/demos/names').read().split(); out = {}
for k, name in enumerate(names):
    w = wave.open('build/demos/cut%d.wav' % k); n = w.getnframes(); sr = w.getframerate()
    d = struct.unpack('<%dh' % (n * 2), w.readframes(n)); m = [abs(x) for x in d[::2]]
    bins = [max(m[i * len(m) // 300:(i + 1) * len(m) // 300] or [0]) for i in range(300)]; top = max(bins) or 1
    out[name] = {'d': round(n / sr, 1), 'p': ''.join(chr(48 + round(60 * b / top)) for b in bins)}
json.dump(out, open('site/media/peaks.json', 'w'), separators=(',', ':'))
print('site/media/peaks.json')
P
