import assert from 'node:assert/strict';
import test from 'node:test';
import { acquisitionLines, blockerLabels, bounds, chartSpecs, cycleLines, drawChart, drawLedCurve, guidanceText, hexOk, intervalText, mainChartIds, plot, secondaryChartIds, segments, timingLines } from '../web/device-view.mjs';

// A recording canvas: every drawing call is kept so the plotted geometry can be asserted.
function canvas() {
  const calls = [];
  const context = new Proxy({}, {
    get: (_, name) => (...args) => { calls.push({ name, args }); },
    set: (_, name, value) => { calls.push({ name: 'set:' + name, args: [value] }); return true; }
  });
  return { calls, width: 0, height: 0, dataset: {}, getContext: () => context, setAttribute() {} };
}
const strokeColor = calls => { let c; const out = []; for (const call of calls) { if (call.name === 'set:strokeStyle') c = call.args[0]; if (call.name === 'stroke') out.push(c); } return out; };
const points = calls => calls.filter(c => c.name === 'moveTo' || c.name === 'lineTo').map(c => c.args);
// Real device row format (40 columns, as emitted by firmware/web.cpp). Missing values are null.
function deviceRow(t, over = {}) {
  const row = Array(40).fill(null);
  Object.assign(row, { 0: t, 1: 4, 2: 0, 3: 12, 4: (t / 1000 * 1.2) % 6.28, 6: 12 + Math.sin(t / 3000), 8: 70 + Math.cos(t / 4000),
    10: Math.sin(t / 800), 11: Math.sin(t / 800 + .2), 38: 11.5 + Math.sin(t / 2500) }, over);
  return row;
}
const rows = n => Array.from({ length: n }, (_, i) => deviceRow(1000 + i * 600));
const diagRows = n => Array.from({ length: n }, (_, i) => [1000 + i * 600, (i * .7) % 6.28]);

test('bounds extract finite y values from [time, value] points', () => {
  const lines = [[[[0, 5], [1, 7]], [[2, 6]]], [[[0, 9]]]];
  assert.deepEqual(bounds(lines), { low: 5, high: 9 });
  assert.equal(bounds([[[[0, NaN]]]]), null);
  assert.equal(bounds([]), null);
});

test('a constant series is padded and centred, never on an edge', () => {
  const { low, high } = bounds([[[[0, 70], [1, 70]]]]);
  assert.ok(Number.isFinite(low) && Number.isFinite(high) && low < 70 && high > 70);
  const c = canvas();
  const r = drawChart(c, [[0, 70], [1000, 70], [2000, 70]].map(([t, v]) => deviceRow(t, { 8: v })), chartSpecs[1]);
  const ys = points(c.calls).map(p => p[1]);
  assert.ok(ys.length >= 3 && ys.every(y => Number.isFinite(y) && Math.abs(y - (plot.top + plot.bottom) / 2) < 8));
  assert.ok(Number.isFinite(r.low) && Number.isFinite(r.high));
});

test('multiple series share finite bounds and plot inside the chart area', () => {
  const c = canvas();
  const r = drawChart(c, rows(30), chartSpecs[0]);
  assert.ok(Number.isFinite(r.low) && Number.isFinite(r.high) && r.high > r.low);
  assert.equal(r.summary.series.length, 3);
  assert.ok(r.summary.series[0].points === 30 && r.summary.series[1].points === 30 && r.summary.series[2].points === 30);
  for (const [x, y] of points(c.calls)) {
    assert.ok(Number.isFinite(x) && Number.isFinite(y));
    assert.ok(x >= plot.left - 1e-6 && x <= plot.right + 1e-6 && y >= plot.top - 1e-6 && y <= plot.bottom + 1e-6);
  }
  assert.equal(strokeColor(c.calls).length, 3);   // three distinct curves stroked
});

test('missing values break lines; an isolated point is drawn as a dot', () => {
  const data = rows(12);
  data[5][6] = null;
  data[6][6] = null;                // gap of two samples
  data[9][6] = null;
  data[11][6] = null;               // 10 is isolated between two missing values
  const lines = segments(data, 6);
  assert.equal(lines.length, 3);
  assert.deepEqual(lines.map(l => l.length), [5, 2, 1]);
  const c = canvas();
  drawChart(c, data, { title: 't', series: [{ column: 6, label: 'x' }] });
  assert.equal(c.calls.filter(x => x.name === 'arc').length, 1);
});

