// ROLL makes a sound and brings the last ones back, to the one before the first; REC SNAP and REC GRID keep a played note where they say, and it is not heard twice
// node tests/roll.mjs [build/mantris.wasm]
import { readFile } from 'node:fs/promises';
const mod = await WebAssembly.compile(await readFile(process.argv[2] || 'build/mantris.wasm'));
const files = new Map(); let e, k = 0, bad = 0, rec = null; const M = () => e.memory.buffer;
e = (await WebAssembly.instantiate(mod, { env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store(op, np, nl, dp, len) {
  const nm = nl > 0 ? Buffer.from(new Uint8Array(M(), np, nl)).toString('latin1') : '', f = files.get(nm);
  if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(M(), dp, n).set(f.subarray(0, n)); return f.length; }
  if (op === 1) { files.set(nm, Uint8Array.from(new Uint8Array(M(), dp, len))); return 0; }
  if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(nm); return 0; } return -1; } } })).exports; e.vibe_wasm_init(48000);
const level = () => { const io = new Float32Array(M(), e.vibe_wasm_io(), 768); let q = 0; for (let i = 256; i < 768; i++) q += io[i] * io[i]; return Math.sqrt(q / 512); };
const ev = (a, b, c, d = 0, m = 0) => e.vibe_wasm_event(a, b, c, d, m);
const run = n => { while (n--) { e.vibe_wasm_audio(256, 0); if (rec) rec.push(level()); if (++k % 3 === 0) e.vibe_wasm_draw(); } }, still = () => run(500);
const SHIFT = 6, RETURN = 16, PUSH = 24, REC = 21, STOP = 22, PLAY = 23, HOME = 10, SOUND = 11, A = 4, B = 5, DATA = 6;
const btn = i => { ev(3, i, 1); run(2); ev(3, i, 0); run(1); }, turn = (i, d) => { for (let j = Math.abs(d); j--;) { ev(4, i, 0, Math.sign(d)); run(1); } }, roll = d => { ev(3, SHIFT, 1); run(2); turn(B, d); ev(3, SHIFT, 0); run(4); }, held = () => { ev(3, RETURN, 1); run(98); ev(3, RETURN, 0); run(1); };
const say = (ok, what) => { if (!ok) bad++; console.log(`${ok ? 'ok  ' : 'BAD '} ${what}`); };
const CLIP = 16 + 8 * 128 * 3 + 4 + 64 + 48;
const save = () => { ev(18, 0, 1, 0); const f = files.get('auto.mts'), w = new Uint32Array(f.buffer.slice(f.byteOffset, f.byteOffset + f.length)), o = []; for (let i = 2; i < w.length;) { const t = w[i++]; if (t & 0x80000000) { const v = w[i++]; for (let j = t & 0x7FFFFFFF; j--;) o.push(v); } else for (let j = t; j--;) o.push(w[i++]); } return o; };
const sound = t => save().slice(6 + t * 145, 6 + t * 145 + 97).join(), sounds = () => save().slice(6, 6 + 8 * 145).join();
run(30); btn(PUSH); run(300); btn(STOP); run(50); btn(SOUND); run(30);
for (let t = 0; t < 4; t++) {
  still(); const was = sound(t), n = []; for (let i = 0; i < 3; i++) { roll(1); still(); n.push(sound(t)); }
  say(new Set([was, ...n]).size === 4, `track ${t + 1}: three rolls, three sounds`);
  roll(-1); still(); say(sound(t) === n[1], '  back: the second again'); roll(-1); roll(-1); still(); say(sound(t) === was, '  and the sound before the first, exactly');
  roll(1); still(); say(sound(t) === n[0], '  forward: the first again, not a new one'); held(); still(); say(sound(t) === was, '  RETURN held takes a roll back');
  turn(A, 1); }
{ still(); const b = sounds(); btn(RETURN); btn(SOUND); say(sounds() === b, 'nothing else moved'); }
// recording
const VEL = a => a & 127, OFF = a => (a << 8) >> 24;
btn(HOME); btn(4); btn(2); run(30); btn(1); run(60);                                   // a new, empty song
btn(HOME); turn(A, 2); run(10); btn(3); btn(3);
const steps = snap => { turn(2, -4); turn(2, snap); run(4); still(); btn(REC); run(20); const tick = 60 / 120; rec = null; run(37 * 5); ev(2, 5, 1, 0.8); run(6); ev(2, 5, 0); run(200); btn(REC); btn(STOP); run(100); const w = save(), o = [];
  for (let t = 0; t < 8; t++) for (let c = 0; c < 8; c++) { const b = 6 + 8 * 145 + (t * 8 + c) * CLIP + 16; for (let i = 0; i < 8 * 128; i++) { const a = w[b + i * 3] ?? 0; if (VEL(a)) o.push([i % 128, OFF(a)]); } } return o; };
const full = steps(0); say(full.length === 1 && full[0][1] === 0, `REC SNAP FULL: one note, on its step (${JSON.stringify(full)})`); held(); held(); run(10);
const free = steps(4); say(free.length >= 1 && free.some(x => x[1] !== 0), `AS PLAYED: beside its step (${JSON.stringify(free)})`);
// a note played early goes to a step that is still to come: it must not be heard again there, and must be heard the next time round
btn(HOME); turn(A, -9);
for (const snap of [0, 2]) { let twice = 0, lost = 0; btn(HOME); btn(0); btn(3); btn(3); run(10); turn(2, -4); turn(2, snap); run(4);
  for (let ph = 0; ph < 8; ph++) { btn(HOME); btn(REC); run(120 + ph * 3); rec = []; ev(2, 0, 1, 0.8); run(3); ev(2, 0, 0); run(500); const l = rec; rec = null; btn(REC); btn(STOP); run(60);
    const on = []; for (let i = 0; i < l.length; i++) if (l[i] > 0.05 && l[i] > 2.5 * Math.max(...l.slice(Math.max(0, i - 4), i), 0.004) && !(on.length && i - on[on.length - 1] < 5)) on.push(i);
    if (on.filter(i => i < 60).length !== 1) twice++; if (!on.some(i => i > 280)) lost++; if (process.env.V) console.log(snap, ph, on.join(' ')); held(); held(); run(10); }
  say(!twice, `${snap ? 'SNAP 50%' : 'SNAP FULL'}: a drum hit at eight places of a step is heard once`); say(!lost, '  and again the next time round'); }
console.log(bad ? `roll: ${bad} wrong` : 'roll: ok'); process.exit(bad ? 1 : 0);
