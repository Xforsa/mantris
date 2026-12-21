// how long scenes play, heard on the outputs: node tests/scenes.mjs [build/mantris.wasm] [-v]
// A song where scene N sounds only on track N, every track on its own pair of outputs. Each bar is named by the track that
// strikes on its first beat; a * is a scene's first bar (only there the clip has a hit between the beats).
import { readFile } from 'node:fs/promises';
const args = process.argv.slice(2), verbose = args.includes('-v');
const bytes = await readFile(args.find(a => a !== '-v') ?? 'build/mantris.wasm');
const SR = 48000, BL = 128, BAR = 750;            // 120 BPM: a bar of 4/4 is 750 blocks
const NT = 8, NCLIP = 8, NSTEP = 128;
const TRACK = 145, CLIP = 16 + 8 * NSTEP * 3 + 4 + NSTEP / 2 + 48, CLIPS = 6 + NT * TRACK, FOLLOW = CLIPS + NT * NCLIP * CLIP;

async function box(files) {
  let mem;
  const env = {
    vibe_host_log() {}, vibe_host_request() {},
    vibe_host_store(op, np, nl, dp, len) {
      const name = nl > 0 ? Buffer.from(new Uint8Array(mem.buffer, np, nl)).toString('latin1') : '', f = files.get(name);
      if (op === 0) { if (!f) return -1; const n = Math.min(len, f.length); new Uint8Array(mem.buffer, dp, n).set(f.subarray(0, n)); return f.length; }
      if (op === 1) { files.set(name, Buffer.from(new Uint8Array(mem.buffer, dp, len))); return 0; }
      if (op === 2) return f ? f.length : -1;
      if (op === 3) { files.delete(name); return 0; }
      return -1;
    }
  };
  const { instance } = await WebAssembly.instantiate(bytes, { env });
  const api = instance.exports; mem = api.memory;
  new DataView(mem.buffer).setInt32(api.vibe_wasm_ports() + 8, 16, true);      // sixteen outputs
  api.vibe_wasm_init(SR);
  return { api, mem };
}

// the first demo as the firmware saves it, unpacked: a song to start from
const base = await (async () => {
  const files = new Map(), { api } = await box(files);
  api.vibe_wasm_event(18, 0, 1, 0, 0);
  const f = files.get('auto.mts'); if (!f) throw new Error('no song saved');
  const w = new Uint32Array(f.buffer.slice(f.byteOffset, f.byteOffset + f.length)), out = [];
  for (let i = 2; i < w.length;) { const t = w[i++]; if (t & 0x80000000) { const v = w[i++]; for (let j = t & 0x7FFFFFFF; j--;) out.push(v); } else for (let j = t; j--;) out.push(w[i++]); }
  return Uint32Array.from(out);
})();

// follow: one entry a scene, [next scene or -1, bars]; every scene stops the tracks it has no clip for
function song(follow, meter = 0) {
  const s = base.slice(), f = new Float32Array(s.buffer);
  f[2] = 120; f[3] = 0; s[base.length - 60 + 50] = meter;
  const bar16 = [16, 12, 20][meter];
  for (let t = 1; t < NT; t++) s.copyWithin(6 + t * TRACK, 6, 6 + TRACK);       // every track the first demo's drums
  for (let t = 0; t < NT; t++) { const k = 6 + t * TRACK; s.fill(0, k + 81, k + 96); f[k + 96] = 0.8; s.fill(0, k + 97, k + 100); s[k + 100] = s[k + 101] = 0; s.fill(0, k + 137, k + 145); }
  s.fill(0, CLIPS, FOLLOW + NCLIP);
  for (let k = CLIPS; k < FOLLOW; k += CLIP) for (let r = 0; r < 8; r++) s[k + r * 2] = 15 | 2 << 8;      // an empty clip: rows of a bar, in sixteenths
  for (let c = 0; c < follow.length; c++) {
    const k = CLIPS + (c * NCLIP + c) * CLIP, len = bar16 * 8;
    for (let r = 0; r < 8; r++) s[k + r * 2] = (Math.min(len, 128) - 1) | 2 << 8;
    for (let st = 0; st < len && st < 128; st++) if (st % bar16 === 0 || st === 2) s[k + 16 + (2 * NSTEP + st) * 3] = 110;
    s[k + 16 + 8 * NSTEP * 3] = 1; s[k + 16 + 8 * NSTEP * 3 + 1] = Math.min(len, 128);
    s[FOLLOW + c] = (follow[c][0] + 1) | follow[c][1] << 8 | 1 << 16;
  }
  const out = new Uint32Array(s.length + 3); out[0] = 0x3153544D; out[1] = s.length; out[2] = s.length; out.set(s, 3);
  return Buffer.from(out.buffer);
}

