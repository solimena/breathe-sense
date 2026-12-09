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
export function drawChart(canvas, rows, { title, series, min, max, unit = '' }) {
  canvas.width = 820;
  canvas.height = 170;
  canvas.setAttribute('role', 'img');
  canvas.setAttribute('aria-label', `${title}: ${series.map(s => s.label).join(', ')}`);
  const context = canvas.getContext('2d');
  context.fillStyle = '#f2f8f5';
  context.fillRect(0, 0, 820, 170);
  const lines = series.map(s => segments(rows, s.column, { maxGap: s.maxGap ?? 1300, wrap: s.wrap }));
  const values = lines.flat(2).filter((_, i) => i % 2 === 1);
  context.fillStyle = '#263537';
  context.font = '12px system-ui';
  if (rows.length < 2 || !values.length) {
    context.fillText('Waiting for readings', 330, 90);
    return { lines, low: null, high: null };
  }
  const low = min ?? values.reduce((a, b) => Math.min(a, b)), top = max ?? values.reduce((a, b) => Math.max(a, b));
  const high = top === low ? low + 1 : top;
  const start = rows[0][0], end = rows.at(-1)[0];
  const x = t => 44 + 766 * (t - start) / Math.max(1, end - start);
  const y = v => 140 - 118 * (v - low) / (high - low);
  context.fillText(`${show(high, high >= 100 ? 0 : 1)}${unit}`, 2, 24);
  context.fillText(show(low, low >= 100 ? 0 : 1), 2, 140);
  context.fillText(`−${show((end - start) / 1000, 0)} s`, 44, 162);
  context.fillText('now', 782, 162);
  series.forEach((s, i) => {
    context.beginPath();
    context.strokeStyle = s.color ?? palette[i % palette.length];
    context.lineWidth = 1.9;
    context.setLineDash(s.dash ?? []);
    for (const line of lines[i]) line.forEach(([t, v], k) => k ? context.lineTo(x(t), y(v)) : context.moveTo(x(t), y(v)));
    context.stroke();
  });
  context.setLineDash([]);
  return { lines, low, high };
}

// The four primary and secondary device charts, in reading order.
export const chartSpecs = [
  { id: 'chart-rr', title: 'Respiratory rate by source', unit: ' /min', series: [
    { column: 6, label: 'Vendor RR (radar scalar, unverified)' },
    { column: 38, label: 'Independent RR (shared C++ estimator, unvalidated)', dash: [6, 3] },
    { column: 3, label: 'Guide RR (authorized fixed pace)', color: '#b4472f', dash: [2, 3] }] },
  { id: 'chart-hr', title: 'Heart rate by source', unit: ' bpm', series: [
    { column: 8, label: 'Radar HR (vendor, unverified)' },
    { column: 9, label: 'BLE HRS (receive time)', dash: [6, 3] }] },
  { id: 'chart-raw', title: 'Raw vendor respiratory waveform', unit: '', series: [
    { column: 10, label: 'Raw — vendor breath phase, vendor units, not filtered' }] },
  { id: 'chart-filtered', title: 'Filtered respiratory waveform', unit: '', series: [
    { column: 11, label: 'Filtered — drift removed, 0.18 s low-pass, relative units' }] },
  { id: 'chart-phase', title: 'Respiratory phase (0–2π)', unit: ' rad', min: 0, max: TAU, series: [
    { column: 7, label: 'Estimated phase (unverified orientation)', wrap: true },
    { column: 4, label: 'Guide phase', wrap: true, dash: [2, 3], color: '#b4472f' }] }
];

export function renderCharts(target, rows) {
  if (!target) return;
  const groups = chartSpecs.map(spec => {
    const group = target.querySelector('#' + spec.id) ?? Object.assign(document.createElement('div'), { id: spec.id });
    if (!group.firstChild) {
      group.append(Object.assign(document.createElement('h3'), { textContent: spec.title }),
        document.createElement('canvas'), Object.assign(document.createElement('p'), { className: 'legend' }));
      group.children[1].className = 'chart';
    }
    drawChart(group.children[1], rows, spec);
    group.children[2].textContent = spec.series.map(s => s.label).join(' · ');
    return group;
  });
  target.replaceChildren(...groups);
}

export function ledText(led) {
  if (!led) return '—';
  const [r, g, b] = led.command_rgb ?? [];
  return `command RGB ${r},${g},${b} · written ${led.written_rgb?.join(',') ?? '—'} · intensity ${show(led.intensity * 100, 2)} % of palette · ` +
    `palette ${led.palette === 'bench_green_white' ? 'bench green/white' : 'production blue/green'} · ` +
    `ceiling ${show(led.ceiling_luma_code, 0)} (gray-equivalent code) · ambient-limited ${show(led.ambient_luma_code, 1)} · ` +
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
