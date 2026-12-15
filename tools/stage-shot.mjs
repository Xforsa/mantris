// renders MANTRIS' stage (832 x 468) to PNG: node tools/stage-shot.mjs build/mantris.wasm out.png SECONDS ['t,type,id,down,value;...']
import { readFile, writeFile } from 'node:fs/promises';
import { deflateSync } from 'node:zlib';
const [wasm, out, secs = '6', evs = ''] = process.argv.slice(2);
const { instance } = await WebAssembly.instantiate(await readFile(wasm), {
  env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store() { return -1; } }
});
const api = instance.exports;
api.vibe_wasm_init(48000);
const events = evs ? evs.split(';').map(s => s.split(',').map(Number)) : [];
const blocks = Math.round(Number(secs) * 48000 / 256);
let ei = 0;
for (let b = 0; b < blocks; b++) {
  const t = b * 256 / 48000;
  while (ei < events.length && events[ei][0] <= t) { const [, ty, id, dn, v] = events[ei++]; api.vibe_wasm_event(ty, id, dn, v, 0); }
  api.vibe_wasm_audio(256, 0);
  if (b % 3 === 0) { api.vibe_wasm_draw(); api.vibe_wasm_stage_draw(); }
}
const W = 832, H = 468;
const pic = new Uint16Array(api.memory.buffer, api.vibe_wasm_stage_draw(), W * H);
const rows = Buffer.alloc((W * 3 + 1) * H);
for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
  const p = pic[y * W + x], o = y * (W * 3 + 1) + x * 3 + 1;
  rows[o] = Math.round((p >> 11) * 255 / 31); rows[o + 1] = Math.round(((p >> 5) & 63) * 255 / 63); rows[o + 2] = Math.round((p & 31) * 255 / 31);
}
const crcT = []; for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; crcT[n] = c >>> 0; }
const chunk = (type, data) => {
  const body = Buffer.concat([Buffer.from(type), data]); let c = 0xffffffff;
  for (const x of body) c = crcT[(c ^ x) & 255] ^ (c >>> 8);
  const a = Buffer.alloc(4), z = Buffer.alloc(4); a.writeUInt32BE(data.length); z.writeUInt32BE((c ^ 0xffffffff) >>> 0);
  return Buffer.concat([a, body, z]);
};
const hd = Buffer.alloc(13); hd.writeUInt32BE(W, 0); hd.writeUInt32BE(H, 4); hd[8] = 8; hd[9] = 2;
await writeFile(out, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', hd), chunk('IDAT', deflateSync(rows)), chunk('IEND', Buffer.alloc(0))]));
console.log(out);
