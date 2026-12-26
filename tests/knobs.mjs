/* every knob is seen: each engine, each bank, each effect. A knob whose value moves must move the picture above it as well,
   on its own or with the rest of its bank turned up (a warp's AMOUNT needs a warp). node tests/knobs.mjs [file.wasm] */
import { readFile } from 'node:fs/promises';
import { Worker, isMainThread, parentPort, workerData } from 'node:worker_threads';
import { fileURLToPath } from 'node:url';
const ENG = ['DRUM', 'BASS', 'WAVE', 'SAW7', 'FM4', 'VOICE', 'PLUCK', 'PAD', 'GRAIN', 'OBJECTS', 'SWARM', 'ORBIT', 'RAIN', 'INSECT', 'BOW', 'BLOW', 'CHAOS', 'BYTE', 'KEYS', 'ORGAN', 'STRINGS', 'CHIP', 'METAL', 'CHOP', 'CANVAS', 'COMPASS'];
const PAGES = [['ENV', 12, 0], ['ENV 2', 12, 1], ['RESPONSE', 12, 1, 1], ['LFO 1', 12, 2], ['LFO 2', 12, 3], ['MACROS', 12, 5], ['TRACK', 13, 2], ['MASTER', 13, 3], ['TRICKS', 14, 3], ['DELAY REVERB', 14, 4], ['DELAY REVERB MORE', 14, 4, 1]];
if (isMainThread) {
  const only = process.argv[3]; const jobs = only ? [['e', ENG.indexOf(only)]] : [...ENG.map((_, i) => ['e', i]), ...Array.from({ length: 8 }, (_, i) => ['f', i * 4 + 1]), ['p', 0]], N = 6; let seen = 0, bad = [], left = N;
  for (let w = 0; w < N; w++) { const k = new Worker(fileURLToPath(import.meta.url), { workerData: { file: process.argv[2] || new URL('../build/mantris.wasm', import.meta.url).pathname } });
    k.on('message', m => { if (m) { seen += m.seen; bad.push(...m.bad); } const j = jobs.shift(); if (j) k.postMessage(j); else k.terminate(); }); k.on('error', e => { console.log(e); process.exit(1); });
    k.on('exit', () => { if (--left) return; for (const b of bad) console.log('NOT SEEN', b); console.log(bad.length ? `FAIL: ${bad.length} of ${seen} knobs turn unseen` : `ok: ${seen} knobs, each one is seen`); process.exit(bad.length ? 1 : 0); }); }
} else {
  const mod = await WebAssembly.compile(await readFile(workerData.file));
  const box = async eng => {
    const e = (await WebAssembly.instantiate(mod, { env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store: () => -1 } })).exports, M = () => e.memory.buffer; e.vibe_wasm_init(48000);
    const ev = (a, b, c, d = 0) => e.vibe_wasm_event(a, b, c, d, 0), b = { ev, frames(n, q = 2) { while (n--) { for (let i = q; i--;) e.vibe_wasm_audio(128, 0); e.vibe_wasm_draw(); } },
      pic: () => new Uint16Array(M(), e.vibe_wasm_draw(), 480 * 320).slice(), btn(k) { ev(3, k, 1); b.frames(1, 13); ev(3, k, 0); b.frames(2, 13); }, turn(k, d, q = 2) { for (let j = Math.abs(d); j--;) ev(4, k, 0, Math.sign(d)); b.frames(1, q); },
      tap(x, y) { ev(16, 0, 1, y * 512 + x); b.frames(1, 13); ev(16, 2, 0, y * 512 + x); b.frames(3, 13); }, save: () => new Uint8Array(M()).slice(), load: s => new Uint8Array(M()).set(s) };
    b.frames(20, 13); b.btn(1); b.btn(11); b.btn(24); for (let k = 0; k < 2; k++) b.tap(48 + 96 * (eng % 5), 98 + 20 * Math.floor(eng / 5)); b.frames(60, 13); return b; };
  const diff = (a, c, y0, y1) => { let n = 0; for (let i = y0 * 480; i < y1 * 480; i++) { const p = a[i], q = c[i]; if (Math.abs((p >> 11) - (q >> 11)) * 2 + Math.abs((p >> 5 & 63) - (q >> 5 & 63)) + Math.abs((p & 31) - (q & 31)) * 2 > 14) n++; } return n; };
  const knobs = (b, name, R) => { const st = b.save(); b.frames(170); const ref = b.pic();
    for (let k = 0; k < 4; k++) { let val = 0, pic = 0; for (const mode of [0, 1]) { if (pic >= 25) break; let base = ref, s = st; if (mode) { b.load(st); for (let q = 0; q < 4; q++) if (q !== k) b.turn(q, 3); b.turn((k + 3) % 4, 40); s = b.save(); b.frames(170); base = b.pic(); }
        for (const d of [-37, 37]) { b.load(s); b.turn(k, d); b.frames(170); const p = b.pic(); val = Math.max(val, diff(base, p, 262, 280)); pic = Math.max(pic, diff(base, p, 95, 244)); if (pic >= 25) break; } }      /* 170 pictures: the value's own label has gone */
      if (val > 3) { R.seen++; if (pic < 25) R.bad.push(`${name} knob ${k + 1} (${pic} points)`); } } b.load(st); };
  parentPort.on('message', async ([t, i]) => { const R = { seen: 0, bad: [] };
    if (t === 'e') { const b = await box(i), s0 = b.save(), hit = new Set(); for (let f = 0; f < 6; f++) for (const again of [0, 1]) { b.load(s0); b.btn(1); b.btn(0); b.btn(f); if (again) b.btn(f); b.frames(24); const cap = b.pic().subarray(247 * 480, 262 * 480).join() + (i === 4 || i === 24 ? f : '');      /* the operators of FM4 and the emitters of CANVAS share their captions */
      if (hit.has(cap)) continue; hit.add(cap); knobs(b, `${ENG[i]} F${f + 1}${again ? ' twice' : ''}`, R); } }
    else if (t === 'f') { const b = await box(3); b.btn(14); b.btn(0); const s0 = b.save(); for (let n = i; n < i + 4; n++) { b.load(s0); b.turn(6, n); b.frames(20); knobs(b, `effect ${n}`, R); } }
    else { const b = await box(3), s0 = b.save(); for (const [n, p, f, again] of PAGES) { b.load(s0); b.btn(p); b.btn(f); if (again) b.btn(f); knobs(b, n, R); } }
    parentPort.postMessage(R); });
  parentPort.postMessage(null);
}
