// The four macros on PERFORM: every synth track of the first demo answers each of them, a silent track says so,
// the colours follow the scene until you choose. node tests/macros.mjs [build/mantris.wasm]
import { readFile } from 'node:fs/promises';
const mod = await WebAssembly.compile(await readFile(process.argv[2] ?? 'build/mantris.wasm')); let fail = 0;
const ok = (c, s) => { console.log(c ? 'ok  ' : 'BAD ', s); if (!c) fail++; };
async function start() {
  const e = (await WebAssembly.instantiate(mod, { env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store() { return -1; } } })).exports;
  e.vibe_wasm_init(48000); let n = 0, keep = null; const ev = (a, b, c, d) => e.vibe_wasm_event(a, b, c, d, 0);
  const m = { ev, btn: i => { ev(3, i, 1, 0); ev(3, i, 0, 0); },
    go: s => { for (let i = Math.round(s * 187.5); i--;) { e.vibe_wasm_audio(256, 0); if (keep) keep.push(...new Float32Array(e.memory.buffer, e.vibe_wasm_io() + 1024, 256)); if (n++ % 12 === 0) { e.vibe_wasm_draw(); e.vibe_wasm_stage_draw(); } } },
    touch: (d, x, y) => ev(19, d === 1 ? 0 : d ? 1 : 2, d, Math.round(y * 468 / 540) * 4096 + Math.round(x * 832 / 960)),
    tap: (x, y) => { m.touch(1, x, y); m.touch(0, x, y); m.go(0.1); }, rec: s => { keep = []; m.go(s); const r = keep; keep = null; return r; },
    pic: () => new Uint16Array(e.memory.buffer, e.vibe_wasm_stage_draw(), 832 * 468).slice() };
  m.btn(24); m.go(0.2); m.btn(8); m.btn(7); m.btn(10); m.go(0.1);
  m.scene = c => { ev(1, c, 1, 1); ev(1, c, 0, 0); m.go(0.2); };
  return m;
}
const E = x => x.reduce((a, b) => a + b * b, 1e-12);
const BEST = [0, 6, 4, 3, 1, 0, 6];                        // a scene each track of ELECTRIC MONK plays in
for (let t = 1; t < 7; t++) { const R = [];
  for (let m = -1; m < 4; m++) { const s = await start(); s.btn(22); s.ev(10, 31 + t * 4 + 3, 0, 1); s.ev(10, 63, 0, t + 1); s.go(0.1);
    if (m >= 0) { const x = 694 + m * 76; s.touch(1, x, 250); s.touch(2, x, 60); s.touch(0, x, 60); } s.scene(BEST[t]); R.push(s.rec(3)); }
  const d = R.slice(1).map(b => 10 * Math.log10(b.reduce((a, v, i) => a + (v - R[0][i]) ** 2, 0) / E(R[0])));
  ok(E(R[0]) > 0.01 && d.every(v => v > -14), `track ${t + 1}: TONE DIRT MOTION SPACE change ${d.map(v => v.toFixed(0)).join(' ')} dB of it`); }
const amber = p => { let n = 0; for (let y = 172; y < 188; y++) for (let x = 570; x < 750; x++) { const q = p[y * 832 + x]; if ((q >> 11) > 25 && (q >> 5 & 63) > 30 && (q >> 5 & 63) < 50 && (q & 31) < 8) n++; } return n; };
{ const s = await start(); s.ev(10, 63, 0, 5); s.scene(3); s.go(4); ok(amber(s.pic()) > 60, 'SITAR in DROP: the panel says it has no notes');
  s.scene(6); s.go(4); ok(amber(s.pic()) < 20, 'SITAR in DROP 2: nothing to say');
  s.scene(3); s.go(4); s.tap(900, 205); s.go(0.3); ok(amber(s.pic()) < 20, 'TAP: NEXT goes to a track that sounds');
  s.tap(340, 515); s.go(0.3); ok(amber(s.pic()) > 60, 'a tap on SITAR below brings it back'); }
{ const hue = p => { const c = [0, 0, 0]; for (let y = 60; y < 420; y += 3) for (let x = 0; x < 555; x += 3) { const q = p[y * 832 + x]; c[0] += q >> 11; c[1] += q >> 6 & 31; c[2] += q & 31; } const t = c[0] + c[1] + c[2]; return c.map(v => v / t); };
  const far = (a, b) => Math.abs(a[0] - b[0]) + Math.abs(a[1] - b[1]) + Math.abs(a[2] - b[2]);
  const label = p => { let h = 0; for (let y = 290; y < 306; y++) for (let x = 600; x < 800; x++) h = (h * 31 + (p[y * 832 + x] > 0x4000 ? 1 : 0)) >>> 0; return h; };
  const s = await start(); const H = [], L = []; for (const c of [2, 3, 5]) { s.scene(c); s.go(4); const p = s.pic(); H.push(hue(p)); L.push(label(p)); }
  ok(far(H[0], H[1]) > 0.15, 'the colours change with the scene'); ok(new Set(L).size === 3, 'and their name with them');
  s.tap(800, 335); s.go(0.5); const a = label(s.pic()); s.scene(2); s.go(4); ok(label(s.pic()) === a, 'chosen by hand, they stay');
  for (let i = 0; i < 6; i++) s.tap(800, 335); s.go(0.5); ok(label(s.pic()) === L[0], 'seven taps: back to the scene\'s own'); }
console.log(fail ? `${fail} failed` : 'all passed'); process.exit(fail ? 1 : 0);
