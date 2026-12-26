// HOME without touch: a new song has nothing of the demo before it, SHIFT tapped and an F key copy and paste, F2 sets a scene's length
// node tests/flow.mjs [build/mantris.wasm]
import { readFile } from 'node:fs/promises';
const mod = await WebAssembly.compile(await readFile(process.argv[2] || 'build/mantris.wasm'));
const files = new Map(); let e, k = 0, bad = 0; const M = () => e.memory.buffer;
e = (await WebAssembly.instantiate(mod, { env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store(op, np, nl, dp, len) {
  const nm = nl > 0 ? Buffer.from(new Uint8Array(M(), np, nl)).toString('latin1') : '', f = files.get(nm);
  if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(M(), dp, n).set(f.subarray(0, n)); return f.length; }
  if (op === 1) { files.set(nm, Uint8Array.from(new Uint8Array(M(), dp, len))); return 0; }
  if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(nm); return 0; } return -1; } } })).exports; e.vibe_wasm_init(48000);
const F1 = 0, F2 = 1, F3 = 2, F5 = 4, SHIFT = 6, K1 = 10, PLAY = 23, PUSH = 24, A = 4, B = 5;
const ev = (a, b, c, d = 0) => e.vibe_wasm_event(a, b, c, d, 0), run = n => { while (n--) { e.vibe_wasm_audio(256, 0); if (++k % 3 === 0) e.vibe_wasm_draw(); } };
const btn = i => { ev(3, i, 1); run(6); ev(3, i, 0); run(6); }, turn = (i, d) => { for (let j = Math.abs(d); j--;) { ev(4, i, 0, Math.sign(d)); run(3); } }, pad = p => { ev(1, p, 1, 0.8); run(6); ev(1, p, 0); run(6); };
const say = (ok, what) => { if (!ok) bad++; console.log(`${ok ? 'ok  ' : 'FAIL'} ${what}`); };
// a cell of the grid: its colour, read between the frame and the play mark
const cell = (t, s) => { run(240); const p = new Uint16Array(M(), e.vibe_wasm_draw(), 480 * 320), v = p[(93 + s * 16 + 11) * 480 + 62 + t * 51 + 30]; return (v >> 11) * 8 + (v >> 5 & 63) * 4 + (v & 31) * 8; };
const lit = (t, s) => cell(t, s) > 130;
const cap = i => Buffer.from(new Uint8Array(M(), e.vibe_wasm_labels() + i * 8, 8)).toString('latin1').split('\0')[0].trim();
// the saved song, for its scenes
const follow = () => { e.vibe_wasm_event(18, 0, 1, 0, 0); const f = files.get('auto.mts'), w = new Uint32Array(f.buffer.slice(f.byteOffset, f.byteOffset + f.length)), o = []; for (let i = 2; i < w.length;) { const t = w[i++]; if (t & 0x80000000) { const v = w[i++]; for (let j = t & 0x7FFFFFFF; j--;) o.push(v); } else for (let j = t; j--;) o.push(w[i++]); }
  const CLIP = 16 + 8 * 128 * 3 + 4 + 64 + 48, at = 6 + 8 * 145 + 64 * CLIP; const r = s => [o[at + s] & 255, o[at + s] >> 8 & 255]; r.brain = o[at + 8 + 16 + 128 + 4 + 10] & 1; return r; };
