#!/bin/sh
# Measure every synth preset's loudness (one held C4 on track 3, the demo stopped) and write
# firmware/mantris/ptrim.inc so that all of them play at one loudness. Builds the firmware with an empty trim first, and again with the new one.
# sh tools/trim.sh check: measures the build as it is and lists what stands out, writes nothing
set -e
cd "$(dirname "$0")/.."
NODE=${NODE:-/opt/homebrew/opt/node/bin/node}
O=build/trim; rm -rf $O; mkdir -p $O
[ "$1" = check ] || echo 'static const uint8_t PTRIM[1] = { 0 };' > firmware/mantris/ptrim.inc
sh tools/build.sh >/dev/null
one() {  # engine k, preset m
  k=$1; m=$2; n=$(( (k - 2 + 26) % 26 ))
  # (a button's value is 0: above 0.5 the firmware takes it for a click on the display)
  # F2 on the start screen: a new song (nothing plays); K2 SOUND, the third track, SHIFT + F2 to the engine, DATA to the preset
  EV="0.05,3,1,1,0;0.06,3,1,0,0;0.2,3,11,1,0;0.21,3,11,0,0;0.25,4,4,1,1;0.3,4,4,1,1;0.33,3,6,1,0"; [ $n -eq 0 ] && n=26
  t=0.35; i=0; while [ $i -lt $n ]; do EV="$EV;$t,3,1,1,0;$t,3,1,0,0"; t=$(echo "$t+0.01"|bc); i=$((i+1)); done
  EV="$EV;0.65,3,6,0,0"; t=0.7; i=0; while [ $i -lt $m ]; do EV="$EV;$t,4,6,1,1"; t=$(echo "$t+0.01"|bc); i=$((i+1)); done
  EV="$EV;1.0,2,12,1,0.8;3.5,2,12,0,0"
  $NODE tools/render.mjs build/mantris.wasm $O/p_${k}_$m.wav 4 "$EV" "" >/dev/null
}
python3 - > $O/list <<'P'
import re
s = open('firmware/mantris/song.c').read()
s = s[s.index('static const preset_def PRESETS[]'):s.index('#define NPRESET')]
cnt = {}
for e in re.findall(r'\{ "[^"]*", (E_[A-Z0-9]+),', s):
    cnt[e] = cnt.get(e, -1) + 1; print(e, cnt[e])
P
ENG="E_DRUM E_BASS E_WAVE E_SAW7 E_FM4 E_VOICE E_PLUCK E_PAD E_GRAIN E_OBJ E_SWARM E_ORBIT E_RAIN E_INSECT E_BOW E_BLOW E_CHAOS E_BYTE E_KEYS E_ORGAN E_STRINGS E_CHIP E_METAL E_CHOP E_CANVAS E_COMPASS"
j=0
while read e m; do
  k=0; for x in $ENG; do [ $x = $e ] && break; k=$((k+1)); done
  [ $e = E_OBJ ] && continue
  one $k $m & j=$((j+1)); [ $((j % 8)) -eq 0 ] && wait
done < $O/list
wait
CHECK=$1 python3 - <<'P'
import wave, struct, math, os
ENG = "E_DRUM E_BASS E_WAVE E_SAW7 E_FM4 E_VOICE E_PLUCK E_PAD E_GRAIN E_OBJ E_SWARM E_ORBIT E_RAIN E_INSECT E_BOW E_BLOW E_CHAOS E_BYTE E_KEYS E_ORGAN E_STRINGS E_CHIP E_METAL E_CHOP E_CANVAS E_COMPASS".split()
rows = [l.split() for l in open('build/trim/list')]
loud = []; peak = {}
for e, m in rows:
    if e == 'E_OBJ': loud.append(None); continue
    w = wave.open('build/trim/p_%d_%s.wav' % (ENG.index(e), m)); sr = w.getframerate(); n = w.getnframes()
    d = struct.unpack('<%dh' % (n * 2), w.readframes(n)); M = [(d[i] + d[i + 1]) / 65536 for i in range(0, len(d), 2)]
    seg = M[int(1.0 * sr):int(3.5 * sr)]; h = sr // 10
    best = max(math.sqrt(sum(v * v for v in seg[i:i + h]) / h) for i in range(0, len(seg) - h, h // 2))
    loud.append(best); peak[e, m] = max(abs(x) for x in d) / 32768
vals = sorted(v for v in loud if v and v > 1e-4); target = vals[len(vals) // 2]
out = []
for (e, m), v in zip(rows, loud):
    if v is None or v < 1e-4: out.append(0); continue
    g = min(8.0, max(1 / 8.0, target / v)); x = 0.5 + math.log2(g) / 8
    out.append(max(1, min(255, int(round(x * 255)))))
    if g > 2.5 or g < 0.4: print('%-8s %2s loud %.4f peak %.2f trim x%.2f' % (e, m, v, peak[e, m], g))
if os.environ.get('CHECK') == 'check': raise SystemExit('target %.4f, %d presets' % (target, len(out)))
with open('firmware/mantris/ptrim.inc', 'w') as f:
    f.write('/* made by tools/trim.sh: do not edit here */\nstatic const uint8_t PTRIM[%d] = {\n' % len(out))
    for i in range(0, len(out), 20): f.write('  ' + ', '.join(str(x) for x in out[i:i + 20]) + ',\n')
    f.write('};\n')
print('target %.4f, %d presets' % (target, len(out)))
if len(set(out)) < 20: raise SystemExit('every preset sounds alike: the steps in one() do not reach them any more')
P
sh tools/build.sh | grep built