// acts: [bar (a fraction is fine), what]: 'play', 'stop', a scene's number (tapped on HOME), or a function
async function listen(follow, acts, bars, { meter = 0, host = null } = {}) {
  const files = new Map([['auto.mts', song(follow, meter)], ['io', Buffer.from([0, 0, 0, 1])]]);
  const { api, mem } = await box(files), ev = (t, id, d, v) => api.vibe_wasm_event(t, id, d, v, 0);
  const barBl = BAR * [16, 12, 20][meter] / 16;
  let n = 0; const block = keep => {
    if (host) host(new DataView(mem.buffer, api.vibe_wasm_transport(), 64), keep ? pos : -1);
    api.vibe_wasm_audio(BL, 0);
    if (keep) for (let t = 0; t < 7; t++) tr[t].set(new Float32Array(mem.buffer, api.vibe_wasm_ports() + 14864 + t * 2 * 256 * 4, BL), pos * BL);
    if (n++ % 6 === 0) api.vibe_wasm_draw();
  };
  const total = Math.round(bars * barBl), tr = Array.from({ length: 7 }, () => new Float32Array(total * BL));
  let pos = 0;
  const btn = id => { ev(3, id, 1, 0); ev(3, id, 0, 0); };
  const tap = (x, y) => { ev(16, 0, 1, y * 512 + x); ev(16, 2, 0, y * 512 + x); };
  for (let i = 0; i < 100; i++) block(0);
  btn(24); for (let i = 0; i < 60; i++) block(0);                                   // CONTINUE
  btn(10); for (let i = 0; i < 100; i++) block(0);                                  // HOME
  const todo = acts.map(([b, w]) => [Math.round(b * barBl), w]);
  for (; pos < total; pos++) {
    while (todo.length && todo[0][0] <= pos) { const w = todo.shift()[1]; if (w === 'play') btn(23); else if (w === 'stop') btn(22); else if (typeof w === 'function') w({ btn, tap, ev }); else tap(30, 102 + 17 * w + 8); }
    block(1);
  }
  const pk = (a, from, len) => { let p = 0; for (let i = Math.max(0, from); i < from + len && i < a.length; i++) p = Math.max(p, Math.abs(a[i])); return p; };
  const hit = (a, at) => { const x = pk(a, at, 480), b = pk(a, at - 600, 480); return x > 0.005 && x > 3 * b; };
  const heard = [];
  for (let b = 0; b < bars; b++) {
    const at = b * barBl * BL, s = tr.map((a, t) => hit(a, at) ? t + (hit(a, at + SR / 4) ? '*' : '') : '').filter(x => x !== '');
    heard.push(s.join('+') || '-');
  }
  return heard.join(' ');
}
const run = (s, n) => [s + '*', ...Array(n - 1).fill(String(s))].join(' ');       // scene s for n bars

