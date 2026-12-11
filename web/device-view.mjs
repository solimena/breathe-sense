import { renderRobustChart } from './robust-view.mjs';
// Presentation helpers for the physical device dashboard. No physiological algorithm lives here:
// every value is drawn exactly as the firmware reported it, and missing values stay missing.
const TAU = 2 * Math.PI;
const finite = Number.isFinite;
export const show = (value, digits = 1) => finite(value) ? value.toFixed(digits) : '—';

// Why a measurement is unavailable. Keys match /api/v1/diag radar.signal.
export const signalLabels = {
  no_data: ['No data received', 'No radar waveform frame has been received since boot.'],
  stale: ['Stale data', 'The last waveform frame is older than the cadence-derived gap. Raw values are greyed, never held as current.'],
  invalid: ['Invalid data', 'The last waveform frame was not a finite number.'],
  absent: ['Presence: absent', 'The radar reported no target. Vendor values are not used.'],
  ambiguous_presence: ['Ambiguous presence', 'No presence report within 5 s (event-driven reports expire to unknown, not to absent), or more than one target until a single-target report arrives. The estimate and raw values keep running but green is withdrawn.'],
  warming_up: ['Estimator warming up', 'Fewer than three accepted breathing cycles; slow breathing needs about a minute.'],
  unsupported_range: ['Outside specified range (observed, unverified)', 'Rate is outside the specified 5–35/min range. It is observed only; it never reaches the guide.'],
  unverified: ['Estimate available, unverified', 'Rate and phase are not validated against an independent reference (G1).'],
  ok: ['Validated', 'Reserved for a validated calibration.']
};
export const reasonLabels = ['—', 'Started', 'Stage', 'Locked', 'Pace step', 'Dropout', 'Stable', 'Unlocked', 'STOP (user)',
  'Discomfort stop', 'Deadline reached', 'Confirmed absence', 'Fatal fault', 'Clock fault', 'Comfort', 'Invalid configuration'];

export function duration(ms) {
  if (!finite(ms) || ms < 0) return '—';
  const total = Math.floor(ms / 1000);
  const h = Math.floor(total / 3600), m = Math.floor(total % 3600 / 60), s = total % 60;
  return (h ? `${h}:${String(m).padStart(2, '0')}` : String(m)) + `:${String(s).padStart(2, '0')}`;
}

// Session clock extrapolated from the last diagnostic reading using the live row timestamps.
export function sessionElapsed(diag, rowNow) {
  const base = diag?.session?.elapsed_ms;
  if (!finite(base)) return null;
  return diag.session.active && finite(rowNow) ? base + Math.max(0, rowNow - diag.now_ms) : base;
}

export function wrapPhase(radians) {
  if (!finite(radians)) return NaN;
  const wrapped = radians % TAU;
  return wrapped < 0 ? wrapped + TAU : wrapped;
}

// Polylines for one series. A gap in time or a missing value ends a line. Phase series are
// normalised to [0, 2π) and a line also ends at every wrap, so no misleading near-vertical connector
// is drawn between 2π and 0.
export function segments(rows, column, { maxGap = 1300, wrap = false } = {}) {
  const lines = [];
  let line = null, lastTime = null, lastValue = null;
  for (const row of rows) {
    const raw = row[column];
    const value = wrap ? wrapPhase(raw) : raw;
    if (!finite(value) || !finite(row[0])) { line = null; lastTime = lastValue = null; continue; }
    const broken = line === null || row[0] - lastTime > maxGap || (wrap && Math.abs(value - lastValue) > Math.PI);
    if (broken) { line = []; lines.push(line); }
    line.push([row[0], value]);
    lastTime = row[0];
    lastValue = value;
  }
  return lines;
}

const palette = ['#246c51', '#306d9c', '#b4472f', '#7b5aa6'];
const background = '#f2f8f5';
export const plot = { left: 44, right: 810, top: 18, bottom: 140, width: 820, height: 170 };