test('time gaps end a line', () => {
  const data = rows(6);
  data[3][0] += 5000;
  data.slice(4).forEach(r => { r[0] += 5000; });
  assert.equal(segments(data, 6, { maxGap: 1300 }).length, 2);
});

test('phase is wrapped into 0..2π and never connects across the wrap', () => {
  const wrapped = Array.from({ length: 40 }, (_, i) => deviceRow(i * 100, { 4: (i * .5) - 3 }));   // negative and > 2π values
  const lines = segments(wrapped, 4, { wrap: true });
  for (const line of lines) {
    for (const [, v] of line) assert.ok(v >= 0 && v < 2 * Math.PI);
    for (let i = 1; i < line.length; i++) assert.ok(Math.abs(line[i][1] - line[i - 1][1]) <= Math.PI);
  }
  assert.ok(lines.length >= 2);
});

test('all five device charts plot real data from the real row format', () => {
  const data = rows(40);
  const extra = { diag: diagRows(40) };
  assert.equal(chartSpecs.length, 5);
  for (const spec of chartSpecs) {
    const c = canvas();
    const r = drawChart(c, data, spec, extra);
    const plotted = r.summary.series.reduce((n, s) => n + s.points, 0);
    assert.ok(plotted > 0, `${spec.id} plotted nothing`);
    assert.ok(points(c.calls).length > 0, `${spec.id} drew no curve`);
    if (spec.min === undefined) assert.ok(Number.isFinite(r.low) && Number.isFinite(r.high), `${spec.id} bounds`);
    for (const [x, y] of points(c.calls)) assert.ok(Number.isFinite(x) && Number.isFinite(y), `${spec.id} coordinates`);
  }
});

test('the phase chart shows the unverified estimate from diagnostics although the row phase is absent', () => {
  const data = rows(30);     // column 7 is null, as on hardware where phase is never valid
  const c = canvas();
  const r = drawChart(c, data, chartSpecs.find(s => s.id === 'chart-phase'), { diag: diagRows(30) });
  const byLabel = Object.fromEntries(r.summary.series.map(s => [s.label.split(',')[0].split(' (')[0], s.points]));
  assert.ok(r.summary.series[0].points === 30 && r.summary.series[1].points === 0 && r.summary.series[2].points === 30);
  assert.ok(Object.keys(byLabel).length >= 2);
});

test('RR chart still draws independent RR when the vendor scalar is missing', () => {
  const data = rows(20);
  data.forEach(r => { r[6] = null; });
  const r = drawChart(canvas(), data, chartSpecs[0]);
  assert.equal(r.summary.series[0].points, 0);
  assert.ok(r.summary.series[1].points > 0 && Number.isFinite(r.low));
});

