export const modes = ['Idle', 'Observe', 'Manual', 'Acquire', 'Adapt', 'Hold', 'Fallback', 'Recover', 'Autonomous'];
export const reasons = ['—', 'Started', 'Stage', 'Locked', 'Pace step', 'Dropout', 'Stable', 'Unlocked',
  'Stop', 'Discomfort', 'Deadline', 'Absence', 'Fault', 'Clock', 'Comfort', 'Invalid configuration'];
export const qualities = ['Missing', 'Unverified', 'Valid', 'Invalid', 'Stale'];
const finite = Number.isFinite;
const fields = [
  [3, 'guide', 'guide_rate', 'breaths/min'], [4, 'guide', 'guide_phase', 'rad'],
  [6, 'radar', 'rr_bpm', 'breaths/min', 28], [7, 'radar', 'breath_phase_rad', 'rad', 20],
  [8, 'radar', 'hr_bpm', 'bpm', 29], [9, 'ble_hrs', 'hr_bpm', 'bpm', 21],
  [10, 'radar', 'vendor_phase_raw', 'vendor_units'], [11, 'radar', 'filtered_displacement', 'relative'],
  [12, 'guide', 'phase_error', 'rad'], [13, 'guide', 'brightness', 'fraction'],
  [22, 'ble_hrs', 'rr_interval_ms', 'ms'], [23, 'radar', 'respiratory_cycle', 's'],
  [30, 'radar', 'presence', 'enum'], [31, 'bh1750', 'lux', 'lux'], [37, 'radar', 'distance', 'vendor_units', 26],
  [38, 'radar', 'estimated_rr_bpm', 'breaths/min', 20]
];
export const show = (value, digits = 1) => finite(value) ? value.toFixed(digits) : '—';
export function readSession(text) {
  const lines = text.trim().split('\n');
  const header = JSON.parse(lines.shift());
  const rows = [];
  let end = {};
  for (const [i, line] of lines.entries()) {
    let record;
    try { record = JSON.parse(line); }
    catch (error) {
      if (i === lines.length - 1) break; // interrupted flash append
      throw error;
    }
    if (Array.isArray(record)) rows.push(record);
    else end = record;
  }
  return validate({ ...header, ...end, rows, termination_reason: end.termination_reason ?? 'interrupted' });
}

export function validate(session, syntheticOnly = false) {
  if (!session || session.schema_version !== 1 || typeof session.simulated !== 'boolean' ||
      (syntheticOnly && !session.simulated) || session.consent_recording !== true ||
      typeof session.session_id !== 'string' || !/^[a-zA-Z0-9-]{1,64}$/.test(session.session_id) ||
      !Array.isArray(session.rows) || session.rows.length > 6500 || !finite(session.start_monotonic_ms) ||
      !session.profile || !finite(session.profile.duration) || session.profile.duration <= 0 ||
      session.profile.duration > 600000) throw new Error('Unsupported session schema');
  let previous = session.start_monotonic_ms;
  for (const row of session.rows) {
    if (!Array.isArray(row) || (row.length !== 27 && row.length !== 40) ||
        row.some(value => value !== null && !finite(value)) || !finite(row[0]) ||
        row[0] < previous || row[0] > session.start_monotonic_ms + 601000)
      throw new Error('Invalid sample or clock');
    previous = row[0];
  }
  if (session.end_ms != null && (!finite(session.end_ms) || session.end_ms < previous ||
      session.end_ms > session.start_monotonic_ms + 601000)) throw new Error('Invalid session end');
  return session;
}

function median(weighted, total) {
  let sum = 0;
  const sorted = [...weighted].sort(([a], [b]) => a - b);
  for (const [index, [value, weight]] of sorted.entries()) {
    sum += weight;
    if (sum * 2 === total && sorted[index + 1]) return (value + sorted[index + 1][0]) / 2;
    if (sum * 2 >= total) return value;
  }
  return null;
}
function metric(window, index, quality, start, end, minimumCycles = 0) {
  const values = [];
  let duration = 0, cycles = 0;
  const maxGap = window.stride;
  for (const [i, row] of window.rows.entries()) {
    if (row[0] < start || row[0] >= end || !finite(row[index]) ||
      (quality != null && row[quality] !== 2)) continue;
    const stop = Math.min(end, window.rows[i + 1]?.[0] ?? row[0], row[0] + maxGap);
    const dt = stop - row[0];
    if (dt <= 0) continue;
    duration += dt;
    values.push([row[index], dt]);
    if (finite(row[23])) cycles++;
  }
  const coverage = end > start ? duration / (end - start) : null;
  const enough = coverage >= .7 && cycles >= minimumCycles;
  return { median: enough ? median(values, duration) : null, coverage, valid_ms: duration,
    reason: enough ? null : end <= start ? 'Stage unavailable' : cycles < minimumCycles ?
      'Fewer than three validated cycles' : 'Valid coverage below 70%' };
}