// Finite y bounds of every plotted point. Points are [time, value] pairs, so the value is taken
// explicitly; a constant series gets a symmetric pad so its line sits mid-chart, never on an edge.
export function bounds(lines, min, max) {
  const values = lines.flat(2).map(point => point[1]).filter(finite);
  if (!values.length) return null;
  let low = min ?? values.reduce((a, b) => Math.min(a, b));
  let high = max ?? values.reduce((a, b) => Math.max(a, b));
  if (!(high > low)) { const pad = Math.max(1, Math.abs(low) * .05); low -= pad; high += pad; }
  return { low, high };
}

export function drawChart(canvas, rows, { title, series, min, max, unit = '' }, extra = {}) {
  canvas.width = plot.width;
  canvas.height = plot.height;
  canvas.setAttribute('role', 'img');
  canvas.setAttribute('aria-label', `${title}: ${series.map(s => s.label).join(', ')}`);
  const context = canvas.getContext('2d');
  context.fillStyle = background;
  context.fillRect(0, 0, plot.width, plot.height);
  const source = s => s.source ? extra[s.source] ?? [] : rows;
  const lines = series.map(s => segments(source(s), s.column, { maxGap: s.maxGap ?? 1300, wrap: s.wrap }));
  const range = bounds(lines, min, max);
  context.fillStyle = '#263537';
  context.font = '12px system-ui';
  const summary = { title, low: null, high: null, series: lines.map((l, i) => ({ label: series[i].label, lines: l.length, points: l.reduce((n, line) => n + line.length, 0) })) };
  canvas.dataset.plot = JSON.stringify(summary);
  const times = series.flatMap((s, i) => lines[i].flat().map(point => point[0]));
  if (!range || times.length < 1) {
    context.fillText('Waiting for readings', 330, 90);
    return { lines, low: null, high: null, summary };
  }
  const { low, high } = range;
  const start = Math.min(...times), end = Math.max(...times);
  const x = t => plot.left + (plot.right - plot.left) * (t - start) / Math.max(1, end - start);
  const y = v => plot.bottom - (plot.bottom - plot.top) * (v - low) / (high - low);
  context.fillText(`${show(high, high >= 100 ? 0 : 1)}${unit}`, 2, 24);
  context.fillText(show(low, low >= 100 ? 0 : 1), 2, 140);
  context.fillText(`−${show((end - start) / 1000, 0)} s`, plot.left, 162);
  context.fillText('now', 782, 162);
  summary.low = low;
  summary.high = high;
  canvas.dataset.plot = JSON.stringify(summary);
  series.forEach((s, i) => {
    const color = s.color ?? palette[i % palette.length];
    context.strokeStyle = color;
    context.fillStyle = color;
    context.lineWidth = 1.9;
    context.setLineDash(s.dash ?? []);
    for (const line of lines[i]) {
      if (line.length === 1) {   // an isolated point is drawn as a dot, not dropped
        context.beginPath();
        context.arc(x(line[0][0]), y(line[0][1]), 2.5, 0, 2 * Math.PI);
        context.fill();
        continue;
      }
      context.beginPath();
      line.forEach(([t, v], k) => k ? context.lineTo(x(t), y(v)) : context.moveTo(x(t), y(v)));
      context.stroke();
    }
  });
  context.setLineDash([]);
  return { lines, low, high, summary };
}

