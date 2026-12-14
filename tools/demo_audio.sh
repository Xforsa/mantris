#!/bin/sh
# The demos for the site: each demo rendered once through its whole arrangement, with a fade at the end, encoded as site/media/<name>.m4a (macOS afconvert). Also keeps the full renders in build/demos/.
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
  python3 - build/demos/full$k.wav build/demos/cut$k.wav $len <<'P'
import sys, wave, struct
src, dst, ln = sys.argv[1], sys.argv[2], float(sys.argv[3])
w = wave.open(src); sr = w.getframerate()
a, b = int(0.05 * sr), int((ln + 2.0) * sr); b = min(b, w.getnframes()); w.setpos(a); n = b - a
d = list(struct.unpack('<%dh' % (n * 2), w.readframes(n))); f = int(3.0 * sr)
for i in range(f):
    g = i / f; j = n - 1 - i; d[2 * j] = int(d[2 * j] * g); d[2 * j + 1] = int(d[2 * j + 1] * g)
o = wave.open(dst, 'w'); o.setnchannels(2); o.setsampwidth(2); o.setframerate(sr); o.writeframes(struct.pack('<%dh' % len(d), *d))
P
  afconvert -f m4af -d aac -b 160000 build/demos/cut$k.wav site/media/$name.m4a
  echo "site/media/$name.m4a"
  k=$((k+1))
done < build/demos/names