run(30); btn(PUSH); run(300); btn(K1); pad(6); run(1400); say(lit(0, 6) && lit(1, 6), 'the demo plays DROP 2'); say(follow().brain === 1, 'with the chord brain on');
btn(F5); btn(F3); run(30); btn(F2); run(60); btn(K1); btn(PLAY); run(400);
const ghosts = () => { let n = 0; for (let t = 0; t < 8; t++) for (let s = 0; s < 8; s++) if (!(t === 0 && s === 0) && cell(t, s) > 80) n++; return n; };
say(ghosts() === 0, 'a new song after it: no clip plays'); say(follow().brain === 0, 'the chord brain is off in it'); btn(PLAY); run(100); btn(PLAY); run(300); say(ghosts() === 0, 'and after STOP and PLAY'); btn(PLAY);
btn(15); pad(0); pad(4); btn(K1); say(lit(0, 0) && !lit(0, 2), 'steps in INTRO');
ev(3, SHIFT, 1); ev(3, SHIFT, 0); run(30); say(cap(F1) === 'COPY' && cap(F3) === 'PASTE', 'SHIFT tapped: the F keys say COPY, PASTE');
btn(F1); say(cap(F1) === 'SONG', 'after one of them they are back'); turn(B, 2); btn(SHIFT); btn(F3); say(lit(0, 2), 'pasted into BUILD');
btn(SHIFT); btn(SHIFT); say(cap(F1) === 'SONG', 'SHIFT twice: nothing'); btn(SHIFT); btn(K1); say(cap(F1) === 'SONG', 'SHIFT, then another key: off');
turn(B, -2); btn(F2); let f = follow()(0); say(f[0] === 0, 'a scene has no end'); turn(0, 3); f = follow()(0); say(f[0] === 3 && f[1] === 4, `LENGTH 4 bars, then the next one with clips (${f})`); turn(0, -3); f = follow()(0); say(f[0] === 0, 'and back to NO END');
btn(F2); say(cap(F2) === 'CLIP', 'F2 again: CLIP'); turn(1, 1); say(cap(5) === 'DONE', 'TRACK NAME opens the letters'); turn(1, 2); btn(PUSH); btn(5); say(cap(F1) === 'SONG', 'F6: done');
const VZlive = s => { run(12); const p = new Uint16Array(M(), e.vibe_wasm_draw(), 480 * 320), v = p[(93 + s * 16 + 2) * 480 + 56]; return (v >> 11) > 9; };      // the scene's name is lit
// PLAYS: the scenes one after another; a length changed while the scene plays counts at once
const bars = n => run(Math.ceil(n * 4 * 60 / 145 * 48000 / 256));
btn(F5); btn(F3); run(30); btn(F2); run(60); btn(K1); btn(15); pad(0); btn(K1); btn(F1); turn(3, 1); say(follow()(0)[0] === 0, 'PLAYS with one scene: nothing to go on to');
turn(A, -2); btn(SHIFT); say(cap(5) === 'CLONE', 'A turned left too far stays on SCENE'); btn(5); btn(PLAY); bars(3); say(lit(0, 0) && VZlive(0), 'cloned: the first scene plays on');
turn(3, 1); f = follow(); say(f(0).join() === '2,8' && f(1).join() === '1,8', `PLAYS THE SONG: 8 bars each, in a row (${f(0)} ${f(1)})`);
bars(7); say(VZlive(1), 'the second scene plays after 8 bars'); turn(3, -1); bars(9); say(VZlive(1), 'PLAYS ONE SCENE: it stays');
turn(3, 1); bars(8.5); say(VZlive(0), 'and goes on again');
btn(F2); turn(0, -3); say(follow()(0)[1] === 1, 'its length: 1 bar (the frame goes with the scene that plays)'); bars(2.2); say(VZlive(1), 'counted at once, while it plays');
// a scene sounds as its row looks: drums and bass in INTRO, cloned, the bass taken out of INTRO
btn(F5); btn(F3); run(30); btn(F2); run(60); btn(K1); btn(15); pad(0); btn(K1); turn(A, 1); btn(15); pad(2); btn(K1); turn(A, -3); btn(SHIFT); btn(5); btn(PUSH); bars(2.2);
const plays = (t, s) => cell(t, s) > 330;      // brighter than a clip that waits
say(plays(0, 1) && plays(1, 1), 'the clone plays: drums and bass'); turn(A, 2); turn(B, -1); btn(SHIFT); btn(3); btn(PUSH); bars(2.2);
say(plays(0, 0) && !plays(1, 1), 'back in INTRO without its bass: the bass is silent');
// a tool writes into an empty clip while the song plays: heard at once, as a tapped step is
btn(F5); btn(F3); run(30); btn(F2); run(60); btn(K1); turn(B, 3); btn(15); btn(PLAY); pad(0); pad(8); turn(6, 1); btn(5); btn(PUSH); btn(K1); bars(1.2);
say(plays(0, 3) && plays(1, 3), 'a tool fills an empty clip while the song plays: it sounds at once');
console.log(bad ? `flow: ${bad} wrong` : 'flow: ok'); process.exit(bad ? 1 : 0);
