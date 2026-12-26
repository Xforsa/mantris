// TAPE let go after STOP: nothing comes back, and PLAY sounds again: node tests/tape.mjs [build/mantris.wasm]
import { readFile } from 'node:fs/promises';
const bytes = await readFile(process.argv[2] ?? 'build/mantris.wasm'), SR = 48000, BL = 128;
let mem; const env = { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store: () => -1 };
const { instance } = await WebAssembly.instantiate(bytes, { env }), e = instance.exports; mem = e.memory; e.vibe_wasm_init(SR);
let n = 0;
function run(sec) { let s = 0, k = 0; for (let i = Math.round(sec * SR / BL); i--;) { e.vibe_wasm_audio(BL, 0); const io = new Float32Array(mem.buffer, e.vibe_wasm_io(), 768); for (let j = 256; j < 256 + BL; j++) { s += io[j] * io[j]; k++; } if (n++ % 6 === 0) e.vibe_wasm_draw(); } return 10 * Math.log10(s / k + 1e-12); }
const btn = (id) => { e.vibe_wasm_event(3, id, 1, 0, 0); run(0.05); e.vibe_wasm_event(3, id, 0, 0, 0); }, tape = (on) => e.vibe_wasm_event(16, on ? 0 : 2, on, 221 * 512 + 459, 0);
const tap = (x, y) => { e.vibe_wasm_event(16, 0, 1, y * 512 + x, 0); run(0.05); e.vibe_wasm_event(16, 2, 0, y * 512 + x, 0); };
run(0.5); btn(24); run(0.5); btn(10); tap(30, 149); run(5); btn(14); run(0.4);      // the drop of the first demo, then FX
const plays = run(1); tape(1); run(1.8); btn(22); const before = run(0.05); tape(0); let back = -120; for (let i = 0; i < 40; i++) back = Math.max(back, run(0.1));
btn(23); run(0.3); const again = run(1.5);
tape(1); run(0.8); const held = run(0.2); tape(0); run(0.3); const live = run(1);
const ok = back <= before + 1 && again > plays - 12 && held < plays - 12 && live > plays - 12;
console.log(`plays ${plays.toFixed(0)} dB, tape held at STOP ${before.toFixed(0)}, let go: at most ${back.toFixed(0)}, PLAY again ${again.toFixed(0)}, held while it plays ${held.toFixed(0)}, let go ${live.toFixed(0)}: ${ok ? 'ok' : 'WRONG'}`);
process.exit(ok ? 0 : 1);
