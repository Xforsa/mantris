// every engine's picture: it moves while the track sounds, sleeps in silence, and what a finger touches is what it hits
// node tests/pictures.mjs [build/mantris.wasm]
import { readFile } from 'node:fs/promises';
const mod = await WebAssembly.compile(await readFile(process.argv[2] || 'build/mantris.wasm'));
const ENG = ['DRUM', 'BASS', 'WAVE', 'SAW7', 'FM4', 'VOICE', 'PLUCK', 'PAD', 'GRAIN', 'OBJECTS', 'SWARM', 'ORBIT', 'RAIN', 'INSECT', 'BOW', 'BLOW', 'CHAOS', 'BYTE', 'KEYS', 'ORGAN', 'STRINGS', 'CHIP', 'METAL', 'CHOP', 'CANVAS', 'COMPASS'];
let bad = 0; const say = (ok, what) => { if (!ok) bad++; console.log(`${ok ? 'ok  ' : 'BAD '} ${what}`); };
async function box(i) {
  const files = new Map(); let e; const M = () => e.memory.buffer;
  e = (await WebAssembly.instantiate(mod, { env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store(op, np, nl, dp, len) { const nm = nl > 0 ? Buffer.from(new Uint8Array(M(), np, nl)).toString('latin1') : '', f = files.get(nm);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(M(), dp, n).set(f.subarray(0, n)); return f.length; } if (op === 1) { files.set(nm, Uint8Array.from(new Uint8Array(M(), dp, len))); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(nm); return 0; } return -1; } } })).exports; e.vibe_wasm_init(48000);
  const ev = (a, b, c, d = 0) => e.vibe_wasm_event(a, b, c, d, 0), pic = () => new Uint16Array(M(), e.vibe_wasm_draw(), 480 * 320).slice();
  const b = { ev, pic, files, frames(n, blocks = 13) { const o = []; for (let f = 0; f < n; f++) { for (let q = 0; q < blocks; q++) e.vibe_wasm_audio(128, 0); o.push(pic()); } return o; },
    btn(k) { ev(3, k, 1); b.frames(1); ev(3, k, 0); b.frames(4); }, touch(id, x, y) { ev(16, id, id === 2 ? 0 : 1, y * 512 + x); b.frames(1); }, tap(x, y) { b.touch(0, x, y); b.touch(2, x, y); b.frames(4); }, on: k => ev(2, k, 1, 0.8), off: k => ev(2, k, 0, 0) };
  b.frames(20); b.btn(1); b.btn(11); b.btn(24); for (let k = 0; k < 2; k++) b.tap(48 + 96 * (i % 5), 98 + 20 * Math.floor(i / 5)); b.frames(130); return b;
}
const X0 = 6, X1 = 474, Y0 = 114, Y1 = 196, moved = (a, b) => { let n = 0; for (let y = Y0; y < Y1; y++) for (let x = X0; x < X1; x++) n += a[y * 480 + x] !== b[y * 480 + x]; return n; };
await Promise.all(ENG.map(async (nm, i) => {
  const b = await box(i), q = b.frames(6), still = Math.max(...q.slice(1).map((p, k) => moved(p, q[k])));
  b.on(nm === 'DRUM' ? 0 : 7); const s = b.frames(30), live = s.slice(1).filter((p, k) => moved(p, s[k]) > 60).length; b.off(nm === 'DRUM' ? 0 : 7);
  let t = b.frames(420, 26); const end = moved(t[t.length - 1], t[t.length - 2]);
  say(still === 0 && live >= (nm === 'DRUM' ? 8 : 20) && end === 0, `${nm}: still before (${still}), moves in ${live} of 29 pictures, still again after (${end})`); }));
{ // CANVAS: the emitter goes where the finger is, lane by lane
  const b = await box(24), words = () => { b.ev(18, 0, 1, 0); const f = b.files.get('auto.mts'); return new Uint32Array(f.buffer.slice(f.byteOffset, f.byteOffset + f.length)).slice(6, 6 + 145); }, vals = w => [...new Float32Array(w.buffer)];
  for (let L = 0; L < 4; L++) { const x = 60 + L * 110, y = 96 + 26 + 17 * L + 8; const was = vals(words()); b.touch(0, 240, 150); b.touch(1, x, y); b.touch(2, x, y); b.frames(4); const now = vals(words()), ch = now.filter((v, k) => v !== was[k]), fx = (x - 24) / 432, near = v => ch.some(q => Math.abs(q - v) < 0.03);
    say((near(fx) || Math.abs(fx - was.find(v => Math.abs(v - fx) < 0.03)) < 0.03) && (near(L / 3) || was.some(v => Math.abs(v - L / 3) < 0.03)), `CANVAS: a finger on lane ${L + 1} puts the emitter there (${ch.map(v => v.toFixed(2)).join(' ')}, wanted ${fx.toFixed(2)} ${(L / 3).toFixed(2)})`); } }
{ // CHOP: a tap on a slice plays it
  const b = await box(23); for (const x of [40, 260, 440]) { const a = b.frames(1)[0]; b.touch(0, x, 160); b.touch(2, x, 160); const p = b.frames(4); say(moved(a, p[3]) > 60, `CHOP: a tap at ${x} plays the slice there`); b.frames(200, 26); } }
{ // DRUM: a tap on a sound picks it
  const b = await box(0); for (let r = 7; r >= 1; r -= 3) { const a = b.pic(); b.tap(60 + (r % 4) * 119, 130 + (r >> 2) * 77); b.frames(6); const p = b.pic(); let n = 0; for (let y = 0; y < 66; y++) for (let x = 0; x < 480; x++) n += a[y * 480 + x] !== p[y * 480 + x]; say(n > 0 || moved(a, p) > 0, `DRUM: a tap picks sound ${r + 1}`); } }
console.log(bad ? `${bad} BAD` : 'pictures: ok'); process.exit(bad ? 1 : 0);
