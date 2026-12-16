// LIGHT SHOW: as it comes the demos have it and a new or a saved song does not; OFF and ON hold everywhere and are remembered
// node tests/light.mjs [build/mantris.wasm]
import { readFile } from 'node:fs/promises';
const mod = await WebAssembly.compile(await readFile(process.argv[2] || 'build/mantris.wasm'));
let files, e, bad = 0; const M = () => e.memory.buffer;
async function boot() {
  e = (await WebAssembly.instantiate(mod, { env: { vibe_host_log() {}, vibe_host_request() {}, vibe_host_store(op, np, nl, dp, len) {
    const nm = nl > 0 ? Buffer.from(new Uint8Array(M(), np, nl)).toString('latin1') : '', f = files.get(nm);
    if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(M(), dp, n).set(f.subarray(0, n)); return f.length; }
    if (op === 1) { files.set(nm, Uint8Array.from(new Uint8Array(M(), dp, len))); return 0; }
    if (op === 2) return f ? f.length : -1; if (op === 3) { files.delete(nm); return 0; } return -1; } } })).exports;
  e.vibe_wasm_init(48000); run(10); }
const ev = (a, b, c, d = 0) => e.vibe_wasm_event(a, b, c, d, 0), run = k => { while (k--) { e.vibe_wasm_audio(800, 0); e.vibe_wasm_draw(); } };
const btn = i => { ev(3, i, 1); ev(3, i, 0); run(3); }, knob = (i, d) => { ev(4, i, 0, d); run(3); };
const tap = (x, y) => { ev(19, 0, 1, y * 4096 + x); ev(19, 2, 0, y * 4096 + x); run(3); };
// the picture behind the MIX page moves: without it nothing moves there (its lower part has the messages, so only the upper one counts)
const lit = () => { btn(13); run(90); const grab = () => { const p = new Uint16Array(M(), e.vibe_wasm_draw(), 480 * 320), o = []; for (let y = 72; y < 192; y += 3) for (const x of [2, 67, 133, 199, 265]) o.push(p[y * 480 + x]); return o; };
const a = grab(); run(40); const b = grab(); return a.filter((v, i) => v !== b[i]).length > 5; };
const want = (what, v) => { const g = lit(); if (g !== v) bad++; console.log(`${g === v ? 'ok  ' : 'FAIL'} ${what}: ${g ? 'light' : 'calm'}`); };
const light = n => { btn(10); btn(0); btn(3); btn(3); knob(0, -1); knob(0, -1); knob(0, -1); for (let i = 0; i < n; i++) knob(0, 1); btn(0); };
async function open(what) { await boot(); if (what === 'demo') { ev(3, 24, 1); ev(3, 24, 0); run(5); } else if (what === 'new') { btn(1); run(5); } else btn(0); run(60); }
const io = v => [...(files.get('io') || [])][4];
files = new Map(); await open('demo'); want('a demo, as it comes', true);
light(1); want('a demo, OFF', false); if (io() !== 1) bad++, console.log('FAIL OFF is not kept', io());
light(2); want('a demo, ON', true); light(0); want('a demo, DEMOS ONLY', true);
btn(10); btn(4); btn(0); run(30); want('the same demo, saved as a song', false);
light(2); want('my song, ON', true); light(0); want('my song, DEMOS ONLY', false);
tap(808, 290); want('my song, the right arrow on PERFORM', true); if (io() !== 2) bad++, console.log('FAIL the arrow sets', io());
light(0); e.vibe_wasm_event(1, 0, 0, 0, 0); await open('cont'); want('CONTINUE with my song', false);
files = new Map(); await open('new'); want('a new song', false); light(2); btn(15); for (const p of [0, 4, 8, 12]) { ev(1, p, 1, 0.8); ev(1, p, 0); run(2); } btn(23); run(120); want('a new song with a kick, ON', true);
files = new Map([['io', Uint8Array.from([0, 0, 0, 0, 1])]]); await open('demo'); want('a demo, switched off in an older version', false);
files = new Map([['io', Uint8Array.from([0, 0, 0, 0, 0])]]); await open('demo'); want('a demo, left on in an older version', true);
console.log(bad ? `light: ${bad} wrong` : 'light: ok'); process.exit(bad ? 1 : 0);