// The four primary and secondary device charts, in reading order.
export const chartSpecs = [
  { id: 'chart-rr', robust: 'rr', title: 'Respiratory rate by source', unit: ' /min', series: [
    { column: 6, label: 'Vendor RR (radar scalar, unverified)' },
    { column: 38, label: 'Independent RR (shared C++ estimator, unvalidated)', dash: [6, 3] },
    { column: 3, label: 'Guide RR (authorized fixed pace)', color: '#b4472f', dash: [2, 3] }] },
  { id: 'chart-hr', robust: 'hr', title: 'Heart rate by source', unit: ' bpm', series: [
    { column: 8, label: 'Radar HR (vendor, unverified)' },
    { column: 9, label: 'BLE HRS (receive time)', dash: [6, 3] },
    { source: 'external', column: 1, maxGap: 1, color: '#d9822b', label: 'External HR (phone, original timestamps; sparse points)' }] },
  { id: 'chart-raw', title: 'Raw vendor respiratory waveform', unit: '', series: [
    { column: 10, label: 'Raw — vendor breath phase, vendor units, not filtered' }] },
  { id: 'chart-filtered', title: 'Filtered respiratory waveform', unit: '', series: [
    { column: 11, label: 'Filtered — drift removed, 0.18 s low-pass, relative units' }] },
  { id: 'chart-phase', title: 'Respiratory phase (0–2π)', unit: ' rad', min: 0, max: TAU, series: [
    { source: 'diag', column: 1, maxGap: 1900, label: 'Estimated phase, unverified (shared C++ estimator via diagnostics; orientation not validated)', wrap: true },
    { column: 7, label: 'Validated phase (calibrated sessions only; absent on hardware)', wrap: true, dash: [6, 3], color: '#7b5aa6' },
    { column: 4, label: 'Guide phase', wrap: true, dash: [2, 3], color: '#b4472f' }] }
];

export const mainChartIds = ['chart-rr', 'chart-hr'];
export const secondaryChartIds = ['chart-raw', 'chart-filtered', 'chart-phase'];
export function renderCharts(target, rows, extra = {}, ids = chartSpecs.map(spec => spec.id)) {
  if (!target) return;
  const groups = chartSpecs.filter(spec => ids.includes(spec.id)).map(spec => {
    if (extra.robust && spec.robust && !extra.robust.info?.[spec.robust]?.bypassed && extra.robust.info?.[spec.robust]) {
      return renderRobustChart(target, spec.robust, { history: extra.robust.history, info: extra.robust.info[spec.robust], visibility: extra.robust.visibility,
        rows, waveformColumn: spec.robust === 'rr' ? 38 : 9, guideColumn: 3, external: extra.external ?? null });
    }
    const group = target.querySelector('#' + spec.id) ?? Object.assign(document.createElement('div'), { id: spec.id });
    if (!group.firstChild) {
      group.append(Object.assign(document.createElement('h3'), { textContent: spec.title }),
        document.createElement('canvas'), Object.assign(document.createElement('p'), { className: 'legend' }));
      group.children[1].className = 'chart';
    }
    drawChart(group.children[1], rows, spec, extra);
    group.children[2].textContent = spec.series.map(s => s.label).join(' · ');
    return group;
  });
  target.replaceChildren(...groups);
}

export function ledText(led) {
  if (!led) return '—';
  const [r, g, b] = led.command_rgb ?? [];
  return `command RGB ${r},${g},${b} · written ${led.written_rgb?.join(',') ?? '—'} · intensity ${show(led.intensity * 100, 2)} % of palette · ` +
    `guidance ${led.guidance?.white ?? '—'} → ${led.guidance?.green ?? '—'} · ` +
    `ceiling ${show(led.ceiling_luma_code, 0)} (gray-equivalent code) · fixed cap ${show(led.ambient_luma_code, 1)} · ` +
    `startup gain ${show(led.startup_gain, 2)} · colour mix ${show(led.color_mix, 2)}`;
}

// A normalised swatch shows hue only; the literal swatch shows what the command would look like on a screen.
export function swatches(led) {
  const rgb = led?.command_rgb ?? [0, 0, 0];
  const peak = Math.max(1, ...rgb);
  return { literal: `rgb(${rgb.join(' ')})`, hue: `rgb(${rgb.map(v => Math.round(255 * v / peak)).join(' ')})` };
}

