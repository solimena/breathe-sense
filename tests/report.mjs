import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { csv, readSession, samples, summarize, validate } from '../web/report.mjs';

const golden = JSON.parse(readFileSync(new URL('../fixtures/report-golden.json', import.meta.url)));
const row = (t, mode, stage, measured, hr, cycle, locked = false) => {
  const v = Array(27).fill(null);
  Object.assign(v, { 0: t, 1: mode, 2: 0, 3: stage === 1 ? 12 : null,
    6: measured, 8: 74, 9: hr, 12: locked ? .25 : null, 17: +locked,
    18: +(t < 3000), 19: stage, 20: locked ? 2 : 0, 21: hr === null ? 4 : 2,
    23: cycle, 24: mode });
  return v;
};
const rows = [];
for (let t = 0; t <= 3000; t += 100) {
  const stage = Math.min(2, Math.floor(t / 1000));
  const gap = t >= 1300 && t < 1600;
  rows.push(row(t, [1, 5, 8][stage], stage, gap ? null : [14, 13, 12][stage],
    t < 2000 ? 75 : null, t % 200 === 0 && !gap ? 4 : null, stage === 1 && !gap));
}
const session = { schema_version: 1, session_id: 'synthetic-golden', simulated: true,
  consent_recording: true, start_monotonic_ms: 0, end_ms: 3000, termination_reason: 10,
  profile: { duration: 3000, baseline: 1000, post: 1000, target: 12, dwell: 30000 }, rows };
const outcome = summarize(validate(session, true));
const actual = {
  before: outcome.stages[0].respiration.median,
  during: outcome.stages[1].respiration.median,
  after: outcome.stages[2].respiration.median,
  duringCoverage: outcome.stages[1].respiration.coverage,
  rrDelta: outcome.changes.respiration.delta,
  hrDelta: outcome.changes.ble_hr.delta,
  mae: outcome.synchronization_mae,
  phase: outcome.phase_lock,
  regularity: outcome.regularity_cv,
  retention: outcome.autonomous_retention,
  censored: outcome.target_censored,
  hrv: outcome.hrv
};
assert.deepEqual(actual, golden);
assert.ok(csv(session).includes('rr_bpm,breaths/min,,Missing,missing'));
assert.ok(samples(session).some(s => s.metric === 'hr_bpm' && s.quality === 'Stale' && s.value === null));
assert.throws(() => validate({ ...session, simulated: false }, true));
assert.throws(() => validate({ ...session, rows: [[1, 2]] }));
assert.equal(readSession([JSON.stringify({ ...session, rows: undefined, end_ms: undefined }),
  JSON.stringify(rows[0]), '{"partial":'].join('\n')).termination_reason, 'interrupted');
assert.ok(!JSON.stringify(outcome).toLowerCase().includes('anxiety'));
console.log('S18 golden report, CSV/JSON, invalid imports and interrupted capture PASS');
