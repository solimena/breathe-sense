import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { RobustHistory, chartModel, conditionedText, defaultVisibility, flags, labInfo, labRecord, legendText, record, summaryText } from '../web/robust-view.mjs';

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
  const v = new Array(38).fill(NaN);
  Object.assign(v, [7, 7000, 12.4, 12.5, 12.3, 12.2, 12.2, 12.1, .4, 9, .8, 2, 1, 7, 1, 0]);
  const r = labRecord(v, 0);
  assert.deepEqual(r, record([7, 7000, 12.4, 12.5, 12.3, 12.2, 12.1, .4, 1, 9, .8]));
  v[32] = 0; v[33] = 20000; v[34] = 2; v[35] = NaN; v[36] = NaN; v[37] = 4.5;
  const info = labInfo(v, 'rr');
  assert.equal(info.status, 'ok');
  assert.equal(info.algorithm, 'hampel');
  assert.equal(info.baseline, null);
  assert.equal(labInfo({ ...v, 32: 1 }, 'rr').status, 'bypassed');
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
