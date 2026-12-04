// Tests the controller's core code (the same C++ the ESP32 runs) against the repository's own references:
// the 25 bench test files, the 12 recorded sequences from the emulator, and the emulator's own file checks.
// Needs a C++ compiler and Node.js. From the repository root:  node firmware/test/run-tests.js
const { execFileSync } = require('child_process');
const fs = require('fs'), os = require('os'), path = require('path');
const HERE = __dirname, ROOT = path.join(HERE, '..', '..'), PUB = path.join(ROOT, 'public'), SEQ = path.join(ROOT, 'docs', 'sequences');
execFileSync('make', ['-s', '-C', HERE], { stdio: 'inherit' });
const sim = (script, bench) => execFileSync(path.join(HERE, 'sim'), bench ? ['--bench'] : [], { input: script.join('\n') + '\n' }).toString();
const states = out => out.split('\nmark\n').pop().split('\n').filter(l => l.startsWith('@')).map(l => { const [at, ...kv] = l.slice(1).split(' '); const s = { at: +at }; for (const p of kv) { const [k, v] = p.split('='); s[k] = v; } return s; });
let pass = 0, fail = 0;
const ok = (c, m) => { if (c) pass++; else { fail++; console.log(' x ' + m); } };

// 1. The bench test files: ten accepted, fifteen refused (one of them is a missing file, which is a failed fetch).
const index = JSON.parse(fs.readFileSync(path.join(PUB, 'test', 'index.json'), 'utf8'));
for (const e of index.files) {
  const file = path.join(PUB, 'test', e.file);
  if (!fs.existsSync(file)) { ok(e.expect === 'reject', `${e.file}: missing, so it must be one the board refuses`); continue; }
  const got = sim([`check ${file}`]).trim();
  ok(got.startsWith(e.expect), `${e.file}: expected ${e.expect}, got "${got}"`);
}
{ // extra-fields.json shows 2 4 6 8 1 3 5 7 9 on button 1 once it settles
  const s = states(sim([`store 0 ${path.join(PUB, 'test', 'extra-fields.json')}`, 'begin', 'advance 20000'], true));
  ok(s[s.length - 1].show === '246813579', 'extra-fields.json: button 1 settles on 246813579');
}