export function compactDiagnostics(diag) {
  if (!diag?.radar) return [];
  const { radar } = diag, counters = radar.counters, raw = radar.raw, estimate = radar.estimate;
  return [
    ['Waveform cadence', finite(radar.waveform_hz) ? `${show(radar.waveform_hz, 1)} frames/s` : '—'],
    ['Waveform age', `${radar.waveform_age_ms} ms${radar.waveform_age_ms > radar.gap_ms ? ' (stale)' : ''}`],
    ['Estimator gap limit', `${radar.gap_ms} ms`],
    ['Presence report age', radar.presence_seen ? `${show(radar.presence_age_ms / 1000, 1)} s` : 'never'],
    ['Presence frames / interval', `${counters.presence_frames} / ${counters.presence_interval_min_ms}–${counters.presence_interval_max_ms} ms`],
    ['Frames', `${counters.waveform_frames} waveform`],
    ['Same-tick samples (kept raw, not integrated)', String(counters.same_tick_samples)],
    ['Malformed / gaps / duplicate IDs', `${counters.malformed} / ${counters.gaps} / ${counters.duplicates}`],
    ['Non-finite / scalar 0 / scalar out of range', `${counters.non_finite} / ${counters.scalar_no_estimate} / ${counters.scalar_out_of_range}`],
    ['Estimator resets', String(counters.estimator_resets)],
    ['Cycle periods rejected (too short = false crossings / too long = missed)', `${counters.periods_rejected_short ?? '—'} / ${counters.periods_rejected_long ?? '—'}`],
    ['Estimator cycles / spread', `${estimate?.cycles ?? '—'} / ${show(estimate?.period_spread, 2)}`],
    ['Raw sample time', `receive tick ${raw?.rx_ms} ms; interval since previous drain ${raw?.rx_uncertainty_ms} ms (not a verified bound on sample age; sample time not reconstructed)`],
    ['Drain-limited ticks (receive times may be older)', String(raw?.drain_limited ?? '—')],
    ['Lux raw / effective / self-light estimate', `${show(diag.ambient?.lux_raw, 1)} / ${show(diag.ambient?.lux_effective, 1)} / ${show(diag.ambient?.self_illumination_estimate, 1)}`],
    ['Renderer', `${diag.led.render_hz} Hz requested · ${diag.led.render_writes} writes · overruns ${diag.led.render_overruns} · max jitter ${diag.led.render_max_jitter_us} µs · max write ${diag.led.render_max_write_us} µs`],
    ['Transport', `failures ${diag.led.render_failures ?? '—'} (consecutive ${diag.led.render_consecutive_failures ?? '—'}) · caught before send ${diag.led.render_blocked_before_send ?? '—'} · dark after in-flight ${diag.led.render_late_dark ?? '—'} · ${diag.led.transport ?? ''}`]
  ];
}

export function firmwareText(report) {
  if (!report || !report.raw) return 'Not reported (no 0xFFFF frame received). Nothing is transmitted to the radar.';
  return `${report.candidate_decode ?? 'unknown'} (candidate decode of 0x${report.raw.toString(16)}; passively received, no request sent)`;
}

export const blockerLabels = {
  none: ['All instantaneous criteria hold', 'Raw acquisition is good. Green appears only after it has held for the full dwell.'],
  no_data: ['No waveform frame received', 'The radar has sent no respiratory waveform since boot.'],
  stale: ['Waveform stale', 'No waveform frame within the cadence-derived gap. The estimator restarts after a gap.'],
  non_finite: ['Waveform sample not finite', 'The last waveform frame carried no usable number; history was discarded.'],
  absent: ['Radar reports no person', 'Explicit absence. Confirmed absence still stops a session.'],
  multi_target: ['More than one target reported', 'Ambiguous until a single-target report or explicit absence arrives.'],
  presence_never_reported: ['No presence report yet', 'The radar has not reported presence since boot.'],
  presence_expired: ['Presence report older than 5 s', 'Presence is reported on change or slowly; its cadence is unverified. Unknown is not absent. Green needs a report within 5 s.'],
  warming_up: ['Fewer than three accepted breathing cycles', 'Slow breathing needs tens of seconds.'],
  rate_missing: ['No current rate', 'The next expected zero crossing is overdue, so no rate is published.'],
  rate_out_of_domain: ['Rate outside 3–35 breaths/min', 'Observed value rejected as not a breathing estimate.'],
  irregular_period_spread: ['Breath-to-breath period too irregular', 'Period spread exceeds the limit.']
};

