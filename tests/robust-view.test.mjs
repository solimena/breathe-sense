import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { RobustHistory, chartModel, conditionedText, defaultVisibility, flags, inspectAt, labInfo, labRecord, latestText, legendText, record, robustSpecs, summaryText } from '../web/robust-view.mjs';

const rec = (seq, t, original, extra = {}) => ({ seq, t, original, mean: original, median: original, hampel: original, reference: original, mad: 0, flags: 0, count: 5, coverage: 1, ...extra });

test('history appends by sequence, never overwrites and restarts cleanly', () => {
  const h = new RobustHistory(5);
  h.add('rr', [rec(1, 1000, 12), rec(2, 2000, 12)]);
  h.add('rr', [rec(2, 2000, 99), rec(3, 3000, 12)]);   // a repeated sequence is not appended again, nor does it replace the original
  assert.deepEqual(h.rr.map(r => r.seq), [1, 2, 3]);
  assert.equal(h.rr[1].original, 12);
  h.add('rr', [rec(1, 100, 13)]);   // device restart: sequence went backwards
  assert.deepEqual(h.rr.map(r => r.seq), [1]);
  for (let i = 2; i < 12; ++i) h.add('rr', [rec(i, i * 1000, 12)]);
  assert.equal(h.rr.length, 5);
});

test('diag records keep originals and the selected series follows the algorithm', () => {
  const h = new RobustHistory();
  h.ingestDiag({ rr: { records: [[1, 1000, 12, 12.5, 12.2, 12.1, 12.1, .2, 0, 5, 1], [2, 2000, 30, 14, 12.2, 12.1, 12.1, .2, 1, 5, 1]] }, hr: { records: [] } });
  const m = chartModel(h.rr, { algorithm: 'hampel', threshold: 4.5, epsilon: .5 }, { ...defaultVisibility, mean: true });
  assert.deepEqual(m.original.map(p => p[1]), [12, 30]);   // the artifact is still drawn as an original
  assert.deepEqual(m.selected.map(p => p[1]), [12.1, 12.1]);   // and the conditioned line is not pulled toward it
  assert.deepEqual(m.mean.map(p => p[1]), [12.5, 14]);
  assert.equal(m.markers.length, 1);
  assert.equal(m.markers[0].kind, 'suspicious');
  assert.equal(chartModel(h.rr, { algorithm: 'rolling_median' }).selected[0][1], 12.2);
  // band uses the same floor as the C++ score: reference ± threshold × max(MAD, epsilon)
  assert.equal(m.band[0].high - m.band[0].low, 2 * 4.5 * .5);
});

test('missing values are gaps, out-of-domain originals are kept as markers and not windowed', () => {
  const rows = [rec(1, 1000, 12), rec(2, 2000, 0, { flags: flags.outOfDomain, mean: null, median: null, hampel: null, reference: null, mad: null }), rec(3, 3000, 12.2)];
  const m = chartModel(rows, { algorithm: 'hampel' });
  assert.equal(m.selected.length, 2);
  assert.equal(m.original.length, 3);
  assert.equal(m.markers[0].kind, 'out_of_domain');
  assert.equal(m.band.length, 2);
  assert.ok(!m.selected.some(p => p[1] === 0));
});

test('visible summary names the algorithm, window, count, coverage and status', () => {
  const text = summaryText({ algorithm: 'hampel', window_ms: 20000, count: 17, observations: 20, coverage: .91, suspicious_total: 2, status: 'insufficient_coverage' });
  for (const part of ['Hampel', 'window 20 s', '17 accepted / 20 observed', 'coverage 91 %', 'insufficient coverage']) assert.ok(text.includes(part), part);
  assert.ok(legendText({ algorithm: 'hampel', reference: 12, mad: .3, threshold: 4.5 }, 'RR').includes('not a target'));
  assert.equal(conditionedText({ status: 'warming_up', selected: null }), 'warming up');
  assert.equal(conditionedText({ status: 'bypassed' }), 'bypassed');
  assert.equal(conditionedText({ status: 'ok', selected: 12.34 }), '12.3');
});