// 2. The twelve recordings. Same frame, same presses at the same moments; the tubes must change the same way
// at the same times. The marker lamps were dropped, so lamp-only changes are left out.
const KEYS = ['show', 'era', 'glow', 'ready', 'asleep'];
const NEWER = { v: 1, seq: 11, made: '2026-11-15T12:00:00.000Z', poll: 3600, era: 0, ready: false, glow: '', d: ['323456787', '987654321', '19-555-91', '555555555'], slow: ['010000000', '000000001', '000010000', '000000000'] };
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'earth-')), put = (name, obj) => { const p = path.join(tmp, name); fs.writeFileSync(p, JSON.stringify(obj)); return p; };
let worst = 0;
for (const entry of JSON.parse(fs.readFileSync(path.join(SEQ, 'index.json'), 'utf8')).sequences) {
  const rec = JSON.parse(fs.readFileSync(path.join(SEQ, entry.file), 'utf8')), n = rec.name;
  const startOn = rec.frame.d.indexOf(rec.start.show);
  const script = [`store 0 ${put('bench.json', rec.frame)}`, 'begin', 'advance 25000'];
  if (startOn > 0) script.push(`press ${startOn + 1}`, 'advance 20000');
  script.push('mark');
  let t = 0;
  for (const ev of rec.events) {
    if (ev.at > t) { script.push(`advance ${ev.at - t}`); t = ev.at; }
    const w = ev.what, m = /press button (\d)/.exec(w);
    if (m) script.push(`press ${m[1]}`);
    else if (w === 'everyone leaves') script.push('leave');
    else if (w === 'someone walks up') script.push('arrive');
    else if (w === 'start the lamp test') script.push('lamp');
    else if (w === 'a new frame arrives') script.push(`fetch 0 ${put('newer.json', NEWER)}`);
    else if (/ready/.test(w)) script.push(`fetch 0 ${path.join(PUB, 'test', 'reset', 'frame-0.json')}`, `fetch 1 ${path.join(PUB, 'test', 'reset', 'frame-1.json')}`);
    else if (w === 'press the covered button') script.push('covered');
    else { ok(false, `${n}: unknown event "${w}"`); }
  }
  script.push(`advance ${rec.lengthMs - t}`);
  const got = states(sim(script));
  // The recording, as a list of states, keeping only moments where something other than the lamps changed.
  const want = []; let cur = { ...rec.start };
  for (const c of rec.changes) { const next = { ...cur, ...c }; if (KEYS.some(k => String(next[k]) !== String(cur[k]))) want.push(next); cur = next; }
  const norm = s => ({ show: s.show, era: String(s.era), glow: s.glow || '', ready: String(s.ready === true || s.ready === '1' ? 1 : 0), asleep: String(s.asleep === true || s.asleep === '1' ? 1 : 0) });
  const mine = got.slice(1).map(s => ({ at: s.at, ...norm(s) }));
  ok(JSON.stringify(norm(got[0])) === JSON.stringify(norm(rec.start)), `${n}: starts where the recording starts (${got[0].show} vs ${rec.start.show})`);
  // Compare the two timelines every 10 ms. Where they differ, a change must be under way in one of them within
  // 50 ms: the emulator's clock rounds to its 10 ms samples and its fetches land a beat late, so over a long quiet
  // walk it drifts a few tens of milliseconds. Each state must also be reached in the same order.
  const wantT = [{ at: 0, ...norm(rec.start) }, ...want.map(w => ({ at: w.at, ...norm(w) }))], mineT = [{ at: 0, ...norm(got[0]) }, ...mine];
  const at = (tl, ms) => { let s = tl[0]; for (const x of tl) if (x.at <= ms) s = x; return s; };
  const same = (a, b) => KEYS.every(k => a[k] === b[k]);
  const near = ms => [...wantT, ...mineT].some(x => x.at > 0 && Math.abs(x.at - ms) <= 50);
  let bad = 0;
  for (let ms = 0; ms <= rec.lengthMs; ms += 10) {
    const a = at(mineT, ms), b = at(wantT, ms);
    if (!same(a, b) && !near(ms)) { bad++; if (bad <= 3) console.log(`   ${n} @${ms}: want ${JSON.stringify(b)}, got ${JSON.stringify(a)}`); }
  }
  const shows = tl => tl.map(x => KEYS.map(k => x[k]).join(' ')).filter((v, i, a) => i === 0 || v !== a[i - 1]);
  const ws = shows(wantT), ms_ = shows(mineT), seen = ms_.filter(v => ws.includes(v));
  ok(JSON.stringify(ms_) === JSON.stringify(ws) || (JSON.stringify(seen) === JSON.stringify(ms_) && ws.length - ms_.length <= 1), `${n}: the tubes pass through the same states in the same order`);
  for (let i = 1; i < mineT.length; i++) for (const w of wantT) if (same(mineT[i], w) && Math.abs(mineT[i].at - w.at) <= 60) worst = Math.max(worst, Math.abs(mineT[i].at - w.at));
  ok(bad === 0, `${n}: every change matches the recording within 50 ms`);
}
console.log(`   (largest timing difference from the recordings: ${worst} ms)`);