// Raw instantaneous quality is shown separately from the debounced (displayed) colour state.
export function acquisitionLines(diag) {
  const a = diag?.acquisition;
  if (!a) return [];
  const [blocker, why] = blockerLabels[a.blocker] ?? [String(a.blocker), ''];
  const up = a.dwell_up_required_ms, down = a.dwell_down_required_ms;
  const dwell = a.debounced_good
    ? (a.candidate ? 'green held' : `loss held ${show(a.dwell_ms / 1000, 1)} / ${show(down / 1000, 0)} s before white`)
    : (a.candidate ? `good for ${show(a.dwell_ms / 1000, 1)} / ${show(up / 1000, 0)} s` : 'not counting');
  return [
    ['Raw acquisition (instantaneous)', a.raw_good ? 'good' : 'not good'],
    ['Displayed colour state (debounced)', a.debounced_good ? 'green (acquired)' : 'white (uncertain or acquiring)'],
    ['First blocker', `${blocker}${why ? ' — ' + why : ''}`],
    ['Dwell progress', dwell],
    ['Interruptions before green (count / last cause)', `${a.interruptions} / ${(blockerLabels[a.last_interruption_blocker] ?? [a.last_interruption_blocker])[0]}`],
    ['Cycles / period spread (limit)', `${a.cycles} / ${show(a.period_spread, 2)} (≤ ${a.spread_limit})`],
    ['Presence expiry', `${a.presence_expiry_ms / 1000} s; observed report interval ${diag.radar?.counters?.presence_interval_min_ms}–${diag.radar?.counters?.presence_interval_max_ms} ms`]
  ];
}

// The two guidance colours come from the firmware constants (core/led.hpp) and are only displayed here.
export function guidanceText(diag) {
  const g = diag?.led?.guidance;
  return g ? `Guidance colours: ${g.white} (uncertain or acquiring) → ${g.green} (acquired). One palette for every mode.` : 'Guidance colours: —';
}
export const hexOk = value => typeof value === 'string' && /^#[0-9a-fA-F]{6}$/.test(value);

// ---- persistent session and LED diagnostics (issue #20 hardware remediation) -------------------------
// Index = led::DarkCause. Expected darkness is part of normal breathing or by design; unexpected darkness is a fault-class event.
export const darkCauseLabels = ['lit', 'no session', 'stale snapshot (controller silent > 120 ms)', 'invalid guide input (non-finite phase or pace)',
  'normal end-expiration zero', 'ambient cap below one code', 'after STOP or termination', 'quantization plateau (envelope above zero but below half a code)',
  'baseline or post-session stage (no guidance by design)'];
export const unexpectedDark = new Set([2, 3, 5]);
const resetNames = ['power-on', 'brownout', 'watchdog', 'software reset', 'panic', 'deep sleep', 'external reset', 'unknown'];
const bootNames = ['started: compiled-in profile', 'started: persisted policy', 'started: profile used because storage is unreadable', 'no profile in this build',
  'disabled by the owner', 'not eligible: not a power-on reset', 'persisted policy corrupt (fail closed)', 'persisted pace invalid (fail closed)'];
const outcomeNames = ['none', 'pending', 'started', 'cancelled by STOP or discomfort', 'cancelled by owner disable', 'cancelled by a fault', 'cancelled by confirmed absence',
  'not issued in time', 'superseded by a manual start', 'rejected by the controller'];
export function standaloneText(state) {
  if (!state) return 'Standalone state unavailable.';
  const policy = state.persisted === 'enabled' ? `persisted policy enabled at ${state.pace}/min` : state.persisted === 'disabled' ? 'disabled by the owner' :
    state.persisted === 'none' ? `built-in profile${state.profile ? ` (${state.profilePace}/min)` : ' absent in this build'}` : `persisted policy ${state.persisted}`;
  return `Standalone: ${policy}. This boot: ${resetNames[state.resetClass] ?? state.resetClass} → ${bootNames[state.bootReason] ?? state.bootReason}; start ${outcomeNames[state.outcome] ?? state.outcome}.`;
}
const presenceLabels = ['unknown (no recent presence report)', 'present', 'absent (explicit radar report)'];
const faultLabels = ['none', 'fatal flag (task, RMT or transmit failure)', 'renderer heartbeat older than 250 ms'];
const stageLabels = ['baseline (observe only, LED dark by design)', 'guidance', 'post-session (autonomous, LED dark by design)'];

