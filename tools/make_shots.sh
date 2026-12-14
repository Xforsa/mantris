#!/bin/sh
# The screens for the guide and the site: docs/shots/*.png from build/mantris.wasm
set -e
cd "$(dirname "$0")/.."
W=build/mantris.wasm; O=docs/shots; mkdir -p $O
P="0.2,3,2,1,1;0.25,3,2,0,1"   # F3 on the start screen: the first demo plays
d() { /opt/homebrew/opt/node/bin/node tools/screen-shot.mjs $W $O/$1.png $2 "$P${3:+;$3}" >/dev/null; }
s() { /opt/homebrew/opt/node/bin/node tools/stage-shot.mjs $W $O/$1.png $2 "$P${3:+;$3}" >/dev/null; }
/opt/homebrew/opt/node/bin/node tools/screen-shot.mjs $W $O/home.png 2 >/dev/null
/opt/homebrew/opt/node/bin/node tools/screen-shot.mjs $W $O/howto.png 2 "1,3,3,1,1;1.1,3,3,0,1" >/dev/null
A="4,4,4,1,1"            # ENC A one track on
d start 6
d sound-wave 7 "5,4,4,1,1;5.1,4,4,1,1;5.2,4,4,1,1"
d sound-filter 7 "5,4,4,1,1;5.1,4,4,1,1;5.2,4,4,1,1;5.5,3,4,1,1"
d sound-drum 7 "5,3,2,1,1"
d sound-morph 7 "5,3,2,1,1"
d sound-grain 7 "5,4,4,1,1;5.1,4,4,1,1;5.2,4,4,1,1;5.3,4,4,1,1;5.4,4,4,1,1;5.5,4,4,1,1"
d sound-pluck 7 "5,4,4,1,1;5.1,4,4,1,1;5.2,4,4,1,1;5.3,4,4,1,1;5.4,4,4,1,1"
d env 7 "5,4,4,1,1;5.1,4,4,1,1;5.2,4,4,1,1;5.5,3,11,1,1"
d mod 7 "5,4,4,1,1;5.1,4,4,1,1;5.2,4,4,1,1;5.5,3,12,1,1;5.7,3,2,1,1"
d mix 7 "5,3,13,1,1"
d tuning 7 "5,3,13,1,1;5.2,3,3,1,1"
d fx 7 "5,4,4,1,1;5.1,4,4,1,1;5.2,4,4,1,1;5.3,3,14,1,1"
d fx-trick 7 "5,4,4,1,1;5.1,4,4,1,1;5.2,4,4,1,1;5.3,3,14,1,1;6.6,1,0,1,1"
d seq 7 "5,3,15,1,1"
d seq-rows 7 "5,3,15,1,1;5.5,3,6,1,1;5.6,3,19,1,1;5.7,3,6,0,1"
d seq-tools 7 "5,4,4,1,1;5.3,3,15,1,1;5.4,3,5,1,1;5.5,4,6,1,1;5.5,4,6,1,1;5.5,4,6,1,1;5.5,4,6,1,1;5.6,3,9,1,1"
d clips 7 "5,3,19,1,1"
d help 7 "5,3,15,1,1;5.5,3,17,1,1"
d help-sound 7 "5,3,17,1,1"
d help-clips 7 "5,3,19,1,1;5.5,3,17,1,1"
d stopped 9 "6,3,22,1,1"
# the new engines: track 3 (WAVE), SHIFT + F2 steps the engine forward, then a chord so the picture moves
x() { n=$(( ($2 - 5 + 26) % 26 )); E="5,4,4,1,1;5.1,4,4,1,1;5.2,4,4,1,1;5.3,3,6,1,1"; t=5.35; i=0
  while [ $i -lt $n ]; do E="$E;$t,3,1,1,1;$t,3,1,0,1"; t=$(echo "$t+0.01"|bc); i=$((i+1)); done
  d $1 8 "$E;5.6,3,6,0,1;6,2,12,1,0.8;6,2,16,1,0.7;6,2,19,1,0.7"; }
x sound-swarm 10; x sound-orbit 11; x sound-rain 12; x sound-insect 13
x sound-bow 14; x sound-blow 15; x sound-chaos 16; x sound-byte 17
x sound-keys 18; x sound-organ 19; x sound-strings 20; x sound-chip 21; x sound-metal 22; x sound-chop 23; x sound-canvas 24; x sound-compass 25
d mind 9 "4,3,13,1,1;4.1,3,13,0,1;4.3,3,6,1,1;4.35,3,5,1,1;4.4,3,5,0,1;4.5,3,6,0,1;7,3,19,1,1;7.1,3,19,0,1;7.3,3,19,1,1;7.4,3,19,0,1"
# LAB on track 4 made a WAVE track (SHIFT + F2 twenty-three times from VOICE), put on osc A, a chord
L="5,4,4,1,1;5.1,4,4,1,1;5.2,4,4,1,1;5.3,3,6,1,1"; t=5.35; i=0
while [ $i -lt 23 ]; do L="$L;$t,3,1,1,1;$t,3,1,0,1"; t=$(echo "$t+0.01"|bc); i=$((i+1)); done
d lab 8 "$L;5.6,3,2,1,1;5.61,3,2,0,1;5.65,3,6,0,1;5.7,3,9,1,1;5.75,3,9,0,1;6,2,12,1,0.8;6,2,16,1,0.7"
d outside 7 "5,3,13,1,1;5.2,3,5,1,1;5.25,3,5,0,1;5.3,3,5,1,1;5.35,3,5,0,1"
d clips-scene 7 "5,3,19,1,1;5.05,3,19,0,1"
T="4.8,3,8,1,1;4.85,3,7,1,1"   # OCT+ OCT-: the demo hands over, so the views stay where they are clicked
s stage-canvas 8 "$T"
s stage-vision 8 "$T;5,19,0,1,82020"
s stage-draw 8 "$T;5,19,0,1,82020;5.2,19,0,1,82020"
s stage-picture 8 "$T;5,19,0,1,82020;5.2,19,0,1,82020;5.4,19,0,1,82020"
echo "$O"