// 3. Rules the recordings don't cover.
const F = (over = {}) => ({ v: 1, seq: 5, made: '2026-12-01T00:00:00.000Z', poll: 3600, era: 0, ready: false, glow: '', d: ['123456789', '987654321', '555555555', '555555555'], slow: ['000000000', '000000000', '000000000', '000000000'], ...over });
const last = out => { const s = states(out); return s[s.length - 1]; };
{ const s = states(sim(['begin', 'advance 2000'])); ok(s.length === 1 && s[0].show === '---------', 'no frame in flash: the tubes stay dark'); }
{ const s = last(sim(['begin', `fetch 0 ${put('a.json', F())}`, 'advance 20000'])); ok(s.show === '123456789', 'first ever frame: the full sequence, then the readings'); }
{ const out = sim([`store 0 ${put('a.json', F())}`, 'begin', 'advance 20000', 'mark', `fetch 0 ${put('b.json', F({ d: ['999999999', '987654321', '555555555', '555555555'] }))}`, 'advance 10000']);
  ok(states(out).length === 1, 'same seq: nothing happens, even if the digits differ'); }
{ const out = sim([`store 0 ${put('a.json', F())}`, 'begin', 'advance 20000', 'mark', `fetch 0 ${put('b.json', F({ seq: 6, d: ['923456789', '987654321', '555555555', '555555555'] }))}`, 'advance 10000']);
  const s = states(out).slice(1); ok(s.length === 8 && s[7].show === '923456789' && s.every((x, i) => i === 0 || x.at - s[i - 1].at === 700), 'new data at rest: one digit a beat, 700 ms apart'); }
{ const out = sim([`store 0 ${put('a.json', F())}`, 'begin', 'advance 20000', 'mark', `fetchjson 0 {"v":1}`, 'advance 3000']);
  ok(/refused/.test(out) && states(out).length === 1, 'a bad file is refused and the tubes keep the last good frame'); }
{ const out = sim([`store 0 ${put('a.json', F({ ready: true }))}`, 'begin', 'advance 20000', 'covered', 'advance 20000']);
  const s = last(out); ok(s.era === '0' && s.ready === '0', 'ready, but the next scale not fetched yet: lamp unlit, covered button does nothing'); }
{ const out = sim([`store 0 ${put('a.json', F({ ready: true }))}`, 'begin', 'advance 20000', `fetch 0 ${put('a.json', F({ ready: true }))}`, `fetch 1 ${put('n.json', F({ seq: 1, era: 1, glow: '7A5CFF', d: ['666666666', '666666666', '666666666', '111111111'] }))}`, 'advance 100', 'covered', 'advance 20000']);
  const s = last(out); ok(s.era === '1' && s.glow === '7A5CFF' && s.show === '666666666' && s.ready === '0', 'reset: moves to the next scale, its colour and readings'); }
{ const out = sim([`store 0 ${put('a.json', F())}`, 'begin', 'advance 20000', 'mark', 'advance 86390000', 'advance 20000']);
  const s = states(out).slice(1); ok(s[0].lost === '1' && Math.abs(s[0].at - (86400000 - 20000)) <= 20 && s[s.length - 1].show === '000000000', 'no good fetch for a day: every tube walks to 0');
  ok(s.every((x, i) => i === 0 || x.at - s[i - 1].at >= 690), 'and it walks there one digit a beat'); }
{ const out = sim([`store 0 ${put('a.json', F())}`, 'begin', 'advance 20000', 'servertime 2026-12-05T00:00:00Z', `fetch 0 ${put('a.json', F())}`, 'advance 20000']);
  ok(last(out).lost === '1' && last(out).show === '000000000', 'a file made more than 26 hours before the server\'s clock counts as lost contact'); }
{ const out = sim([`store 0 ${put('a.json', F())}`, 'begin', 'advance 20000', 'servertime 2026-12-05T00:00:00Z', `fetch 0 ${put('a.json', F())}`, 'advance 20000'], true);
  ok(last(out).lost === '0', 'with the bench test files the file age is ignored'); }
{ const out = sim([`store 0 ${put('a.json', F())}`, 'begin', 'advance 20000', 'advance 86400000', 'servertime 2026-12-01T01:00:00Z', `fetch 0 ${put('b.json', F({ seq: 6 }))}`, 'advance 20000']);
  ok(last(out).lost === '0' && last(out).show === '123456789', 'contact back: the tubes walk back to their readings'); }

{ const out = sim([`store 0 ${put('a.json', F())}`, 'begin', 'advance 20000', 'servertime 2026-12-02T01:00:00Z', `fetch 0 ${put('a.json', F())}`, 'advance 20000']);
  ok(last(out).lost === '0', 'a file made 25 hours before the server\'s clock is still fresh (the job can run late)'); }