// Exact, human-readable termination explanation from the persisted context. Kept after the LED stops.
export function terminationText(session) {
  const t = session?.termination;
  if (!t || !t.reason) return 'No session has ended since boot.';
  const base = reasonLabels[t.reason] ?? `reason ${t.reason}`;
  const at = `after ${duration(t.elapsed_ms)}`;
  const detail = {
    8: 'a STOP was requested (dashboard, USB or accepted command)',
    9: 'discomfort was signalled',
    10: `the authorized session duration (${duration(session.duration_ms)}) was reached`,
    11: `the radar reported absence continuously for at least 2 s (presence ${presenceLabels[t.presence] ?? t.presence}, last report ${t.presence_age_ms} ms old). Unknown presence and poor signal quality never end a session`,
    12: `fault: ${faultLabels[t.fault_cause] ?? t.fault_cause}; renderer heartbeat age ${t.renderer_age_ms} ms`,
    13: `control loop gap of ${t.loop_gap_ms} ms (limit 500 ms) or time ran backwards; renderer heartbeat age ${t.renderer_age_ms} ms`
  }[t.reason] ?? 'no further detail for this reason';
  return `${base} ${at}: ${detail}. Raw acquisition at that moment: ${t.raw_good ? 'good' : 'not good'}. Dark intervals before it: ${t.dark_intervals_before}.`;
}

export function sessionLines(diag, rowNow) {
  const s = diag?.session;
  if (!s) return [];
  const elapsed = sessionElapsed(diag, rowNow);
  const continuous = s.active && s.continuous;
  const remaining = continuous ? 'Continuous' : s.active && finite(elapsed) && s.duration_ms ? duration(Math.max(0, s.duration_ms - elapsed)) : null;
  return [
    ['Session state', s.active ? `active · stage: ${stageLabels[s.stage] ?? s.stage}` : 'not running'],
    ['Elapsed / remaining / authorized duration', `${duration(elapsed)} / ${remaining === null ? '—' : remaining} / ${continuous ? 'Continuous' : s.duration_ms ? duration(s.duration_ms) : '—'}` +
      (s.baseline_ms || s.post_ms ? ` (baseline ${duration(s.baseline_ms)}, post ${duration(s.post_ms)})` : '')],
    ['Last termination (kept until the next start)', terminationText(s)],
    ['Control loop gap (last / worst)', `${s.last_loop_gap_ms} ms / ${s.max_loop_gap_ms} ms (clock fault above 500 ms)`],
    ['Radar presence / report age', `${diag.radar?.presence_seen ? (diag.radar.presence_fresh ? 'fresh' : 'expired to unknown') : 'none seen'} / ${finite(diag.radar?.presence_age_ms) ? diag.radar.presence_age_ms + ' ms' : '—'}`],
    ['Acquisition quality (raw → displayed colour)', `${diag.acquisition?.raw_good ? 'good' : 'not good'} → ${diag.acquisition?.debounced_good ? 'green' : 'white'}`]
  ];
}

