// the captions over F1-F6: seven letters fit, so no two on one page may read the same, and none may be a longer name cut off
// node tests/labels.mjs [build/mantris.wasm]
import { readFile } from 'node:fs/promises';
const src = await readFile(new URL('../firmware/mantris/ui.c', import.meta.url), 'latin1');
const e = (await WebAssembly.instantiate(await readFile(process.argv[2] || 'build/mantris.wasm'), { env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store: () => -1 } })).instance.exports;
e.vibe_wasm_init(48000);
const ev = (a, b, c, d = 0) => e.vibe_wasm_event(a, b, c, d, 0); let n = 0, bad = 0; const seen = new Set();
const run = k => { while (k--) { e.vibe_wasm_audio(256, 0); if (n++ % 4 === 0) e.vibe_wasm_draw(); } }, btn = i => { ev(3, i, 1); ev(3, i, 0); run(8); }, shift = i => { ev(3, 6, 1); btn(i); ev(3, 6, 0); run(4); };
const caps = () => Array.from({ length: 6 }, (_, i) => Buffer.from(new Uint8Array(e.memory.buffer, e.vibe_wasm_labels() + i * 8, 8)).toString('latin1').split('\0')[0].trim());
const names = [...new Set([...src.matchAll(/"([A-Z0-9][A-Z0-9 \/+.&-]{7,})"/g)].map(m => m[1]))];
const look = where => { const c = caps(); run(1); const full = c.filter(Boolean); c.forEach(s => seen.add(s));
  if (new Set(full).size !== full.length) { bad++; console.log(`${where}: two the same: ${c.join(' | ')}`); }
  for (const s of full) if (s.length === 7) { const cut = names.filter(x => x.startsWith(s) && x.length > 7 && !/^(INSERT|RESPONS|DRAWBAR|ATTRACT|SPECTR)/.test(s)); if (cut.length && src.indexOf(`"${s}"`) < 0) { bad++; console.log(`${where}: ${s} is cut from ${cut[0]}`); } } };
run(20); look('start'); btn(1); run(10);
const K = ['HOME', 'SOUND', 'MOD', 'MIX', 'FX', 'SEQ'];
for (let eng = 0; eng < 30; eng++) {
  btn(11); look(`SOUND, engine ${eng}`); btn(12); look(`MOD, engine ${eng}`); btn(1); btn(1); look(`MOD again, engine ${eng}`);
  btn(11); shift(1); run(8); }
for (let k = 0; k < 6; k++) for (let f = 0; f < 6; f++) { btn(10 + k); btn(f); look(`${K[k]} F${f + 1}`); btn(f); look(`${K[k]} F${f + 1} again`); btn(16); btn(16); }
for (const k of [0, 5]) { btn(10 + k); ev(3, 6, 1); run(8); look(`${K[k]} with SHIFT`); ev(3, 6, 0); run(4); }
console.log(`labels: ${bad ? bad + ' wrong' : 'ok'}   ${seen.size} captions`); process.exit(bad ? 1 : 0);
