// plays a scenario on MANTRIS with the VIBE's own controls and keeps screenshots and the sound:
// node tools/scenario.mjs build/mantris.wasm scenario.txt outdir
// a line: NOTEON n | NOTEOFF n | HOLD n secs | K n | F n | SHIFT <line> | PUSH | RETURN | HOME | PLAY | STOP | REC | OCT- | OCT+
//         DATA n | ENC n d | A d | B d | PAD n | KEY n | TAP x y | DRAG x1 y1 x2 y2 | WAIT s | SHOT name | SHOTNOW name (no settling: a struck sound still rings) | WAV name | # note
import { readFile, writeFile, mkdir } from 'node:fs/promises';
const [wasm, scen, outdir = 'build/scenario', plain] = process.argv.slice(2);   // plain: shots by name only
await mkdir(outdir, { recursive: true });
const files = new Map();
let mem;
const str = (p, n) => Buffer.from(new Uint8Array(mem.buffer, p, n)).toString('latin1');
const { instance } = await WebAssembly.instantiate(await readFile(wasm), {
  env: {
    vibe_host_log() {}, vibe_host_request() {},
    vibe_host_store(op, np, nl, dp, len) {
      const name = nl > 0 ? str(np, nl) : '';
      if (op === 0) { const f = files.get(name); if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(mem.buffer, dp, n).set(f.subarray(0, n)); return f.length; }
      if (op === 1) { files.set(name, Buffer.from(new Uint8Array(mem.buffer, dp, len))); return len; }
      if (op === 2) { const f = files.get(name); return f ? f.length : -1; }
      if (op === 3) { files.delete(name); return 0; }
      return -1;
    }
  }
});
const e = instance.exports; mem = e.memory;
const SR = 48000, BL = 128;
e.vibe_wasm_init(SR);
let blocks = 0, rec = null;
const L = [], R = [];
function run(sec) {
  const n = Math.max(1, Math.round(sec * SR / BL));
  for (let i = 0; i < n; i++) {
    e.vibe_wasm_audio(BL, 0);
    if (rec) { const io = new Float32Array(mem.buffer, e.vibe_wasm_io(), 768); L.push(Float32Array.from(io.subarray(256, 256 + BL))); R.push(Float32Array.from(io.subarray(512, 512 + BL))); }
    if (blocks++ % 6 === 0) e.vibe_wasm_draw();
  }
}
const ev = (t, id, d, v) => e.vibe_wasm_event(t, id, d, v, 0);
const btn = id => { ev(3, id, 1, 0); run(0.03); ev(3, id, 0, 0); run(0.12); };
const BN = { PUSH: 24, RETURN: 16, HOME: 17, PLAY: 23, STOP: 22, REC: 21, 'OCT-': 7, 'OCT+': 8 };
function png(path) {
  const W = 480, H = 320, pic = new Uint16Array(mem.buffer, e.vibe_wasm_draw(), W * H);
  const rows = Buffer.alloc((W * 3 + 1) * H);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const p = pic[y * W + x], o = y * (W * 3 + 1) + x * 3 + 1;
    rows[o] = Math.round((p >> 11) * 255 / 31); rows[o + 1] = Math.round(((p >> 5) & 63) * 255 / 63); rows[o + 2] = Math.round((p & 31) * 255 / 31);
  }
  return writePng(path, W, H, rows);
}
async function writePng(path, W, H, rows) {
  const { deflateSync } = await import('node:zlib');
  const T = []; for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; T[n] = c >>> 0; }
  const chunk = (type, data) => { const body = Buffer.concat([Buffer.from(type), data]); let c = 0xffffffff; for (const x of body) c = T[(c ^ x) & 255] ^ (c >>> 8);
    const a = Buffer.alloc(4), z = Buffer.alloc(4); a.writeUInt32BE(data.length); z.writeUInt32BE((c ^ 0xffffffff) >>> 0); return Buffer.concat([a, body, z]); };
  const hd = Buffer.alloc(13); hd.writeUInt32BE(W, 0); hd.writeUInt32BE(H, 4); hd[8] = 8; hd[9] = 2;
  await writeFile(path, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', hd), chunk('IDAT', deflateSync(rows)), chunk('IEND', Buffer.alloc(0))]));
}
async function wav(path) {
  const N = L.length * BL, buf = Buffer.alloc(44 + N * 4);
  buf.write('RIFF', 0); buf.writeUInt32LE(36 + N * 4, 4); buf.write('WAVEfmt ', 8); buf.writeUInt32LE(16, 16); buf.writeUInt16LE(1, 20); buf.writeUInt16LE(2, 22);
  buf.writeUInt32LE(SR, 24); buf.writeUInt32LE(SR * 4, 28); buf.writeUInt16LE(4, 32); buf.writeUInt16LE(16, 34); buf.write('data', 36); buf.writeUInt32LE(N * 4, 40);
  let o = 44, pk = 0, sq = 0;
  for (let b = 0; b < L.length; b++) for (let i = 0; i < BL; i++) { const l = L[b][i], r = R[b][i]; pk = Math.max(pk, Math.abs(l), Math.abs(r)); sq += l * l;
    buf.writeInt16LE(Math.max(-32767, Math.min(32767, Math.round(l * 32767))), o); buf.writeInt16LE(Math.max(-32767, Math.min(32767, Math.round(r * 32767))), o + 2); o += 4; }
  await writeFile(path, buf);
  return { secs: N / SR, peak: pk, rms: Math.sqrt(sq / Math.max(1, N)) };
}
run(0.5);
let shot = 0;
async function line(s) {
  const w = s.trim().split(/\s+/), c = w[0].toUpperCase(), n = w.slice(1).map(Number);
  if (!c || c.startsWith('#')) return;
  if (c === 'SHIFT') { ev(3, 6, 1, 0); run(0.02); await line(w.slice(1).join(' ')); ev(3, 6, 0, 0); run(0.05); return; }
  if (c === 'K') return btn(9 + n[0]);
  if (c === 'F') return btn(n[0] - 1);
  if (c === 'FS') { ev(3, n[0] - 1, 1, 0.9); run(0.05); ev(3, n[0] - 1, 0, 0); run(0.1); return; }   // an F key from a click low on the display
  if (c in BN) return btn(BN[c]);
  if (c === 'DATA') { const d = Math.sign(n[0]); for (let i = 0; i < Math.abs(n[0]); i++) { ev(4, 6, 0, d); run(0.02); } run(0.1); return; }
  if (c === 'ENC') { for (let i = 0; i < Math.abs(n[1]); i++) { ev(4, n[0] - 1, 0, Math.sign(n[1])); run(0.02); } run(0.08); return; }
  if (c === 'A' || c === 'B') { for (let i = 0; i < Math.abs(n[0]); i++) { ev(4, c === 'A' ? 4 : 5, 0, Math.sign(n[0])); run(0.02); } run(0.08); return; }
  if (c === 'PAD') { ev(1, n[0] - 1, 1, 0.8); run(0.05); ev(1, n[0] - 1, 0, 0); run(0.1); return; }
  if (c === 'NOTEON') { ev(2, n[0], 1, 0.8); run(0.05); return; }
  if (c === 'NOTEOFF') { ev(2, n[0], 0, 0); run(0.05); return; }
  if (c === 'HOLD') { ev(2, n[0], 1, 0.8); run(n[1]); ev(2, n[0], 0, 0); run(0.05); return; }   // HOLD key secs
  if (c === 'KEY') { ev(2, n[0], 1, 0.8); run(0.2); ev(2, n[0], 0, 0); run(0.05); return; }
  if (c === 'TAP') { const v = n[1] * 512 + n[0]; ev(16, 0, 1, v); run(0.03); ev(16, 2, 0, v); run(0.12); return; }
  if (c === 'DRAG') { const st = 12; ev(16, 0, 1, n[1] * 512 + n[0]); run(0.02);
    for (let i = 1; i <= st; i++) { const x = Math.round(n[0] + (n[2] - n[0]) * i / st), y = Math.round(n[1] + (n[3] - n[1]) * i / st); ev(16, 1, 1, y * 512 + x); run(0.02); }
    ev(16, 2, 0, n[3] * 512 + n[2]); run(0.1); return; }
  if (c === 'WAIT') return run(n[0]);
  if (c === 'SHOT' || c === 'SHOTNOW') { if (plain && c === 'SHOT') run(1.8); e.vibe_wasm_draw(); const p = plain ? `${outdir}/${w[1]}.png` : `${outdir}/${String(++shot).padStart(2, '0')}-${w[1]}.png`; await png(p); console.log('shot', p); return; }
  if (c === 'WAV') { if (!rec) { rec = true; L.length = R.length = 0; return; } rec = null; const r = await wav(`${outdir}/${w[1]}.wav`); console.log('wav', w[1], r.secs.toFixed(1) + 's', 'peak', r.peak.toFixed(3), 'rms', r.rms.toFixed(4)); return; }
  throw new Error('unknown: ' + s);
}
for (const s of (await readFile(scen, 'utf8')).split('\n')) await line(s);
