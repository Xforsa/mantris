// the message that pops up over a page stays readable while it fades: node tests/toast.mjs [build/mantris.wasm] [-v]
// Draws every frame of one message and measures the contrast between its box and its letters.
import { readFile } from 'node:fs/promises';
const args = process.argv.slice(2), verbose = args.includes('-v');
const { instance } = await WebAssembly.instantiate(await readFile(args.find(a => a !== '-v') ?? 'build/mantris.wasm'), {
  env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store() { return -1; } }
});
const api = instance.exports, W = 480;
api.vibe_wasm_init(48000);
const ev = (t, id, d, v) => api.vibe_wasm_event(t, id, d, v, 0), btn = id => { ev(3, id, 1, 0); ev(3, id, 0, 0); };
const step = () => { for (let i = 0; i < 2; i++) api.vibe_wasm_audio(800 / 4, 0); for (let i = 0; i < 6; i++) api.vibe_wasm_audio(200, 0); };   // 1600 samples: one tick of the messages
const pic = () => new Uint16Array(api.memory.buffer, api.vibe_wasm_draw(), W * 320).slice();
const lum = p => { const f = v => v <= 0.04045 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4; return 0.2126 * f((p >> 11) / 31) + 0.7152 * f((p >> 5 & 63) / 63) + 0.0722 * f((p & 31) / 31); };
for (let i = 0; i < 30; i++) { step(); pic(); }
btn(1); for (let i = 0; i < 90; i++) { step(); pic(); }             // NEW SONG, its message gone
btn(10); for (let i = 0; i < 90; i++) { step(); pic(); }                            // HOME, nothing plays
btn(22);                                                                            // STOP while stopped: BACK TO INTRO
const frames = [];
for (let k = 0; k < 80; k++) {
  step(); const p = pic(), n = new Map();
  for (let y = 295; y < 315; y++) for (let x = 190; x < 290; x++) { const c = p[y * W + x]; n.set(c, (n.get(c) ?? 0) + 1); }
  frames.push([...n].sort((a, b) => b[1] - a[1]).map(x => x[0]));                   // the commonest colour is the box, the next the letters
}
const rest = frames.at(-1)[0];
let seen = 0, worst = [99, -1];
for (let k = 3; k < frames.length && frames[k][0] !== rest; k++) {                  // (the first two: it still pops up)
  const [a, b = a] = frames[k], [hi, lo] = [lum(a), lum(b)].sort((x, y) => y - x), c = (hi + 0.05) / (lo + 0.05);
  seen++; if (c < worst[0]) worst = [c, k];
  if (verbose) console.log(k, a.toString(16).padStart(4, '0'), b.toString(16).padStart(4, '0'), c.toFixed(2));
}
const ok = seen > 30 && worst[0] >= 4.5;
console.log(ok ? 'ok  ' : 'BAD ', `${seen} frames, the weakest contrast ${worst[0].toFixed(2)} at frame ${worst[1]} (4.5 or more wanted)`);
process.exit(ok ? 0 : 1);