let bad = 0;
async function check(name, got, want) {
  got = await got; const ok = got === want; if (!ok) bad++;
  console.log(ok ? 'ok  ' : 'BAD ', name); if (!ok || verbose) console.log('       heard ', got); if (!ok) console.log('       wanted', want);
}
const CH = [[1, 4], [2, 3], [3, 1], [4, 2], [0, 2]], LAST = [[1, 8], [2, 3], [3, 1], [-1, 0], [1, 8]];
await check('the song plays itself', listen(CH, [[0, 'play']], 13), [run(0, 4), run(1, 3), run(2, 1), run(3, 2), run(4, 2), run(0, 1)].join(' '));
await check('a scene picked while playing', listen(LAST, [[0, 'play'], [1.3, 1]], 8), [run(0, 2), run(1, 3), run(2, 1), run(3, 2)].join(' '));
await check('a scene of 1 bar picked while playing', listen(LAST, [[0, 'play'], [1.3, 2]], 5), [run(0, 2), run(2, 1), run(3, 2)].join(' '));
await check('picked just before the bar', listen(LAST, [[0, 'play'], [1.95, 1]], 8), [run(0, 3), run(1, 3), run(2, 1), run(3, 1)].join(' '));
await check('the same scene picked again', listen(LAST, [[0, 'play'], [1.3, 1], [3.3, 1]], 9), [run(0, 2), run(1, 2), run(1, 3), run(2, 1), run(3, 1)].join(' '));
await check('another scene picked in the same bar', listen(LAST, [[0, 'play'], [1.2, 2], [1.4, 1]], 7), [run(0, 2), run(1, 3), run(2, 1), run(3, 1)].join(' '));
await check('a scene picked from a stop', listen(LAST, [[0, 1]], 6), [run(1, 3), run(2, 1), run(3, 2)].join(' '));
await check('a scene of 1 bar picked from a stop', listen(LAST, [[0, 2]], 3), [run(2, 1), run(3, 2)].join(' '));
await check('stopped in the middle, played again', listen(LAST, [[0, 1], [2.5, 'stop'], [3, 'play']], 8), [run(1, 3), run(1, 3), run(2, 1), run(3, 1)].join(' '));
await check('picked, stopped before it starts, played', listen(LAST, [[0, 'play'], [1.3, 1], [1.4, 'stop'], [2, 'play']], 8), [run(0, 2), run(1, 3), run(2, 1), run(3, 2)].join(' '));
await check('picked in 3/4', listen(LAST, [[0, 'play'], [1.3, 1]], 7, { meter: 1 }), [run(0, 2), run(1, 3), run(2, 1), run(3, 1)].join(' '));
const dawPlays = (v, pos) => {                                                       // a DAW at 120 BPM, playing from its first bar
  v.setInt32(0, 1, true); v.setInt32(4, pos >= 0 ? 1 : 0, true); v.setFloat32(8, 120, true); v.setInt32(12, 4, true); v.setInt32(16, 4, true);
  v.setFloat64(24, Math.max(0, pos) * BL / (SR / 2), true); v.setFloat64(32, Math.floor(Math.max(0, pos) / BAR) * 4, true);
};
await check('a DAW plays, a scene picked', listen(LAST, [[1.3, 1]], 8, { host: dawPlays }), [run(0, 2), run(1, 3), run(2, 1), run(3, 2)].join(' '));
// the grid from the knobs alone: A along the tracks, B along the scenes; pressed, A stops and starts the track, B plays the
// clip under the frame (the VIBE Box: extra buttons 69 and 68; knobs 1-3 pressed, 64-66: track, clip, scene)
const STAY = Array(5).fill([-1, 0]), knob = (id, n) => c => { for (let i = 0; i < Math.abs(n); i++) c.ev(4, id, 0, Math.sign(n)); }, push = id => c => c.btn(id);
const A = 4, B = 5, TRACK_ON = 68, CLIP_GO = 69, K1 = 64, K2 = 65, K3 = 66;
const go = (at, t, s, id) => [[at, knob(A, t)], [at, knob(B, s)], [at, push(id)]];
for (const [what, clip, track] of [['', CLIP_GO, TRACK_ON], [' (knobs 1-3)', K2, K1]]) {
  await check('a clip played from the knobs' + what, listen(STAY, [[0, 'play'], ...go(1.3, 2, 2, clip)], 5), '0* 0 0+2* 0+2 0+2');
  await check('a clip played from a stop' + what, listen([[-1, 0], [-1, 0], [-1, 0]], [[0, 'play'], [0.9, 'stop'], ...go(2, 2, 2, clip)], 4), '0* - 2* 2');
  await check('the clip off and on again' + what, listen(STAY, [[0, 'play'], ...go(1.3, 2, 2, clip), [3.3, push(clip)], [5.3, push(clip)]], 8), '0* 0 0+2* 0+2 0 0 0+2* 0+2');
  await check('pressed twice before the bar: nothing changes' + what, listen(STAY, [[0, 'play'], [1.2, push(clip)], [1.5, push(clip)], ...go(2.2, 2, 2, clip), [2.5, push(clip)]], 5), '0* 0 0 0 0');
  await check('a track stopped and started' + what, listen(STAY, [[0, 'play'], [1.3, push(track)], [3.3, push(track)]], 6), '0* 0 - - 0* 0');
  await check('stopped and started in one bar' + what, listen(STAY, [[0, 'play'], [1.2, push(track)], [1.5, push(track)]], 4), '0* 0 0 0');
}
await check('the scene under the frame', listen(STAY, [[0, 'play'], ...go(1.3, 0, 3, 24)], 4), '0* 0 3* 3');
await check('the scene under the frame (knob 3)', listen(STAY, [[0, 'play'], ...go(1.3, 0, 3, K3)], 4), '0* 0 3* 3');
await check('walking the grid plays nothing', listen(STAY, [[0, 'play'], [1.1, knob(A, 5)], [1.2, knob(B, 4)], [1.3, knob(A, -3)], [1.4, knob(B, -9)]], 4), '0* 0 0 0');
await check('pads on HOME: scenes and mutes', listen(STAY, [[0, 'play'], [1.3, c => { c.ev(1, 2, 1, 1); c.ev(1, 2, 0, 0); }], [3.8, c => { c.ev(1, 10, 1, 1); c.ev(1, 10, 0, 0); }]], 6), '0* 0 2* 2 - -');
const cell = (t, r) => c => c.tap(62 + t * 51 + 20, 102 + 17 * r + 8);
await check('one clip by taps: on, off, alone from a stop', listen(STAY, [[0, 'play'], [1.2, cell(2, 2)], [1.4, cell(2, 2)], [3.3, cell(2, 2)], [4.2, 'stop'], [5, cell(3, 3)], [5, cell(3, 3)]], 7), '0* 0 0+2* 0+2 0 3* 3');
await check('one clip with SHIFT + a pad', listen(STAY, [[0, 'play'], [1.2, knob(B, 2)], [1.3, c => { c.ev(3, 6, 1, 0); c.ev(1, 10, 1, 1); c.ev(1, 10, 0, 0); c.ev(3, 6, 0, 0); }]], 4), '0* 0 0+2* 0+2');
await check('a song that plays itself leaves a clip picked by hand', listen([[1, 3], [2, 3], [-1, 0], [-1, 0], [-1, 0]], [[0, 'play'], [1.3, push(TRACK_ON)], ...go(3.3, 4, 4, CLIP_GO)], 9), '0* 0 - 1* 1+4* 1+4 2*+4 2+4 2+4');
await check('a scene takes every track back', listen([[1, 3], [2, 3], [-1, 0], [-1, 0], [-1, 0]], [[0, 'play'], ...go(1.3, 4, 4, CLIP_GO), [4.3, 2]], 7), '0* 0 0+4* 1*+4 1+4 2* 2');
await check('a clip alone stays alone', listen([[1, 2], [2, 2], [-1, 0]], [[0, 'play'], [0.9, 'stop'], ...go(2, 0, 0, CLIP_GO)], 7), '0* - 0* 0 0 0 0');
// PLAY held: the scene stays; held again: the song goes on at the end of its bars. Tapped while it plays: the first scene again
const HELD = b => [[b, c => c.ev(3, 23, 1, 0)], [b + 0.4, c => c.ev(3, 23, 0, 0)]];
await check('PLAY held: the scene stays, held again: the song goes on', listen(CH, [[0, 'play'], ...HELD(1.3), ...HELD(9.3)], 16), [run(0, 8), run(0, 4), run(1, 3), run(2, 1)].join(' '));
await check('held, a scene of 1 bar picked: that one stays', listen(CH, [[0, 'play'], ...HELD(0.3), [1.3, 2]], 7), [run(0, 2), run(2, 5)].join(' '));
await check('PLAY held from a stop: it plays and stays', listen(CH, HELD(0), 7), run(0, 7));
await check('held, stopped, played again: it still stays', listen(LAST, [[0, 1], ...HELD(1.3), [2.5, 'stop'], [3, 'play']], 9), [run(1, 3), run(1, 6)].join(' '));
await check('PLAY tapped while it plays: the first scene', listen(LAST, [[0, 1], [1.3, 'play']], 5), [run(1, 2), run(0, 3)].join(' '));
// whole scenes: the frame round a row (A to the left of track 1), then SHIFT + F1-F6: copy, cut, paste, clear, new, clone
const WHOLE = c => { knob(A, -1)(c); }, tool = k => c => { c.ev(3, 6, 1, 0); c.btn(k); c.ev(3, 6, 0, 0); }, COPY = tool(0), CUT = tool(1), PASTE = tool(2), CLEAR = tool(3), NEW = tool(4), CLONE = tool(5), UNDO = tool(16);
const before = (...a) => [...a.map(x => [0, x]), [0, 'play']], to = n => knob(B, n);
const LOOP3 = [[1, 1], [2, 1], [0, 1]];
await check('copy a scene into an empty one', listen(STAY.slice(0, 3), [...before(WHOLE, to(1), COPY, to(3), PASTE), [0.1, 4]], 3), '0* 1* 1');
await check('paste over a scene', listen(LOOP3, before(WHOLE, COPY, to(1), PASTE), 4), '0* 0* 2* 0*');
await check('a scene cut: the song passes it by', listen(LOOP3, before(WHOLE, to(1), CUT), 4), '0* 2* 0* 2*');
await check('cut, then pasted where it was', listen(LOOP3, before(WHOLE, to(1), CUT, PASTE), 4), '0* 1* 2* 0*');
await check('a scene cleared and taken back', listen(LOOP3, before(WHOLE, to(1), CLEAR, UNDO), 4), '0* 1* 2* 0*');
await check('a new scene is passed by while it is empty', listen(LOOP3, before(WHOLE, NEW), 4), '0* 1* 2* 0*');
await check('a new scene, filled: the song goes through it', listen(LOOP3, before(WHOLE, to(2), COPY, to(-2), NEW, PASTE), 5), '0* 2* 1* 2* 0*');
await check('a scene moved: cut, new, paste', listen(LOOP3, before(WHOLE, CUT, to(2), NEW, PASTE), 4), '1* 2* 0* 1*');
await check('a scene cloned', listen(LOOP3, before(WHOLE, to(1), CLONE), 5), '0* 1* 1* 2* 0*');
await check('a clone taken back', listen(LOOP3, before(WHOLE, to(1), CLONE, UNDO), 4), '0* 1* 2* 0*');
await check('a new scene while it plays: what plays goes on', listen([[1, 1], [2, 4], [0, 1]], [[0, 'play'], [0.1, WHOLE], [2.2, NEW]], 7), '0* 1* 1 1 1 2* 0*');
await check('a clone while it plays, taken back while it plays', listen([[1, 1], [2, 4], [0, 1]], [[0, 'play'], [0.1, WHOLE], [2.2, CLONE], [3.2, UNDO]], 7), '0* 1* 1 1 1 2* 0*');
await check('all eight used: nothing happens', listen([1, 2, 3, 4, 5, 6, 7, 0].map(n => [n, 1]), before(WHOLE, to(1), NEW, CLONE), 7), '0* 1* 2* 3* 4* 5* 6*');
await check('the silence a song ends in stays', listen([[1, 1], [2, 1], [-1, 0]], before(WHOLE, to(2), CLEAR, to(-2), NEW), 4), '0* 1* - -');
await check('the frame round a scene: B pressed plays it', listen(STAY, [[0, 'play'], [1.1, WHOLE], [1.2, to(3)], [1.3, push(CLIP_GO)]], 4), '0* 0 3* 3');
await check('an empty scene tapped stays empty', listen([[-1, 0], [-1, 0]], [[0, WHOLE], [0, CLEAR], [0, 0]], 2), '- -');
await check('PLAY on an empty scene: the first that has something', listen([[-1, 0], [-1, 0]], before(WHOLE, CLEAR), 2), '1* 1');
await check('a clip cut and pasted on another scene', listen(LOOP3, before(CUT, to(1), PASTE), 4), '0*+1* 2* 0*+1* 2*');
// an empty clip in a scene that plays: its first steps, or REC and the keys, are heard at once and in step
const page = k => c => c.btn(10 + k), pad = n => c => { c.ev(1, n, 1, .8); c.ev(1, n, 0, 0); }, hitKey = c => { c.ev(2, 2, 1, 1); c.ev(2, 2, 0, 0); };
const none = before(WHOLE, CLEAR).slice(0, 2);
await check('steps written while an empty song plays', listen([[-1, 0]], [...none, [0, 'play'], [1.3, page(5)], [1.4, pad(0)]], 4), '- - 0 0');
await check('steps written on a silent track of the scene', listen([[-1, 0]], [[0, 'play'], [1.3, knob(A, 2)], [1.35, page(5)], [1.4, pad(0)]], 4), '0* 0 0+2 0+2');
await check('a track stopped by hand: new steps elsewhere do not start it', listen([[-1, 0]], [[0, 'play'], [0.3, push(TRACK_ON)], [1.3, page(5)], [1.4, pad(0)], [1.5, pad(4)]], 4), '0* - - -');
await check('REC into an empty song', listen([[-1, 0]], [...none, [0, c => c.btn(21)], [1.01, hitKey], [1.5, c => c.btn(21)]], 4), '- - 0 0');
await check('REC on a silent track of the scene', listen([[-1, 0]], [[0, 'play'], [1.2, knob(A, 2)], [1.4, c => c.btn(21)], [2.01, hitKey], [2.5, c => c.btn(21)]], 5), '0* 0 0 0+2 0+2');
await check('REC into an empty clip of a track that plays another', listen([[-1, 0]], [[0, 'play'], [1.2, to(1)], [1.4, c => c.btn(21)], [2.01, hitKey], [2.5, c => c.btn(21)]], 5), '0* 0 - 0 0');
console.log(bad ? `${bad} failed` : 'all passed'); process.exit(bad ? 1 : 0);
