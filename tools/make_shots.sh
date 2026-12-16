#!/bin/sh
# The screens for the guide and the site: docs/shots/*.png from build/mantris.wasm.
# The screens come from tools/shots.txt (the first demo playing) and tools/first-track.txt (a song made from nothing), tools/scenes.txt (its scenes),
# played with the VIBE's own controls by tools/scenario.mjs; the stage from tools/stage-shot.mjs
set -e
cd "$(dirname "$0")/.."
N=/opt/homebrew/opt/node/bin/node; W=build/mantris.wasm; O=docs/shots; mkdir -p $O
rm -f $O/*.png
$N tools/scenario.mjs $W tools/shots.txt $O plain >/dev/null
$N tools/scenario.mjs $W tools/first-track.txt $O plain >/dev/null
$N tools/scenario.mjs $W tools/scenes.txt $O plain >/dev/null
P="0.5,3,24,1,0;0.55,3,24,0,0"            # PUSH on the start screen: the first demo plays
T="4.8,3,8,1,1;4.85,3,7,1,1"              # OCT+ OCT-: the demo hands over, so the views stay where they are tapped
s() { $N tools/stage-shot.mjs $W $O/$1.png $2 "$P;$T${3:+;$3}" >/dev/null; }
s stage-perform 8
s stage-play 8 "5,19,0,1,69921;5.05,19,2,0,69921"
s stage-draw 8 "5,19,0,1,70005;5.05,19,2,0,70005"
s stage-show 8 "5,19,0,1,70088;5.05,19,2,0,70088"
s stage-clips 24 "5,3,10,1,0;5.05,3,10,0,0;5.2,3,3,1,0;5.25,3,3,0,0;5.4,3,3,1,0;5.45,3,3,0,0;5.6,4,0,0,1"
echo "$O"
