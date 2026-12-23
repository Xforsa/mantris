// RETURN held (and SHIFT + RETURN, where the host lets it through) takes back whatever was done on any page; RETURN tapped only goes back; PLAY held keeps the scene
// node tests/undo.mjs [build/mantris.wasm] [rounds] [seed]
import { readFile } from 'node:fs/promises';
const mod = await WebAssembly.compile(await readFile(process.argv[2] || 'build/mantris.wasm')), ROUNDS = +(process.argv[3] || 60); let seed = +(process.argv[4] || 7);
const files = new Map(); let e, k = 0, bad = 0; const M = () => e.memory.buffer;
e = (await WebAssembly.instantiate(mod, { env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store(op, np, nl, dp, len) {
  const nm = nl > 0 ? Buffer.from(new Uint8Array(M(), np, nl)).toString('latin1') : '', f = files.get(nm);
  if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(M(), dp, n).set(f.subarray(0, n)); return f.length; }
  if (op === 1) { files.set(nm, Uint8Array.from(new Uint8Array(M(), dp, len))); return 0; }
  if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(nm); return 0; } return -1; } } })).exports; e.vibe_wasm_init(48000);
const held = () => { ev(3, RETURN, 1); run(98); ev(3, RETURN, 0); run(1); };
const SHIFT = 6, RETURN = 16, PUSH = 24, STOP = 22, K1 = 10, TOUCH = 16, A = 4, B = 5, DATA = 6;
const ev = (a, b, c, d = 0, m = 0) => e.vibe_wasm_event(a, b, c, d, m), run = n => { while (n--) { e.vibe_wasm_audio(256, 0); if (++k % 3 === 0) e.vibe_wasm_draw(); } }, still = () => { for (let i = 0; i < 130; i++) e.vibe_wasm_draw(); };
const btn = i => { ev(3, i, 1); run(2); ev(3, i, 0); run(1); }, sh = i => { ev(3, SHIFT, 1); btn(i); ev(3, SHIFT, 0); }, turn = (i, d) => { for (let j = Math.abs(d); j--;) ev(4, i, 0, Math.sign(d)); run(1); };
const at = (x, y) => y * 512 + x, stroke = (x, y, x2, y2) => { ev(TOUCH, 0, 1, at(x, y)); for (let i = 1; i < 5; i++) ev(TOUCH, 1, 1, at(x + (x2 - x) * i / 4 | 0, y + (y2 - y) * i / 4 | 0)); ev(TOUCH, 2, 0, at(x2, y2)); run(1); };
const say = (ok, what) => { if (!ok) bad++; console.log(`${ok ? 'ok  ' : 'BAD '} ${what}`); };
const rnd = n => { seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5; return (seed >>> 0) % n; };
// the song as it is saved, without what is not music (its name, slot, saved or not) or is played, not edited (MUTE, SOLO)
const CLIP = 16 + 8 * 128 * 3 + 4 + 64 + 48, REST = 6 + 8 * 145 + 64 * CLIP, SPARE = REST + 8 + 16 + 128 + 4;
const save = () => { ev(18, 0, 1, 0); const f = files.get('auto.mts'), w = new Uint32Array(f.buffer.slice(f.byteOffset, f.byteOffset + f.length)), o = []; for (let i = 2; i < w.length;) { const t = w[i++]; if (t & 0x80000000) { const v = w[i++]; for (let j = t & 0x7FFFFFFF; j--;) o.push(v); } else for (let j = t; j--;) o.push(w[i++]); }
  for (let t = 0; t < 8; t++) o[6 + t * 145 + 100] = o[6 + t * 145 + 101] = 0; for (const i of [36, 37, 38, 54, 55, 56]) o[SPARE + i] = 0; return o; };