const ms = us => finite(us) ? (us / 1000).toFixed(us < 10000 ? 2 : 1) + ' ms' : '—';
export function intervalText(stats) {
  if (!stats || !stats.n) return 'no samples yet';
  return `${show(stats.hz, 1)} Hz · p50 ${stats.p50_ms} / p95 ${stats.p95_ms} / p99 ${stats.p99_ms} ms · max ${ms(stats.max_us)} · missed ${stats.missed} · n ${stats.n}`;
}
export function timingLines(diag) {
  const t = diag?.timing;
  if (!t) return [];
  const rows = [];
  for (const [key, name] of [['startup', 'first 15 s after power-on'], ['steady', 'steady state'], ['wifi_activation', 'first 3 s after Wi-Fi start'], ['dashboard', 'dashboard activity']]) {
    rows.push([`Renderer interval, ${name}`, intervalText(t.render?.[key])]);
  }
  for (const [key, name] of [['startup', 'first 15 s after power-on'], ['steady', 'steady state'], ['wifi_activation', 'first 3 s after Wi-Fi start']]) {
    rows.push([`Control interval, ${name}`, intervalText(t.control?.[key])]);
  }
  const worst = ['startup', 'steady', 'wifi_activation', 'dashboard'].map(k => [k, t.control?.[k]]).filter(([, v]) => v?.n).sort((a, b) => b[1].max_us - a[1].max_us)[0];
  if (worst) rows.push(['Worst control gap (context · when · activity flags)', `${ms(worst[1].max_us)} · ${worst[0]} · at ${duration(worst[1].max_at_ms)} · flags ${worst[1].max_flags} (${t.flags})`]);
  return rows;
}
export function cycleLines(diag) {
  const c = diag?.cycle;
  if (!c) return [];
  if (!c.valid) return [['Last completed breathing cycle', 'none yet']];
  return [
    ['Levels used last cycle (distinct non-zero / available)', `${c.distinct_nonzero} / ${c.available_codes} · peak code ${c.peak_code} · peak RGB ${c.transmitted_peak_rgb.join(',')} (requested peak ${show(c.requested_peak, 1)})`],
    ['Longest plateaus last cycle (zero / peak)', `${c.zero_plateau_ms} ms / ${c.peak_plateau_ms} ms · cycle ${c.cycle_ms} ms · extra reversals ${c.extra_reversals}`]
  ];
}

// Transmitted (stairs) against requested (line) code for the last ~13 s. Plain canvas, no dependency.
export function drawLedCurve(canvas, curve) {
  const W = canvas.width = 820, H = canvas.height = 170;
  const context = canvas.getContext('2d');
  context.fillStyle = '#0d1416';
  context.fillRect(0, 0, W, H);
  const n = curve?.level?.length ?? 0;
  canvas.setAttribute('role', 'img');
  canvas.setAttribute('aria-label', 'Transmitted against requested LED code over the last seconds');
  const summary = { points: n, high: null };
  canvas.dataset.plot = JSON.stringify(summary);
  context.font = '12px system-ui';
  context.fillStyle = '#b6c8c6';
  if (n < 2) { context.fillText('Waiting for a running session', 320, 90); return summary; }
  const top = Math.max(4, ...curve.level, ...curve.requested.filter(finite)) * 1.08;
  const x = i => 44 + 766 * i / (n - 1), y = v => 140 - 120 * v / top;
  context.fillText(String(Math.ceil(top)), 4, 24);
  context.fillText('0', 4, 140);
  context.strokeStyle = '#344449';
  context.beginPath(); context.moveTo(44, 140); context.lineTo(810, 140); context.stroke();
  context.strokeStyle = '#9bbfdd'; context.setLineDash([4, 3]); context.lineWidth = 1.4;
  context.beginPath();
  curve.requested.forEach((v, i) => i ? context.lineTo(x(i), y(v)) : context.moveTo(x(i), y(v)));
  context.stroke();
  context.setLineDash([]); context.strokeStyle = '#9ed9b4'; context.lineWidth = 1.9;
  context.beginPath();
  curve.level.forEach((v, i) => { if (i) context.lineTo(x(i), y(curve.level[i - 1])); i ? context.lineTo(x(i), y(v)) : context.moveTo(x(i), y(v)); });
  context.stroke();
  context.fillStyle = '#b6c8c6';
  context.fillText(`−${show(n * (curve.step_ms ?? 80) / 1000, 0)} s`, 44, 162);
  context.fillText('now', 782, 162);
  summary.high = top;
  canvas.dataset.plot = JSON.stringify(summary);
  return summary;
}