export function summarize(session) {
  const { rows, profile, start_monotonic_ms: start } = session;
  const end = Math.max(start, session.end_ms ?? rows.at(-1)?.[0] ?? start);
  const first = Math.min(end, start + (profile.baseline ?? 0));
  const after = Math.min(end, Math.max(first, start + profile.duration - (profile.post ?? 0)));
  const stride = session.simulated ? 120 : 1100;
  const window = { rows, stride };
  const stages = [[start, first], [first, after], [after, end]].map(([a, b]) => ({
    duration_ms: b - a,
    respiration: metric(window, 6, session.simulated ? null : 28, a, b, 3),
    radar_hr: metric(window, 8, session.simulated ? null : 29, a, b),
    ble_hr: metric(window, 9, 21, a, b),
    phase: metric(window, 7, 20, a, b)
  }));
  const changes = {};
  for (const key of ['respiration', 'radar_hr', 'ble_hr']) {
    const pre = stages[0][key].median, post = stages[2][key].median;
    const delta = finite(pre) && finite(post) ? post - pre : null;
    changes[key] = { delta, percent: finite(delta) && pre > 0 ? 100 * delta / pre : null };
  }
  const fractions = Object.fromEntries(modes.map(mode => [mode, 0]));
  let absRateError = 0, closedMs = 0, phaseMs = 0, phaseMatched = 0;
  let postValid = 0, postMatched = 0, dwellStart = null, targetTime = null, fallback = null;
  const episodes = [], cycles = [], events = [];
  const target = profile.target, tolerance = profile.rateTolerance ?? 1;
  for (const [i, row] of rows.entries()) {
    const next = rows[i + 1]?.[0] ?? row[0];
    const dt = Math.max(0, Math.min(end, next, row[0] + stride) - row[0]);
    const elapsed = row[0] - start;
    const paired = row[17] && finite(row[6]) && finite(row[3]) && row[19] === 1;
    const matched = finite(target) && finite(row[6]) && Math.abs(row[6] - target) <= tolerance;
    if (row[2] || row[1] !== row[24]) events.push({
      timestamp_ms: row[0], state_from: modes[row[24]], state_to: modes[row[1]],
      reason_code: reasons[row[2]], old_target: row[25], new_target: row[5], quality: qualities[row[20]]
    });
    if (modes[row[1]] && row[18]) fractions[modes[row[1]]] += dt;
    if (paired) {
      closedMs += dt;
      absRateError += dt * Math.abs(row[6] - row[3]);
    }
    if (paired && finite(row[12])) {
      phaseMs += dt;
      if (Math.abs(row[12]) <= (profile.phaseTolerance ?? Math.PI / 4)) phaseMatched += dt;
    }
    if (row[19] === 2 && finite(row[6]) && (session.simulated || row[28] === 2)) {
      postValid += dt;
      if (matched) postMatched += dt;
    }
    if (finite(row[23]) && finite(row[6])) cycles.push(row[23]);
    if (!paired || !matched || next - row[0] > stride) dwellStart = null;
    else {
      dwellStart ??= elapsed;
      if (targetTime === null && elapsed + dt - dwellStart >= (profile.dwell ?? 30000))
        targetTime = dwellStart;
    }
    if (row[1] === 6 && fallback === null) fallback = row[0];
    if (row[17] && fallback !== null) {
      episodes.push({ duration_ms: row[0] - fallback, censored: false });
      fallback = null;
    }
  }
  if (fallback !== null) episodes.push({ duration_ms: end - fallback, censored: true });
  const total = end - start;
  const measuredModes = Object.values(fractions).reduce((a, b) => a + b, 0);
  fractions.Unknown = Math.max(0, total - measuredModes);
  for (const key of Object.keys(fractions)) fractions[key] = total ? fractions[key] / total : null;
  const mean = cycles.length ? cycles.reduce((a, b) => a + b, 0) / cycles.length : 0;
  return {
    stages, changes, target_time_ms: targetTime, target_censored: targetTime === null,
    synchronization_mae: closedMs ? absRateError / closedMs : null,
    phase_lock: phaseMs ? phaseMatched / phaseMs : null,
    regularity_cv: cycles.length >= 5 && mean > 0 ?
      Math.sqrt(cycles.reduce((sum, x) => sum + (x - mean) ** 2, 0) / (cycles.length - 1)) / mean : null,
    regularity_cycles: cycles.length,
    autonomous_retention: postValid && finite(target) ? postMatched / postValid : null,
    episodes, fractions, events, hrv: null
  };
}

export function samples(session) {
  const output = [];
  for (const [i, row] of session.rows.entries()) {
    for (const [index, source, metric, unit, q] of fields) {
      if (index >= row.length) continue;
      const quality = q === undefined ? (finite(row[index]) ? 'Valid' : 'Missing') :
        qualities[row[q]] ?? 'Missing';
      output.push({ schema_version: 1, session_id: session.session_id, seq: row[27] ?? i + 1,
        rx_monotonic_ms: row[0], measurement_time: null, time_quality: session.time_quality ?? 'receive_only',
        source_id: session.simulated && source === 'radar' ? 'synthetic_radar' : source,
        metric, unit, value: finite(row[index]) ? row[index] : null, quality, reason: quality === 'Valid' ? null :
          (quality === 'Unverified' ? 'calibration_incomplete' : quality.toLowerCase()) });
    }
  }
  return output;
}

export function csv(session) {
  const records = samples(session);
  if (!records.length) return 'schema_version,session_id,seq,rx_monotonic_ms,measurement_time,time_quality,source_id,metric,unit,value,quality,reason\n';
  const columns = Object.keys(records[0]);
  return columns.join(',') + '\n' + records.map(record => columns.map(key => String(record[key] ?? '')).join(',')).join('\n') + '\n';
}
