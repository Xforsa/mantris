// renders MANTRIS to a WAV with parameters and events:
// node tools/render.mjs build/mantris.wasm out.wav SECONDS ['t,type,id,down,value;...'] ['t,param,value;...'] [stage.png]
import { readFile, writeFile } from 'node:fs/promises';
const [wasm, out, secs = '8', evs = '', prs = ''] = process.argv.slice(2);
const { instance } = await WebAssembly.instantiate(await readFile(wasm), {
  env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store() { return -1; } }
});
const e = instance.exports, sr = 48000, block = 128;
e.vibe_wasm_init(sr);
const parse = s => s ? s.split(';').filter(Boolean).map(x => x.split(',').map(Number)) : [];
const events = parse(evs).map(a => ({ t: a[0], f: () => e.vibe_wasm_event(a[1], a[2], a[3], a[4], 0) }));
const params = parse(prs).map(a => ({ t: a[0], f: () => { e.vibe_wasm_param_set(a[1], a[2]); } }));
const all = [...events, ...params].sort((a, b) => a.t - b.t);
const blocks = Math.ceil(Number(secs) * sr / block), N = blocks * block;
const L = new Float32Array(N), R = new Float32Array(N);
let k = 0;
for (let b = 0; b < blocks; b++) {
  while (k < all.length && all[k].t <= b * block / sr) all[k++].f();
  e.vibe_wasm_audio(block, 0);
  const io = new Float32Array(e.memory.buffer, e.vibe_wasm_io(), 256 * 3);
  L.set(io.subarray(256, 256 + block), b * block); R.set(io.subarray(512, 512 + block), b * block);
  if (b % 6 === 0) { e.vibe_wasm_draw(); if (e.vibe_wasm_stage_draw) e.vibe_wasm_stage_draw(); }   // the stage too: its touches count only while it is shown
}
const buf = Buffer.alloc(44 + N * 4);
buf.write('RIFF', 0); buf.writeUInt32LE(36 + N * 4, 4); buf.write('WAVEfmt ', 8); buf.writeUInt32LE(16, 16); buf.writeUInt16LE(1, 20); buf.writeUInt16LE(2, 22);
buf.writeUInt32LE(sr, 24); buf.writeUInt32LE(sr * 4, 28); buf.writeUInt16LE(4, 32); buf.writeUInt16LE(16, 34); buf.write('data', 36); buf.writeUInt32LE(N * 4, 40);
for (let i = 0; i < N; i++) { buf.writeInt16LE(Math.max(-32767, Math.min(32767, Math.round(L[i] * 32767))), 44 + i * 4); buf.writeInt16LE(Math.max(-32767, Math.min(32767, Math.round(R[i] * 32767))), 46 + i * 4); }
await writeFile(out, buf);