test('acquisition evidence separates raw quality from the debounced state and names the blocker', () => {
  const diag = { radar: { counters: { presence_interval_min_ms: 0, presence_interval_max_ms: 0 } }, acquisition: { raw_good: true, debounced_good: false,
    candidate: true, blocker: 'none', dwell_ms: 3200, dwell_up_required_ms: 8000, dwell_down_required_ms: 4000, dwell_resets: 2, interruptions: 2,
    last_interruption_blocker: 'presence_expired', cycles: 5, period_spread: .1, spread_limit: .25, presence_expiry_ms: 5000 } };
  const lines = Object.fromEntries(acquisitionLines(diag));
  assert.equal(lines['Raw acquisition (instantaneous)'], 'good');
  assert.match(lines['Displayed colour state (debounced)'], /white/);
  assert.match(lines['Dwell progress'], /3\.2 \/ 8 s/);
  assert.match(lines['Interruptions before green (count / last cause)'], /2 \/ Presence report older than 5 s/);
  for (const key of ['no_data', 'stale', 'presence_expired', 'multi_target', 'warming_up', 'irregular_period_spread']) assert.ok(blockerLabels[key]);
  assert.match(guidanceText({ led: { guidance: { white: '#FFFFFF', green: '#60D99A' } } }), /#FFFFFF .*#60D99A.*One palette/);
  assert.equal(guidanceText({}), 'Guidance colours: —');
  assert.ok(hexOk('#60D99A') && !hexOk('url(x)') && !hexOk('#12345'));
});

// ---- persistent session and LED diagnostics -------------------------------------------------------------
import { darkCauseLabels, ledLines, powerLines, sessionLines, standaloneText, terminationText } from '../web/device-view.mjs';

const liveDiag = (over = {}) => ({
  now_ms: 61000,
  session: {
    active: false, elapsed_ms: 123000, stage: 1, duration_ms: 300000, baseline_ms: 0, post_ms: 0, max_loop_gap_ms: 42, last_loop_gap_ms: 20,
    termination_reason: 10, terminated_at_ms: 60000, uptime_ms: 61000,
    termination: { reason: 11, elapsed_ms: 123000, fault_cause: 0, presence: 2, presence_age_ms: 180, loop_gap_ms: 20, renderer_age_ms: 8, raw_good: false, dark_intervals_before: 0 },
    ...over.session
  },
  radar: { presence_seen: true, presence_fresh: true, presence_age_ms: 180 },
  acquisition: { raw_good: false, debounced_good: false },
  led: {
    command_rgb: [1, 1, 1], written_rgb: [1, 1, 1], requested_level: 1.31, level_top: 3, min_fraction: 0.1, dither: true,
    render_hz: 100, render_max_jitter_us: 120, render_overruns: 0, render_failures: 0, render_blocked_before_send: 0, render_late_dark: 0,
    dark: { intervals: 2, longest_ms: 130, last_cause: 2, last_at_ms: 59000, frames: [0, 0, 13, 0, 3100, 0, 0, 5200, 40] }, ...over.led
  },
  power: { cpu_mhz: 160, chip_temp_c: 41.5, control_busy_avg_us: 310, control_busy_max_us: 2200, render_busy_avg_us: 45, render_busy_max_us: 900,
    heap_free: 150000, heap_min_free: 140000, wakes: { control: 3050, render: 6100, lux: 61, usb: 244, web: 122, ble: 1 }, ...over.power }
});

test('termination text names the exact reason and keeps its context after the LED stopped', () => {
  const text = terminationText(liveDiag().session);
  assert.match(text, /Confirmed absence after 2:03/);
  assert.match(text, /absent \(explicit radar report\)/);
  assert.match(text, /Unknown presence and poor signal quality never end a session/);
  assert.match(terminationText(liveDiag({ session: { termination: { reason: 10, elapsed_ms: 300000 } } }).session), /duration \(5:00\) was reached/);
  assert.match(terminationText(liveDiag({ session: { termination: { reason: 12, elapsed_ms: 5000, fault_cause: 2, renderer_age_ms: 400 } } }).session), /renderer heartbeat older than 250 ms/);
  assert.match(terminationText(liveDiag({ session: { termination: { reason: 13, elapsed_ms: 5000, loop_gap_ms: 640 } } }).session), /gap of 640 ms/);
  assert.equal(terminationText({}), 'No session has ended since boot.');
  assert.equal(terminationText({ termination: { reason: 0 } }), 'No session has ended since boot.');
});

test('session lines show state, remaining time and persist after termination', () => {
  const stopped = Object.fromEntries(sessionLines(liveDiag(), 62000));
  assert.equal(stopped['Session state'], 'not running');
  assert.match(stopped['Last termination (kept until the next start)'], /Confirmed absence/);
  const running = Object.fromEntries(sessionLines(liveDiag({ session: { active: true, elapsed_ms: 100000, termination: { reason: 0 } } }), 61000));
  assert.match(running['Session state'], /active · stage: guidance/);
  assert.match(running['Elapsed / remaining / authorized duration'], /1:40 \/ 3:20 \/ 5:00/);
  assert.match(sessionLines(liveDiag({ session: { active: true, stage: 0 } }), 61000)[0][1], /baseline \(observe only, LED dark by design\)/);
});

test('LED lines expose levels, requested vs transmitted, renderer and every dark interval cause', () => {
  const lines = Object.fromEntries(ledLines(liveDiag()));
  const levelsKey = 'Native levels available now (white / soft green)';
  assert.match(lines[levelsKey], /non-zero codes/);
  assert.match(lines[levelsKey], /laboratory floor 10 %/);
  assert.doesNotMatch(Object.fromEntries(ledLines(liveDiag({ led: { min_fraction: 0, dither: false } })))[levelsKey], /laboratory floor/);
  assert.match(lines['Requested vs controller vs transmitted'], /requested 1\.31 codes · controller RGB 1,1,1 · last transmitted RGB 1,1,1/);
  assert.match(lines.Renderer, /100 Hz · max jitter 120 µs · overruns 0 · failures 0/);
  assert.match(lines['Unexpected dark intervals during sessions (count / longest)'], /2 \/ 130 ms · last cause: stale snapshot/);
  assert.match(lines['Unexpected dark frames by cause'], /stale snapshot \(controller silent > 120 ms\): 13/);
  // Normal breathing darkness is listed as expected, never as an unexpected fault.
  assert.match(lines['Expected dark frames (normal breathing, by design)'], /normal end-expiration zero: 3100/);
  assert.match(lines['Expected dark frames (normal breathing, by design)'], /quantization plateau.*: 5200/);
  assert.match(lines['Expected dark frames (normal breathing, by design)'], /baseline or post-session stage.*: 40/);
  assert.doesNotMatch(lines['Unexpected dark frames by cause'], /end-expiration|quantization|baseline/);
  const quiet = Object.fromEntries(ledLines(liveDiag({ led: { dark: { intervals: 0, longest_ms: 0, frames: [0, 0, 0, 0, 900, 0, 0, 0, 0], last_cause: 0 } } })));
  assert.equal(quiet['Unexpected dark frames by cause'], 'none');
  assert.match(quiet['Expected dark frames (normal breathing, by design)'], /normal end-expiration zero: 900/);
  assert.equal(darkCauseLabels.length, 9);
  // Older firmware without the new fields must not break the dashboard.
  assert.doesNotThrow(() => ledLines({ led: { command_rgb: [0, 0, 0] } }));
  assert.doesNotThrow(() => sessionLines({ session: { active: false }, now_ms: 1 }, 1));
});

test('power lines are software measurements and never claim a thermal result', () => {
  const lines = Object.fromEntries(powerLines(liveDiag()));
  assert.match(lines['CPU frequency'], /160 MHz/);
  assert.match(lines['Loop wall time, control 50 Hz (avg / max)'], /310 µs \/ 2200 µs/);
  assert.match(lines['Task wakeups since boot (average rate)'], /control 50\.0\/s · renderer 100\.0\/s · lux 1\.0\/s · USB 4\.0\/s · web 2\.0\/s · BLE 0\.0\/s/);
  assert.match(lines['Chip die temperature'], /41\.5 °C · internal die temperature, not enclosure, radar or touch temperature/);
  assert.match(Object.fromEntries(powerLines(liveDiag({ power: { chip_temp_c: null } })))['Chip die temperature'], /unavailable/);
  assert.deepEqual(powerLines({}), []);
});

test('standalone text states the recurring policy, reset class and outcome of this boot', () => {
  assert.match(standaloneText({ profile: true, profilePace: 12, persisted: 'none', bootReason: 0, resetClass: 0, outcome: 2 }),
    /built-in profile \(12\/min\)\. This boot: power-on → started: compiled-in profile; start started\./);
  assert.match(standaloneText({ profile: true, profilePace: 12, persisted: 'disabled', bootReason: 4, resetClass: 0, outcome: 0 }), /disabled by the owner/);
  assert.match(standaloneText({ profile: true, profilePace: 12, persisted: 'enabled', pace: 9, bootReason: 1, resetClass: 0, outcome: 2 }), /persisted policy enabled at 9\/min/);
  assert.match(standaloneText({ profile: true, profilePace: 12, persisted: 'none', bootReason: 5, resetClass: 2, outcome: 0 }), /watchdog → not eligible: not a power-on reset/);
  assert.match(standaloneText({ profile: true, profilePace: 12, persisted: 'corrupt', bootReason: 6, resetClass: 0, outcome: 0 }), /corrupt.*fail closed/);
});

test('chart groups: main charts are rate and heart rate, secondary are waveforms and phase, all five exist once', () => {
  assert.deepEqual(mainChartIds, ['chart-rr', 'chart-hr']);
  assert.deepEqual([...mainChartIds, ...secondaryChartIds].sort(), chartSpecs.map(c => c.id).sort());
});

test('LED diagnostics show levels, cycle summary and timing contexts; missing data stays missing', () => {
  const stats = { n: 500, hz: 100.2, p50_ms: 10, p95_ms: 10, p99_ms: 11, max_us: 12500, missed: 1 };
  const diag = { ambient: { lux_effective: 0 }, session: { uptime_ms: 5000 }, led: { guidance: { white: '#FFFFFF', green: '#60D99A' }, level_top: 32, levels_white: 32, levels_green: 34,
    ceiling_luma_code: 40, dark_fraction: .8, ambient_luma_code: 32, min_fraction: 0, command_rgb: [1, 2, 3], written_rgb: [1, 2, 3], dark: { frames: [], intervals: 0, longest_ms: 0 } },
    cycle: { valid: true, available_codes: 32, distinct_nonzero: 31, peak_code: 32, zero_plateau_ms: 190, peak_plateau_ms: 460, cycle_ms: 5000, extra_reversals: 0, requested_peak: 32.1, transmitted_peak_rgb: [32, 32, 32] },
    timing: { flags: 'f', render: { startup: stats, steady: stats, wifi_activation: { n: 0 }, dashboard: stats }, control: { startup: { ...stats, max_us: 166000, max_at_ms: 3000, max_flags: 1 }, steady: stats, wifi_activation: { n: 0 } } } };
  const lines = Object.fromEntries(ledLines(diag));
  assert.match(lines['Native levels available now (white / soft green)'], /32 \/ 34/);
  assert.match(lines['Levels used last cycle (distinct non-zero / available)'], /31 \/ 32/);
  assert.match(lines['Renderer interval, steady state'], /100\.2 Hz/);
  assert.match(lines['Worst control gap (context · when · activity flags)'], /166\.0 ms · startup/);
  assert.equal(intervalText({ n: 0 }), 'no samples yet');
  assert.deepEqual(cycleLines({ cycle: { valid: false } }), [['Last completed breathing cycle', 'none yet']]);
  assert.deepEqual(timingLines({}), []);
  assert.ok(ledLines({ led: { dark: { frames: [] } } }).length > 0);
});

test('LED curve draws transmitted stairs and requested line, and a waiting message without data', () => {
  const calls = [];
  const context = new Proxy({}, { get: (_, name) => (...args) => calls.push([name, ...args]), set: (_, name, value) => { calls.push(['set', name, value]); return true; } });
  const canvas = { getContext: () => context, setAttribute() {}, dataset: {} };
  assert.equal(drawLedCurve(canvas, { level: [], requested: [] }).high, null);
  const n = 40;
  const summary = drawLedCurve(canvas, { step_ms: 80, level: Array.from({ length: n }, (_, i) => Math.round(16 + 16 * Math.sin(i / 6))), requested: Array.from({ length: n }, (_, i) => 16 + 16 * Math.sin(i / 6)) });
  assert.equal(summary.points, n);
  assert.ok(summary.high > 32);
  assert.ok(calls.filter(c => c[0] === 'lineTo').length >= 2 * n - 2);
});

test('continuous standalone sessions show "Continuous" instead of a countdown', () => {
  const base = { now_ms: 1000, session: { active: true, elapsed_ms: 400000, duration_ms: 300000, continuous: true, stage: 1 } };
  const line = Object.fromEntries(sessionLines(base, 1000))['Elapsed / remaining / authorized duration'];
  assert.match(line, /6:40 \/ Continuous \/ Continuous/);
  const timed = Object.fromEntries(sessionLines({ ...base, session: { ...base.session, continuous: false, elapsed_ms: 100000 } }, 1000))['Elapsed / remaining / authorized duration'];
  assert.match(timed, /1:40 \/ 3:20 \/ 5:00/);
});
