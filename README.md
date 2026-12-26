# MANTRIS

A groovebox firmware for the VIBE FM (SDK 29, wasm). Eight tracks, twenty-six sound engines, thirty-two effects, a chord brain, a clip and scene sequencer, live tricks on the pads, a living picture for each engine and a second screen full of visuals that move with the music. It opens on a start screen: continue your song, start a new one, or let a demo play until you touch anything.

**Play it in the browser:** https://play.thefirmwarehub.com/?fw=mantris-vibe  
**Site, manual and cheat sheet:** https://xforsa.github.io/mantris/ ([manual](https://xforsa.github.io/mantris/manual/en.html), [cheat sheet](https://xforsa.github.io/mantris/#cheat))  
**Download:** `mantris.wasm` and `mantris.zip` (for the VIBE FM plugin: drop it onto its window) from the [latest release](https://github.com/Xforsa/mantris/releases/latest).

## Build

```sh
sh tools/build.sh
```

Needs a checkout of the VIBE FM SDK next to this folder (`../mantris-sdk`, or set `SDK=`) and Zig 0.13. The result is `build/mantris.wasm`. `node tests/scenes.mjs` listens to how long scenes play, `node tests/flow.mjs` walks the song page without touch, `node tests/macros.mjs` that every track answers the macros, `node tests/roll.mjs` rolls sounds and records notes off the grid, `node tests/pictures.mjs` that every picture moves with the sound and sleeps in silence, `node tests/knobs.mjs` that every knob of every engine, effect and page changes what is drawn, `node tests/tape.mjs` that nothing comes back when TAPE is let go after STOP, `node tests/toast.mjs` checks that messages stay readable while they fade.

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
| GRAIN | granular cloud over choir, bells, wind, four bars of your own song, or any WAV |
| OBJECTS | objects dropped onto a surface: glass, tin, wood, stone and more, bouncing in time with the song |
| SWARM | up to 24 partials thrown out of an emitter and pulled toward a target (harmonics, odd, octaves, fifths, chord, cluster, bell) |
| ORBIT | up to five planets on polyrhythmic orbits; each rings a pitched FM ping when it crosses the beam |
| RAIN | drops on water, leaves, a tin roof, glass or wood, free or in time, with wind and a downpour |
| INSECT | crickets, cicadas, katydids, bees, mosquitoes or frogs, free or in time |
| BOW | a bowed string with pressure, speed and position, and a string, wood, glass or metal body |
| BLOW | a blown pipe: flute, pan pipe, ocarina or high whistle |
| CHAOS | loops of a Lorenz, Rossler or Thomas attractor played as the wave, in tune, changing on the beat |
| BYTE | eight one-line formulas played as notes, with bits and octave |
| KEYS | electric pianos: tine, reed, sticky, felt, grand, with bark, tremolo and stretched tuning |
| ORGAN | drawbar registers on wheels, a combo or pipes, key click, percussion, a rotor |
| STRINGS | a section: strings, cello, choir, brass or everything, with swell and bloom |
| CHIP | an 8-bit voice with the fast arpeggios, a drum drop and crunch |
| METAL | twelve resonators: gamelan, gong, kalimba, bell, bowl, steel pan, beating in pairs |
| CHOP | slices a voice, a break, stabs, your song, the audio input or any WAV into 4, 8 or 16 |
| CANVAS | four emitters spray grains over a source laid out as lanes; you place them on the SOUND page |
| COMPASS | four spectra in the corners of a square and a point that travels between them |

LAB (SHIFT + F3 on a WAVE track) builds a wavetable out of two others. Layer them in eight ways (stack, morph, spectral blend, ring, FM, vocode, splice, max), then fold and crush, then shape the spectrum (tilt, odd against even, smooth, shift, phase), and sweep any one step across the 16 frames. The recipes live in the song; four LAB tables per song.

Every synth track has eleven filter types, two envelopes, two LFOs (with a shape you draw and a fade in), an eight-slot mod matrix and four macros. 292 sounds come built in, at least eight per engine. ROLL (SHIFT + ENC B on SOUND, or the button at the top) makes a sound nobody made out of two of them, as loud as a preset; turned left it goes back through the last eight, down to the one you had.

CHORDS, the chord brain (HOME page, F6; off in a new song): up to eight chords walk under the song, picked by hand or rolled in one of eight styles. Each track follows its own way: MOVE shifts the melody along the scale, CHORD pulls notes to the nearest chord tone, BASS plays the root. Hold pads 1-8 to jump to a chord live.

Drums: any of the eight slots can be any of nine drum sounds in five models each, and 20 kits are there to start from. Each drum track can morph toward a second kit B, by a fixed amount, by how hard you hit, or wandering a little on every hit.

Three inserts per track from 32 effects (distortion, crush, EQ, chorus, phaser, flanger, frequency shift, compressor, delay, freeze, pitch, gate, width, punch, reverb, pump, resonate: six strings tuned to the key, filter: one that sweeps with the tempo and morphs low / band / high / notch, big hall: a long drifting hall, transient, tape, lossy, spiral, grind, grains, vowel, tremolo, amp, blur, looper: it loops the moment you just heard, rumble: a low hall made of the track's own kick, ducked by it, and spring: two springs in a box, with the drip), plus delay and reverb sends, four gates you draw and put on any track, filters and gates that glide in and out in time, and a master chain.

Eight tunings around the song's key: equal, just, Pythagorean, meantone, quarter tones on the third and seventh, slendro, pelog, stretched, plus a global offset in cents.

## Sequencer

- 8 tracks x 8 clips x 8 rows x up to 128 steps. On drums a row is a sound; on melodic tracks a row is a pitch.
- Every row has its own length, rate, direction (forward, backward, ping-pong, random, pendulum, walk) and swing, so rows can run against each other.
- Seven meters: 4/4, 3/4, 5/4, 7/8, 6/8, 7/4, 9/8.
- Per step: velocity, length, pitch, repeats, chance, conditions (first, not first, every n of m, fill), micro timing.
- Up to four parameter locks per step: hold a step, go to a sound page, turn a knob.
- Draw a curve over the steps on the stage: each playing step gets a lock for the last knob you turned.
- 26 tools that rewrite a row, previewed live, kept with PUSH. Generators: rhythm, seed, shape, stacks, euclid, roller (a bass between the kicks), acid (a line with accents and slides). Transformations: arpeggiate, chop, connect, glissando, LFO, ornament, quantize, recombine, span, strum, time warp, velocity, echo, octaves, fill (roll, rise, stutter or gap), kotekan (an interlocking second part), fold to scale, reverse, humanize.
- Copy and paste pages, double the clip, duplicate or solo a row. On HOME (SHIFT, then F1-F6): copy, cut, paste and clear a clip or a whole scene, double a clip, add an empty scene or clone one, while the song plays.
- Undo on every page: hold RETURN, and on for one change after another. Up to the last 40 changes, of steps, sounds, mix, chords, tempo, scenes or a whole recorded take, and it says what came back. RETURN tapped only goes back.
- Record from the keys and knobs while playing, fold to scale (24 scales).
- Scenes with follow actions, so a song can play itself; a scene can stop the tracks it holds no clip for. An empty scene is passed by. PLAY held keeps the scene that plays for as long as you work on it.
- A clip goes on or off alone, from the grid, a pressed knob or SHIFT + a pad, and the song playing itself leaves it as you set it.
- Two automation lanes per clip; one can hold tricks and BUILD, recorded by holding a trick pad with REC on.
- Pad layouts: 16 steps of a row, ROWS (top eight pick and play rows, bottom eight are steps), SLICES (16 places in the sound for GRAIN and wavetable tracks).

## Performance

Sixteen tricks on the FX page, held on a pad or on the display (freeze, stutter, dive, four gates with sixteen rhythms to pick from, filters, reverse, tape stop and more), BUILD and DROP (SHIFT + REC, SHIFT + STOP) with five drop styles (boom, cut, sweep, deep, none), and HOME, where a tap plays a clip or a scene and the pads launch scenes and mute tracks.

## Outside

On the HOME page (K1), F4 (SETUP):
- MIDI OUT: off, notes (channel = track, drums on the usual drum notes), or notes plus clock and start / stop.
- CV GATE: one track's notes on CV OUT (1 V per octave) and GATE OUT.
- PEDAL: the switch starts and stops, builds and drops, stutters or fills; the expression pedal is the track's first macro.
- OUTPUTS: on a host with more outputs, every track also on its own pair (OUT 3/4 track 1, OUT 5/6 track 2 ...).

F4 once more (SETUP 2): KEYS PLAY, in the scale or all notes; REC SNAP, how far a recorded note is pulled to the grid (full, 75%, 50%, 25%, as played), with REC GRID (the steps, 1/8, 1/4); and LIGHT SHOW: in the demos only (as it comes), off or on. Without it there are no moving pictures behind the pages and no flashes, and PERFORM shows the clip grid.

K1 HOME > F5 SONGS > F5 records the master into `mantris take.wav` on the card; again stops it.

## Stage (832 x 468)

Tap the title to switch views; everything works by touch. The wheel changes the visual, SHIFT + wheel the palette.

- PERFORM: a visual with the scenes, the four macros and the sixteen tricks under your fingers; arrows change the visual, a tap its colours; left on AUTO, both follow the scenes.
- PLAY: one lane per track with its recent history; touch a lane to play it in the song's scale.
- DRAW: draw the wavetable, the two LFO shapes and the curve over the steps.
- SHOW: a show for a projector. A visual, a look over it (mirror, quad, kaleido, tunnel, split, mosaic) and a shape in lines in front (tunnel, stars, horizon, solids, orbits, scope, ridges, mandala, rain). The music changes one layer every eight bars and cuts with a flash on drops and new scenes; the bar at the bottom picks the shape, the look and the colours, or gives it back to AUTO.

Eleven visuals, each a small simulation driven by the tracks: WARP, SKIN, SMOKE, SWARM, SILK, JULIA, MIRROR, SCOPE, TERRAIN, CELLS, VINE. The display shows the same visual dimmed behind the controls, and every engine has a picture of its own on the SOUND page.

## Pictures

Twenty-six pictures, one for each engine, computed from the sound of the track and nothing else (line drawings with a light buffer that is fed back, superformulas, Chladni figures, attractors). They wake with the sound, sleep in silence and run on the clock of the sound, so they move the same on any host. Each knob has its colour, and a dot of that colour marks the part it moves. Every knob changes the drawing itself, in silence too. Where a knob goes from one wave to another (SHAPE on BASS, SAW7 and PAD, POSITION on WAVE, the corners of COMPASS) the real waves stand there, the one you hear lit. Under the picture: the wave now and its spectrum with the filter over it.

| Engine | The picture |
|---|---|
| DRUM | eight masks, one for each sound: a mask opens its eyes on its hit. TUNE is its size, SNAP its spikes, COLOUR its turn, DECAY the tail at the bottom left |
| BASS | a maw: the upper teeth are oscillator A, the lower ones OSC B: a saw is sharp, a square is square. The filter opens the jaws, SUB is the belly, what burns between them is the wave |
| WAVE | the cat and the moon over a sea: the hills in front are oscillator A, the blue ones behind OSC B: each the shape of its table with both warps, the next frames going back; the moon wanes with POSITION, its rays are the spectrum |
| SAW7 | a mantis: as many arms as there are voices, apart by SPREAD and DETUNE; the edge of an arm is the shape of the wave, the hind legs are OSC B |
| FM4 | four seals and a sun: a seal has as many petals as its ratio, the arc round it is its level; what bends flows along the threads of the ALGORITHM, and the sun is what comes out |
| VOICE | a monk: the mouth stands in the vowel that sounds, A and B at the sides, the beads between them are MORPH; what leaves the mouth is the wave |
| PLUCK | a spider on its web: it pulls the string where POSITION stands, the string swings in its real shape; on the modal models six bars hang under it, each as bright as its partial |
| PAD | a jellyfish: its hem is the shape of the wave, the bell breathes with PWM, as many arms as voices, ENSEMBLE waves them; the two blue ones are OSC B with a hem of their own |
| GRAIN | the dust and the eye: the dust is the sample, the eye looks where POSITION stands and is as wide as SPRAY; every spark is a grain you hear |
| OBJECTS | the cat on its shelf: it pushes things off: their shape is the MATERIAL, HEIGHT lifts the shelf, TILT leans the floor, rings where they land |
| SWARM | a flock: a bird is a partial at its own height, the lines are the notes of TARGET, near birds hold on to each other |
| ORBIT | a planetarium: the number at an orbit is its ratio, a planet rings as it crosses the beam at the top and leaves its way behind it |
| RAIN | a pond and a mantis under its leaf: a drop lands where you hear it in stereo, the low ones are wide; the ground is the SURFACE, WIND slants the rain |
| INSECT | a choir: the soloist opens its wings when it calls, CROWD sings behind it, DISTANCE takes it away; the strip above is two beats: how often it calls and how many PULSES are in a call |
| BOW | a mantis with a fiddle: the bow lies where POSITION stands, PRESSURE bends the string into a corner, the lines round the BODY are the sound in the wood |
| BLOW | a pipe and a cobra: the snake stands as high as the note and sways with VIBRATO, the stream is BREATH, the specks AIR, the lit holes are the fingering |
| CHAOS | a moth: its wings are the loop of the attractor, which is the wave; the paler ones are the loops next to it, the dots count the sixteen |
| BYTE | a ghost in the number: each cell is the formula at one moment, left to right and down, the bright one sounds now; a cat looks out of it |
| KEYS | a peacock: a feather is a note and rings while it does, the eye on it is BELL, the wave through the fan TREMOLO, DECAY its length |
| ORGAN | a cathedral: the pipes stand as the drawbars of the REGISTER are pulled, the rose window turns with the ROTOR and throws light left and right |
| STRINGS | a seraph: the feathers are the players and breathe apart with ENSEMBLE, the upper wings are OCTAVES, SWELL unfolds them; what they hold is the SECTION. BLOOM and BITE open the tips |
| CHIP | a cat in a platform game: the floor is laid from the wave tile by tile, the ledges are the notes of the arpeggio, the cat is on the one that sounds; on ARP the line above is the pitch of one note over its first second |
| METAL | sand on a plate: it runs to the lines that stand still, as on a real plate: every note has its own figure, the MATERIAL gives the plate its shape |
| CHOP | an eye and its ray: the sample lies there cut in SLICES, each drawn as it will sound: SPEED squeezes the wave, REVERSE turns it round, STUTTER repeats its start, LENGTH cuts it. The ray stands where the sound is |
| CANVAS | wanderers over four hills: the hills are the source, a wanderer takes grains where it hovers. Its grains stand round it: as many as DENSITY, as long as SIZE, as far as SPRAY, in their SHAPE. Drag one with a finger |
| COMPASS | a wind rose: the corners show the real waves of the four sounds, with their partials behind; the star travels between them, and the ring round it is one turn of what comes out, BLEND included |

## Demos

Eight demo projects, each in its own style, meter and tuning: ELECTRIC MONK, NIGHT DRIVE (3/4), SERPENT, ROTOR SERMON (6/8), IRON LOTUS, VECTOR TIDE (5/4), GOLDEN HOUR, NEON SPIDER. Together they use most engines, meters, tunings and chord styles and every sequencer trick (conditions, chance, locks, offsets, directions, rates, swing, groups, LFO fade).

A knob the clip automates shows a cyan AUTO tag; turn it and the clip's movement pauses until the clip starts again. Tricks the clip plays light up cyan on FX, and pressing a trick pad pauses them the same way.

It opens on a start screen and stays quiet until you pick: CONTINUE (your last song), MY SONGS (the saved ones by name), NEW SONG, one of the demos (it plays by itself until you touch anything) or HOW TO PLAY. HOME > F5 SONGS > F3 comes back to it.

SHIFT + PUSH saves the song. The SONGS button at the top (a disk with the song's name) opens the eight songs: tap one, then OPEN or SAVE. The disk is green when the song is saved, amber when it changed since. Your own samples (recorded, from a WAV, or dropped on the window) are saved with it.

## Controls

Six pages on K1-K6: HOME (the song: clips, scenes, names, files, CHORDS), SOUND, MOD (envelopes, LFOs, matrix, macros), MIX, FX, SEQ. DATA moves the one choice in the middle of the screen, ENC A the track, ENC B the bank. On the two grids they walk: A and B go along the tracks and scenes of HOME and the steps and rows of SEQ, where DATA changes the track. Knobs you can press (the VIBE Box) launch: A stops and starts the track, B plays the clip in the frame. Tap a value at the bottom and DATA turns it. PUSH (a click on DATA) does the page's main thing: on SOUND it opens every instrument in one grid, where you hear one with the song before you keep it, and MY SOUNDS, eight slots for your own sounds and kits that load on any track of any song. On MIX DATA is the level of the track, on FX PUSH takes an insert out and back. The captions of F1-F6 stand along the bottom of the display. On a VIBE Box, which has no keys, SHIFT + K1-K6 play the song's key. Taps work on most of the display. HOME shows what every control does on the current page. Everything is in the [manual](https://xforsa.github.io/mantris/manual/en.html) and on one page in the [cheat sheet](https://xforsa.github.io/mantris/#cheat).

## Site

`sh tools/make_shots.sh` makes the screens in `docs/shots` from the build, `sh tools/make_site.sh` puts the site together in `build/site` (GitHub Pages deploys it from `site/`). `fmhub.json` and `docs/card.png` are the card on The Firmware Hub.

## License

MIT, see LICENSE.
