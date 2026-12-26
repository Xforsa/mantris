// a BUILD scene left before its build is over: the drop lands with the scene you go to, not bars later in the middle of it: node tests/build.mjs [build/mantris.wasm]
import { readFile } from 'node:fs/promises';
const bytes = await readFile(process.argv[2] ?? 'build/mantris.wasm'), SR = 48000, BL = 128, BAR = 240 / 147;
const env = { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store: () => -1 };
const e = (await WebAssembly.instantiate(bytes, { env })).instance.exports, ev = e.vibe_wasm_event; e.vibe_wasm_init(SR);
let n = 0, lp = 0, T = 0;
function run(sec) { let s = 0, k = 0; for (let i = Math.round(sec * SR / BL); i > 0; i--) { T += BL / SR; e.vibe_wasm_audio(BL, 0); const io = new Float32Array(e.memory.buffer, e.vibe_wasm_io(), 768); for (let j = 256; j < 256 + BL; j++) { lp += (io[j] - lp) * 0.008; s += lp * lp; k++; } if (n++ % 6 === 0) e.vibe_wasm_draw(); } return 10 * Math.log10(s / k + 1e-12); }      // the low end, in dB
const btn = (id) => { ev(3, id, 1, 0, 0); run(0.05); ev(3, id, 0, 0, 0); run(0.03); }, turn = (i, d) => { for (let k = Math.abs(d); k--;) { ev(4, i, 0, Math.sign(d), 0); run(0.02); } };
const tap = (x, y) => { ev(16, 0, 1, y * 512 + x, 0); run(0.05); ev(16, 2, 0, y * 512 + x, 0); run(0.03); };
const low = (n, bar) => { const b = []; for (let i = 0; i < n; i++) b.push(run(bar / 2)); return b; }, top = (b) => b.indexOf(Math.max(...b));
let bad = 0; const say = (ok, t, b) => { console.log(ok ? 'ok  ' : 'FAIL', t, '[' + b.map((x) => x.toFixed(0)).join(' ') + ']'); if (!ok) bad++; };
run(0.5); turn(6, 3); const t0 = T; btn(24); run(0.5); btn(10); turn(3, -1);      // SERPENT, one scene held
const until = (bar) => run(t0 + bar * BAR - T);
until(1.5); tap(30, 132); until(2); let b = low(20, BAR); say(top(b) === 16, 'the drop comes when the eight bars are over', b);
until(12.5); tap(30, 116); until(13.5); tap(30, 132); until(17.5); tap(30, 148); until(18);      // GROOVE, the BUILD again, the DROP after four bars
b = low(16, BAR); say(top(b) <= 1 && Math.max(...b.slice(4)) < Math.max(...b) - 3, 'left early, it lands with the scene, once', b);
process.exit(bad ? 1 : 0);