export function ledLines(diag) {
  const l = diag?.led;
  if (!l) return [];
  const dark = l.dark ?? { frames: [], intervals: 0 };
  const frames = [...(dark.frames ?? [])].map((n, i) => [i, n]).filter(([i, n]) => i > 1 && n > 0);
  const expected = frames.filter(([i]) => !unexpectedDark.has(i)).map(([i, n]) => `${darkCauseLabels[i]}: ${n}`);
  const unexpected = frames.filter(([i]) => unexpectedDark.has(i)).map(([i, n]) => `${darkCauseLabels[i]}: ${n}`);
  const [r, g, b] = l.command_rgb ?? [], w = l.written_rgb ?? [];
  return [
    ['Guidance colours (single palette)', `${l.guidance?.white ?? '—'} → ${l.guidance?.green ?? '—'}`],
    ['Fixed ceiling / ambient light (diagnostic only)', `ceiling ${show(l.ceiling_luma_code, 0)} (gray-equivalent code, never changed by ambient light) · measured ${show(diag.ambient?.lux_effective, 1)} lux, not used for brightness`],
    ['Native levels available now (white / soft green)', `${l.levels_white ?? '—'} / ${l.levels_green ?? '—'} non-zero codes${l.level_top < 3 ? ' (too few for a smooth cue)' : ''}${l.min_fraction > 0 ? `; laboratory floor ${show(l.min_fraction * 100, 0)} %` : ''}`],
    ['Requested vs controller vs transmitted', `requested ${show(l.requested_level, 2)} codes · controller RGB ${r},${g},${b} · last transmitted RGB ${w.join(',') || '—'}`],
    ['Renderer', `${l.render_hz} Hz · max jitter ${l.render_max_jitter_us} µs · overruns ${l.render_overruns} · failures ${l.render_failures} · blocked ${l.render_blocked_before_send} · late dark ${l.render_late_dark}`],
    ['Unexpected dark intervals during sessions (count / longest)', `${dark.intervals} / ${dark.longest_ms} ms${dark.intervals ? ` · last cause: ${darkCauseLabels[dark.last_cause] ?? dark.last_cause}` : ' (none)'}`],
    ['Expected dark frames (normal breathing, by design)', expected.length ? expected.join(' · ') : 'none'],
    ['Unexpected dark frames by cause', unexpected.length ? unexpected.join(' · ') : 'none'],
    ...cycleLines(diag),
    ...timingLines(diag)
  ];
}

// Software measurements only (scheduling and load). They are NOT electrical power, enclosure temperature or a thermal result.
// Per-task stack high-water marks: bytes still free at the task's deepest point so far (low values mean a stack is close to overflow).
export function stackLines(memory) {
  return (memory?.stacks ?? []).map(t => [`Stack free at deepest point · ${t.task}`,
    `${t.min_free} B of ${t.size} B${t.min_free < 512 ? ' — LOW' : ''}`]);
}
export function powerLines(diag) {
  const p = diag?.power;
  if (!p) return [];
  const up = Math.max(1, (diag.session?.uptime_ms ?? 1) / 1000), rate = n => (n / up).toFixed(1) + '/s';
  const w = p.wakes ?? {};
  return [
    ['CPU frequency', `${p.cpu_mhz} MHz (default 160 MHz; no light sleep or frequency scaling is enabled)`],
    ['Loop wall time, control 50 Hz (avg / max)', `${p.control_busy_avg_us} µs / ${p.control_busy_max_us} µs (includes preemption)`],
    ['Loop wall time, LED renderer (avg / max)', `${p.render_busy_avg_us} µs / ${p.render_busy_max_us} µs`],
    ['Task wakeups since boot (average rate)', `control ${rate(w.control)} · renderer ${rate(w.render)} · lux ${rate(w.lux)} · USB ${rate(w.usb)} · web ${rate(w.web)} · BLE ${rate(w.ble)}`],
    ['Free heap (now / lowest / largest block)', `${p.heap_free} B / ${p.heap_min_free} B${finite(p.memory?.heap_largest_block) ? ` / ${p.memory.heap_largest_block} B` : ''}`],
    ...stackLines(p.memory),
    ['Chip die temperature', finite(p.chip_temp_c) ? `${p.chip_temp_c} °C · internal die temperature, not enclosure, radar or touch temperature` : 'unavailable on this build']
  ];
}