test('lab blocks decode to the same record shape as the device', () => {
  const v = new Array(47).fill(NaN);
  Object.assign(v, [7, 7000, 12.4, 12.5, 12.3, 12.2, 12.2, 12.1, .4, 9, .8, 2, 1, 7, 1, 0]);
  const r = labRecord(v, 0);
  assert.deepEqual(r, record([7, 7000, 12.4, 12.5, 12.3, 12.2, 12.1, .4, 1, 9, .8]));
  v[40] = 0; v[41] = 20000; v[42] = 2; v[43] = NaN; v[44] = NaN; v[45] = 4.5; v[46] = 1000;
  const info = labInfo(v, 'rr');
  assert.equal(info.status, 'ok');
  assert.equal(info.algorithm, 'hampel');
  assert.equal(info.baseline, null);
  assert.equal(labInfo({ ...v, 40: 1 }, 'rr').status, 'bypassed');
});

test('backward compatibility guards: control, LED and the 40-column row do not depend on the robust pipeline', () => {
  for (const file of ['core/breathe.cpp', 'core/breathe.hpp', 'core/led.hpp', 'core/led.cpp', 'core/standalone.hpp']) {
    let source = '';
    try { source = readFileSync(new URL('../' + file, import.meta.url), 'utf8'); } catch { continue; }
    assert.ok(!/robust/i.test(source), `${file} must not reference the robust pipeline`);
  }
  const main = readFileSync(new URL('../firmware/main.cpp', import.meta.url), 'utf8');
  const uses = main.split('\n').filter(line => /robustScalars|robustBypass/.test(line));
  assert.ok(uses.length > 0);
  assert.ok(!uses.some(line => /\bin\.|current\.\w+ =/.test(line) && !/diag\./.test(line)), 'robust results only reach LiveDiag, never Input or the row');
  const web = readFileSync(new URL('../firmware/web.cpp', import.meta.url), 'utf8');
  assert.match(web, /observational_only\\":true/);
  assert.match(web, /\/api\/v1\/robust/);
  assert.match(web, /robust off/);
  assert.match(web, /\/robust-view\.mjs/);
});

test('stack regression guards (P0 at 9180cc0): large robust data stays off small task stacks', async () => {
  const read = file => readFileSync(new URL('../' + file, import.meta.url), 'utf8');
  const device = read('firmware/device.hpp'), main = read('firmware/main.cpp'), web = read('firmware/web.cpp'), core = read('core/robust.hpp');
  const liveDiag = device.slice(device.indexOf('struct LiveDiag {'), device.indexOf('// Robust RR/HR results'));
  assert.ok(!/robust/i.test(liveDiag), 'LiveDiag is copied by value on 3-6 kB stacks and must not carry the robust block');
  assert.match(device, /static_assert\(sizeof\(LiveDiag\) <= 1024/);
  assert.match(device, /static_assert\(sizeof\(bs::robust::Scalars\) <= 8192/);
  assert.match(main, /RobustLive robustPublished;/);   // static storage, published under a mutex that the control task never waits on
  assert.match(main, /xSemaphoreTake\(robustMutex, 0\)/);
  assert.match(web, /static RobustLive robust;/);
  assert.ok(!/\*this = Pipeline\(/.test(core), 'reset must not build a ~3 kB Pipeline temporary');
  assert.ok(!/RobustLive \w+;/.test(main.slice(main.indexOf('void controlTask'), main.indexOf('void controlTask') + 20000).replace(/static RobustLive/g, '')), 'no RobustLive on the control stack');
  // diagnostics: stack high-water marks and minimum free heap are reported for every task that exists
  assert.match(main, /uxTaskGetStackHighWaterMark/);
  for (const task of ['control', 'led', 'lux', 'hrs', 'usb', 'web']) assert.match(main, new RegExp(`\\{"${task}",`));
  assert.match(web, /\\"memory\\":" \+ memoryJson\(\)/);
  assert.match(web, /"memory"\)\) Serial\.println\(memoryJson/);
  // task stack allocations are unchanged (no blanket increase)
  for (const [name, size] of [['led', 4096], ['control', 6144], ['lux', 3072], ['hrs', 6144], ['usb', 3072], ['web', 12288]])
    assert.match(main, new RegExp(`"${name}", ${size},`));
  const { stackLines } = await import('../web/device-view.mjs');
  assert.deepEqual(stackLines({ stacks: [{ task: 'control', size: 6144, min_free: 300 }, { task: 'web', size: 12288, min_free: 4000 }] }),
    [['Stack free at deepest point · control', '300 B of 6144 B — LOW'], ['Stack free at deepest point · web', '4000 B of 12288 B']]);
  assert.deepEqual(stackLines(undefined), []);
});

// ACQ-01 chart behaviour: numeric read-out, exact inspection, labelled reference, shared axis, effective window, per-chart controls.
test('latest values, exact inspection and the labelled reference', () => {
  const rows = [10, 11, 12, 13].map((i, k) => ({ seq: k + 1, t: 1000 * i, original: 12 + k * .1, mean: 12, median: 12, hampel: 12 + k * .05, reference: 12.1, mad: .2, flags: 0, count: 8, coverage: 1 }));
  const vis = { ...defaultVisibility, mean: false };
  const m = chartModel(rows, { algorithm: 'hampel', reference: 12.1, threshold: 4.5, epsilon: .5 }, vis, { windowMs: 120000 });
  assert.equal(m.reference, 12.1);
  assert.deepEqual(m.latest.original, [13000, 12.3]);
  assert.ok(Math.abs(m.latest.selected[1] - 12.15) < 1e-9);
  const text = latestText(m, ' /min');
  assert.match(text, /Vendor original: 12\.3 \/min/);
  assert.match(text, /Conditioned \(selected\): 12\.2 \/min/);
  assert.match(text, /Rolling observed reference: 12\.1 \/min/);
  const at = inspectAt(m, 11100);
  assert.equal(at.t, 11000);   // nearest recorded point, exact, never interpolated
  assert.equal(at.rows.find(r => r.name === 'original').v, 12.1);
  assert.equal(at.ageS, 2);
});

test('RR and HR share one temporal axis; the cardiac chart has no respiratory guide control', () => {
  const h = new RobustHistory();
  h.add('rr', [{ seq: 1, t: 100000, original: 12, flags: 0 }]);
  h.add('hr', [{ seq: 1, t: 130000, original: 70, flags: 0 }]);
  assert.equal(h.newest(), 130000);
  const a = chartModel(h.rr, {}, defaultVisibility, { end: h.newest(), windowMs: 120000 }), b = chartModel(h.hr, {}, defaultVisibility, { end: h.newest(), windowMs: 120000 });
  assert.deepEqual(a.axis, b.axis);
  assert.ok(robustSpecs.rr.controls.includes('guide') && !robustSpecs.hr.controls.includes('guide'));
});

test('summary states nominal and effective window and marks a partial window', () => {
  const part = summaryText({ algorithm: 'hampel', window_ms: 20000, span_ms: 8000, partial: true, bin_ms: 1000, observation_hz: 16, count: 8, observations: 130, coverage: .4, status: 'ok' });
  for (const s of ['window 20 s nominal', '8 s effective (partial window)', '8 accepted (1 s bins) / 130 observed', 'vendor 16 Hz']) assert.ok(part.includes(s), s);
  const full = summaryText({ algorithm: 'hampel', window_ms: 20000, span_ms: 19000, partial: false, bin_ms: 1000, count: 20, observations: 20, coverage: .95, status: 'ok' });
  assert.ok(full.includes('19 s effective') && !full.includes('partial'));
  assert.match(legendText({ algorithm: 'hampel', reference: 12, mad: .3 }, 'RR'), /not a physiological minimum or maximum/);
});
