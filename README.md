# MANTRIS

A groovebox firmware for the VIBE FM (SDK 29, wasm). Eight tracks, twenty-six sound engines, thirty effects, a chord brain, a clip and scene sequencer, live tricks on the pads and a second screen full of pictures that move with the music. It starts playing a demo the moment it loads; touch anything to take over.

**Play it in the browser:** https://play.thefirmwarehub.com/?fw=mantris  
**Site, manual and cheat sheet:** https://xforsa.github.io/mantris/ ([manual](https://xforsa.github.io/mantris/manual/en.html), [cheat sheet](https://xforsa.github.io/mantris/#cheat))  
**Download:** `mantris.wasm` and `mantris.zip` (for the VIBE FM plugin: drop it onto its window) from the [latest release](https://github.com/Xforsa/mantris/releases/latest).

## Build

```sh
sh tools/build.sh
```

Needs a checkout of the VIBE FM SDK next to this folder (`../mantris-sdk`, or set `SDK=`) and Zig 0.13. The result is `build/mantris.wasm`.

## Sound

Twenty-six engines, any engine on any track:

| Engine | What it is |
|---|---|
| DRUM | eight synthesized sounds per kit (kick, snare, rim, hat, clap, tom, perc, cymbal, fx), three models each, round robin, hat choke |
| BASS | a saw that turns square, a second saw, sub, drive, accent, glide |
| WAVE | 24 wavetables, one you draw and four you build in LAB, two warps in a row per oscillator (ten modes each), unison up to 7 |
| SAW7 | seven detuned saws, a second oscillator for intervals |
| FM4 | four operators, eleven algorithms, feedback |
| VOICE | formant voice: two vowels and a morph, breath, talk, vibrato |
| PLUCK | string and modal models: string, nylon, bar, bell, wood, glass, steel |
| PAD | PWM and ensemble pad |
| GRAIN | granular cloud over choir, bells, wind, or four bars of your own song (resample) |
| OBJECTS | objects dropped onto a surface: glass, tin, wood, stone and more, bouncing in time with the song |
| SWARM | up to 24 partials thrown out of an emitter and pulled toward a target (harmonics, odd, octaves, fifths, chord, cluster, bell) |
| ORBIT | up to five planets on polyrhythmic orbits; each rings a pitched FM ping when it crosses the beam |
| RAIN | drops on water, leaves, a tin roof, glass or wood, free or in time, with wind and a downpour |
| INSECT | crickets, cicadas, katydids, bees, mosquitoes or frogs, free or in time |
| BOW | a bowed string with pressure, speed and position, and a string, wood, glass or metal body |
| BLOW | a blown pipe: flute, pan pipe, ocarina or high whistle |
| CHAOS | an oscillator riding a Lorenz, Rossler or Thomas attractor, with fold and stereo |
| BYTE | eight one-line formulas played as notes, with bits and octave |
| KEYS | electric pianos: tine, reed, sticky, felt, grand, with bark, tremolo and stretched tuning |
| ORGAN | drawbar registers on wheels, a combo or pipes, key click, percussion, a rotor |
| STRINGS | a section: strings, cello, choir, brass or everything, with swell and bloom |
| CHIP | an 8-bit voice with the fast arpeggios, a drum drop and crunch |
| METAL | twelve resonators: gamelan, gong, kalimba, bell, bowl, steel pan, beating in pairs |
| CHOP | slices a voice, a break, stabs, your resample or the audio input into 4, 8 or 16 |
| CANVAS | four emitters spray grains over a source laid out as lanes; you place them on the SOUND page |
| COMPASS | four spectra in the corners of a square and a point that travels between them |

LAB (SHIFT + F3 on a WAVE track) builds a wavetable out of two others. Layer them in eight ways (stack, morph, spectral blend, ring, FM, vocode, splice, max), then fold and crush, then shape the spectrum (tilt, odd against even, smooth, shift, phase), and sweep any one step across the 16 frames. The recipes live in the song; four LAB tables per song.

Every synth track has eleven filter types, two envelopes, two LFOs (with a shape you draw and a fade in), an eight-slot mod matrix and four macros. 276 sounds come built in, at least eight per engine.

MIND, the chord brain (MENU twice): up to eight chords walk under the song, picked by hand or rolled in one of eight styles. Each track follows its own way: MOVE shifts the melody along the scale, CHORD pulls notes to the nearest chord tone, BASS plays the root. Hold pads 1-8 to jump to a chord live.

Drums: 16 kits. Each drum track can morph toward a second kit B, by a fixed amount, by how hard you hit, or wandering a little on every hit.

Three inserts per track from 30 effects (distortion, crush, EQ, chorus, phaser, flanger, frequency shift, compressor, delay, freeze, twist, gate, wide, push, space, pump, resonate: six strings tuned to the key, motion: a filter that sweeps with the tempo and morphs low / band / high / notch, cosmos: a long drifting hall, transient, tape, lossy, spiral, grind, grains, vowel, tremolo, amp, blur, and catch: it loops the moment you just heard), plus delay and reverb sends and a master chain.

Eight tunings around the song's key: equal, just, Pythagorean, meantone, quarter tones on the third and seventh, slendro, pelog, stretched, plus a global offset in cents.

## Sequencer

- 8 tracks x 8 clips x 8 rows x up to 128 steps. On drums a row is a sound; on melodic tracks a row is a pitch.
- Every row has its own length, rate, direction (forward, backward, ping-pong, random, pendulum, walk) and swing, so rows can run against each other.
- Seven meters: 4/4, 3/4, 5/4, 7/8, 6/8, 7/4, 9/8.
- Per step: velocity, length, pitch, repeats, chance, conditions (first, not first, every n of m, fill), micro timing.
- Up to four parameter locks per step: hold a step, go to a sound page, turn a knob.
- Draw a curve over the steps on the stage: each playing step gets a lock for the last knob you turned.
- 26 tools that rewrite a row, previewed live, kept with ENTER. Generators: rhythm, seed, shape, stacks, euclid, roller (a bass between the kicks), acid (a line with accents and slides). Transformations: arpeggiate, chop, connect, glissando, LFO, ornament, quantize, recombine, span, strum, time warp, velocity, echo, octaves, fill (roll, rise, stutter or gap), kotekan (an interlocking second part), fold to scale, reverse, humanize.
- Copy and paste pages, double the clip, duplicate or solo a row, undo.
- Record from the keys and knobs while playing, fold to scale (24 scales).
- Scenes with follow actions, so a song can play itself; a scene can stop the tracks it holds no clip for.
- Two automation lanes per clip; one can hold tricks and BUILD, recorded by holding a trick pad with REC on.
- Pad layouts: 16 steps of a row, ROWS (top eight pick and play rows, bottom eight are steps), SLICES (16 places in the sound for GRAIN and wavetable tracks).

## Performance

Sixteen tricks on the pads of the FX page (freeze, stutter, dive, four gates with sixteen rhythms to pick from, filters, reverse, tape stop and more), BUILD and DROP (SHIFT + REC, SHIFT + STOP), and a clip view where the top pads launch scenes and the bottom pads mute tracks.

## Outside

MIX, F6 pressed again (OUTSIDE):
- MIDI OUT: off, notes (channel = track, drums on the usual drum notes), or notes plus clock and start / stop.
- CV GATE: one track's notes on CV OUT (1 V per octave) and GATE OUT.
- PEDAL: the switch starts and stops, builds and drops, stutters or fills; the expression pedal is the track's first macro.
- OUTPUTS: on a host with more outputs, every track also on its own pair (OUT 3/4 track 1, OUT 5/6 track 2 ...).

SHIFT + F5 on MIX records the master into `mantris take.wav` on the card; again stops it. Taps work too: the page tabs and the track in the header.

## Stage (960 x 540)

Click the title to switch views, wheel to change the picture, SHIFT + wheel for the palette.

- CANVAS: one lane per track with its recent history; touch a lane to play it in the song's scale.
- VISION: a picture with the clips, the four macros and the sixteen tricks under your fingers.
- DRAW: draw the wavetable, the two LFO shapes and the curve over the steps.
- PICTURE: a show for a projector. A picture, a look over it (mirror, quad, kaleido, tunnel, split, mosaic) and a shape in lines in front (tunnel, stars, horizon, solids, orbits, scope, ridges, mandala, rain). The music changes one layer every eight bars and cuts with a flash on drops and new scenes; the wheel and a click take it over.

Eleven pictures react to the music: WARP, SKIN, SMOKE, SWARM, SILK, JULIA, MIRROR, SCOPE, TERRAIN, CELLS, VINE. The display shows the same picture dimmed behind the controls, and every sound page draws what its knobs do.

## Demos

Eight demo projects, each in its own style, meter and tuning: ELECTRIC MONK (7/4), NIGHT DRIVE (3/4), SERPENT (9/8), ROTOR SERMON (6/8), IRON LOTUS (7/8), VECTOR TIDE (5/4), GOLDEN HOUR, NEON SPIDER. Together they use every meter and tuning, nearly every engine and MIND style, and every sequencer trick (conditions, chance, locks, offsets, directions, rates, swing, groups, LFO fade).

A knob the clip automates shows a cyan AUTO tag; turn it and the clip's movement pauses until the clip starts again. Tricks the clip plays light up cyan on FX, and pressing a trick pad pauses them the same way.

It opens on a start screen and stays quiet until you pick: CONTINUE (your saved song), NEW SONG, one of the demos (it plays by itself until you touch anything) or HOW TO PLAY. On MIX, SHIFT + F6 comes back to it.

## Controls

HOME shows what every control does on the current page. Everything is in the [manual](https://xforsa.github.io/mantris/manual/en.html) and on one page in the [cheat sheet](https://xforsa.github.io/mantris/#cheat).

## Site

`sh tools/make_shots.sh` makes the screens in `docs/shots` from the build, `sh tools/make_site.sh` puts the site together in `build/site` (GitHub Pages deploys it from `site/`). `fmhub.json` and `docs/card.png` are the card on The Firmware Hub.

## License

MIT, see LICENSE.