const where = i => i < 6 ? 'song ' + i : i < 6 + 8 * 145 ? `track ${(i - 6) / 145 | 0} word ${(i - 6) % 145}` : i < REST ? `clip ${(i - 6 - 1160) / CLIP | 0} word ${(i - 6 - 1160) % CLIP}` : i < SPARE ? 'rest ' + (i - REST) : 'spare ' + (i - SPARE);
const same = (a, b) => { for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) return i; return -1; };
run(30); btn(PUSH); run(300); btn(K1); run(30);
// what a hand does: pages, banks, knobs, DATA, keys with SHIFT, strokes on the display
const OPS = [
  () => { btn(K1 + rnd(6)); return 'page'; }, () => { btn(rnd(5)); return 'an F key'; },
  () => { const i = rnd(4); turn(i, rnd(2) ? 3 : -3); return 'enc ' + (i + 1); }, () => { const i = rnd(4); turn(i, rnd(2) ? 1 : -1); return 'enc ' + (i + 1); }, () => { const i = rnd(4); turn(i, rnd(2) ? 9 : -9); return 'enc ' + (i + 1); },
  () => { turn(DATA, rnd(2) ? 1 : -1); return 'DATA'; }, () => { turn(A, rnd(2) ? 1 : -1); return 'A'; }, () => { turn(B, rnd(2) ? 1 : -1); return 'B'; },
  () => { btn(15); sh(rnd(6)); return 'SEQ shift F'; }, () => { btn(K1); sh(rnd(6)); return 'HOME shift F'; }, () => { btn(12); sh(rnd(6)); return 'MOD reset'; },
  () => { btn(15); const p = rnd(16); ev(1, p, 1, 0.8); run(1); ev(1, p, 0, 0); return 'a step'; },
  () => { btn(15); const p = rnd(16); ev(1, p, 1, 0.8); run(1); turn(rnd(4), 2); btn(11); turn(rnd(4), 5); btn(15); ev(1, p, 0, 0); return 'a held step, locks'; },
  () => { btn(K1); btn(5); btn(rnd(5)); turn(rnd(4), 1); turn(B, 1); btn(RETURN); return 'chords'; },
  () => { btn(K1); btn(0); turn(rnd(4), rnd(2) ? 2 : -2); return 'tempo, key'; }, () => { btn(K1); btn(1); turn(rnd(4), rnd(2) ? 1 : -1); return 'scene'; },
  () => { btn(15); btn(5); turn(DATA, rnd(20)); btn(PUSH); turn(rnd(4), 3); if (rnd(2)) btn(PUSH); return 'a tool'; },
  () => { btn(14); btn(rnd(4)); turn(DATA, 1); turn(rnd(4), 4); return 'an insert'; }, () => { btn(14); btn(5); stroke(40 + rnd(380), 90, 40 + rnd(380), 200); return 'a gate drawn'; },
  () => { btn(11 + rnd(4)); stroke(rnd(470), 72 + rnd(170), rnd(470), 72 + rnd(170)); btn(RETURN); return 'a stroke'; },
  () => { btn(11); btn(PUSH); turn(DATA, 1 + rnd(5)); btn(PUSH); return 'another instrument'; } ];
let steps = 0;
for (let r = 0; r < ROUNDS; r++) {
  still(); const b = save(), did = []; const n = 1 + rnd(5);
  for (let i = 0; i < n; i++) { did.push(OPS[rnd(OPS.length)]()); if (rnd(2)) still(); }
  let u = 0; for (; u < 38 && same(b, save()) >= 0; u++) { if (r & 1) held(); else sh(RETURN); run(1); } steps += u;
  const d = same(b, save()); if (d >= 0) { bad++; console.log(`BAD  round ${r}: ${did.join(', ')}: not taken back, ${where(d)}`); }
}
console.log(`${bad ? 'BAD ' : 'ok  '} ${ROUNDS} rounds of 1 to 5 changes on every page, taken back in ${steps} steps`);
// one by one
const REC = 21, tap = i => { ev(3, SHIFT, 1); run(1); ev(3, SHIFT, 0); run(20); btn(i); };
still(); btn(11); { const b = save(); turn(1, 4); say(same(b, save()) >= 0, 'a knob on SOUND turned'); btn(14); btn(RETURN); say(same(b, save()) >= 0, 'RETURN goes back and undoes nothing'); tap(RETURN); say(same(b, save()) < 0, 'SHIFT tapped, then RETURN: undo'); }
still(); btn(11); { const b = save(); turn(1, 4); still(); turn(2, 4); still(); turn(3, 4); still(); btn(14); btn(11); held(); say(same(b, save()) >= 0, 'RETURN held: one step back'); ev(3, RETURN, 1); run(98 + 2 * 135); ev(3, RETURN, 0); say(same(b, save()) < 0, 'and on while it is held'); }
still(); { btn(K1); turn(A, 9); const b = save(); btn(STOP); btn(23); run(60); btn(REC); run(200); for (const n of [3, 5, 7, 10, 12]) { ev(2, n, 1, 0.8); run(60); ev(2, n, 0); run(60); }
  const mid = save(); btn(REC); run(20); say(same(b, mid) >= 0, 'five notes recorded'); sh(RETURN); const i = same(b, save()); say(i < 0, 'the take goes with one undo' + (i < 0 ? '' : ': ' + where(i))); }
still(); { btn(11); turn(1, 3); btn(K1); btn(4); btn(2); run(20); btn(1); run(60); const b = save(); for (let i = 0; i < 5; i++) sh(RETURN); const i = same(b, save()); say(i < 0, 'a new song: nothing of the old one comes back' + (i < 0 ? '' : ': ' + where(i))); }
console.log(bad ? `undo: ${bad} wrong` : 'undo: ok'); process.exit(bad ? 1 : 0);