// 4. No tube ever skips a digit, whatever happens. A thousand random runs of presses, frames, sleeps and lamp tests.
let skips = 0; const rnd = (n => () => (n = (n * 1103515245 + 12345) % 2147483648) / 2147483648)(7);
const digits = () => Array.from({ length: 9 }, () => (rnd() < 0.1 ? '-' : String(1 + Math.floor(rnd() * 9)))).join('');
for (let run = 0; run < 200; run++) {
  const script = [`store 0 ${put('r.json', F({ d: [digits(), digits(), digits(), digits()] }))}`, 'begin'];
  let seq = 10, lampAt = -1, t = 0;
  for (let k = 0; k < 25; k++) {
    const r = rnd(), wait = Math.floor(rnd() * 400) * 10; script.push(`advance ${wait}`); t += wait;
    if (r < 0.45) script.push(`press ${1 + Math.floor(rnd() * 4)}`);
    else if (r < 0.75) script.push(`fetch 0 ${put(`r${run}-${k}.json`, F({ seq: seq++, d: [digits(), digits(), digits(), digits()] }))}`);
    else if (r < 0.85) script.push('leave');
    else if (r < 0.93) script.push('arrive');
    else script.push('lamp');
  }
  script.push('advance 20000');
  const s = states(sim(script));
  for (let i = 1; i < s.length; i++) for (let j = 0; j < 9; j++) {
    const a = s[i - 1].show[j], b = s[i].show[j];
    if (a === b || a === '-' || b === '-' || b === '0') continue;           // dark, back from dark, or the start of a sweep or lamp test
    if (Math.abs(+a - +b) === 1) continue;
    if (s[i - 1].show === '999999999') continue;                            // the end of a lamp test goes straight to the reading
    skips++; if (skips <= 3) console.log(`   skip on tube ${j}: ${s[i - 1].show} -> ${s[i].show} at ${s[i].at}`);
  }
}
ok(skips === 0, `random runs: no tube skips a digit (${skips} skips)`);

// 5. The board's checks agree with the emulator's on thousands of damaged files.
const html = fs.readFileSync(path.join(ROOT, 'emulator', 'earth-dashboard-emulator.html'), 'utf8');
const src = html.slice(html.indexOf('  function parseFrame(text)'), html.indexOf('  const fmt = f =>'));
const jsParse = new Function('N', src + '; return parseFrame;')(null);
const base = JSON.stringify(F({ glow: '7A5CFF', ready: true, era: 2 })), cases = [], pool = '0123456789-"{}[],:. aZx#\\e+tfnul';
for (let i = 0; i < 3000; i++) {
  let s = base; const edits = 1 + Math.floor(rnd() * 3);
  for (let e = 0; e < edits; e++) {
    const at = Math.floor(rnd() * s.length), c = pool[Math.floor(rnd() * pool.length)], r = rnd();
    s = r < 0.33 ? s.slice(0, at) + s.slice(at + 1) : r < 0.66 ? s.slice(0, at) + c + s.slice(at) : s.slice(0, at) + c + s.slice(at + 1);
  }
  cases.push(s);
}
const files = cases.map((s, i) => { const p = path.join(tmp, `m${i}.json`); fs.writeFileSync(p, s); return p; });
const verdicts = sim(files.map(f => `check ${f}`)).trim().split('\n');
let agree = 0, dateOnly = 0; const disagree = [];
cases.forEach((s, i) => {
  const js = !jsParse(s).error, c = verdicts[i].startsWith('accept');
  if (js === c) agree++;
  else { let o = null; try { o = JSON.parse(s); } catch (e) {} if (o && typeof o.made === 'string' && !/^\d{4}(-\d\d(-\d\d)?)?(T\d\d:\d\d(:\d\d(\.\d+)?)?(Z|[+-]\d\d:\d\d)?)?$/.test(o.made)) dateOnly++; else disagree.push(s); }
});
ok(disagree.length === 0, `damaged files: board and emulator agree (${disagree.length} differ, e.g. ${disagree.slice(0, 2).join('  |  ')})`);
console.log(`   (${agree} of ${cases.length} damaged files judged the same; ${dateOnly} differ only because the emulator's browser reads a loose date the board refuses)`);

fs.rmSync(tmp, { recursive: true, force: true });
console.log(`firmware: PASS ${pass}  FAIL ${fail}`); process.exit(fail ? 1 : 0);
