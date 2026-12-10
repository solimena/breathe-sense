// Presentation for the robust RR/HR scalar pipeline. No signal processing lives here: every conditioned value, flag,
// reference and MAD is produced by the shared C++ core (core/robust.hpp) and drawn exactly as reported. Originals are
// always kept and drawn; a missing value is a gap, never zero.
const finite = Number.isFinite;
export const packedFields = 20;   // robust::packedFields (core/robust.hpp): fields per metric in the lab pack
export const flags = { suspicious: 1, levelChange: 4, rapid: 8, outOfDomain: 16, outOfOrder: 32 };
export const algorithmNames = ['Rolling mean (comparison)', 'Rolling median', 'Hampel filter (median + MAD)'];
export const statusNames = ['bypassed', 'warming up', 'ok', 'stale', 'insufficient coverage'];
export const defaultVisibility = { original: true, selected: true, waveform: true, guide: true, markers: true, band: true,
  mean: false, median: false, hampel: false, baseline: true };
export const visibilityLabels = { original: 'Vendor original', selected: 'Conditioned (selected)', waveform: 'Waveform-derived RR', guide: 'Guide rate',
  markers: 'Suspicious markers', band: 'Reference ± MAD band', mean: 'Mean', median: 'Median', hampel: 'Hampel', baseline: 'Pre-guidance baseline' };
export const styles = {
  original: { color: '#8c9699', width: 1 }, selected: { color: '#1f9d4a', width: 3.2 },
  mean: { color: '#c28a1d', width: 1.6, dash: [5, 3] }, median: { color: '#2f78b7', width: 1.6, dash: [5, 3] }, hampel: { color: '#7b5aa6', width: 1.6, dash: [5, 3] },
  waveform: { color: '#2d6a8a', width: 1.6, dash: [7, 3] }, guide: { color: '#b4472f', width: 1.6, dash: [2, 3] }
};

// Record arrays arrive as [seq, t_ms, original, mean, median, hampel, reference, mad, flags, count, coverage, observations].
// One record per closed 1 s time bin (original = last vendor value of the bin, exactly as received) or per rejected observation.
export function record(a) {
  const [seq, t, original, mean, median, hampel, reference, mad, flag, count, coverage, observations] = a;
  return { seq, t, original, mean, median, hampel, reference, mad, flags: flag, count, coverage, observations: observations ?? 1 };
}
// Lab packed block: seq, t, original, mean, median, hampel, selected, reference, mad, count, coverage, status, flags, observations, suspicious, levelChanges,
// span ms, partial, observation Hz, repeat fraction.
export function labRecord(v, offset = 0) {
  const n = i => (finite(v[offset + i]) ? v[offset + i] : null);
  return { seq: n(0), t: n(1), original: n(2), mean: n(3), median: n(4), hampel: n(5), reference: n(7), mad: n(8), flags: n(12) ?? 0, count: n(9), coverage: n(10), observations: 1 };
}

export class RobustHistory {
  constructor(limit = 600) { this.limit = limit; this.rr = []; this.hr = []; this.last = { rr: 0, hr: 0 }; }
  // Appends records not seen yet (by sequence); a restart (lower sequence) starts a new history. Nothing is overwritten.
  add(metric, records) {
    const list = this[metric];
    for (const r of records) {
      if (!finite(r.seq)) continue;
      if (r.seq < this.last[metric]) { list.length = 0; this.last[metric] = 0; }
      if (r.seq <= this.last[metric]) continue;
      this.last[metric] = r.seq;
      list.push(r);
    }
    if (list.length > this.limit) list.splice(0, list.length - this.limit);
  }
  ingestDiag(robust) {
    if (!robust) return;
    for (const m of ['rr', 'hr']) if (robust[m]?.records) this.add(m, robust[m].records.map(record));
  }
  clear() { this.rr = []; this.hr = []; this.last = { rr: 0, hr: 0 }; }
  // Newest timestamp over BOTH metrics: RR and HR charts share one temporal axis ending here.
  newest() { return Math.max(0, ...this.rr.map(r => r.t).filter(finite), ...this.hr.map(r => r.t).filter(finite)); }
}

const selectedKey = name => /median/i.test(name) ? 'median' : /mean/i.test(name) ? 'mean' : 'hampel';
const derived = r => !(r.flags & (flags.outOfDomain | flags.outOfOrder));
const seriesNames = ['original', 'selected', 'mean', 'median', 'hampel', 'waveform', 'guide'];

// Everything the chart draws, derived from records only (pure and testable). `info` is the diag robust metric block.
// extras.end (ms) fixes the right edge of the temporal axis so that RR and HR use the same axis; extras.windowMs its length.
export function chartModel(records, info = {}, visibility = defaultVisibility, extras = {}) {
  const key = selectedKey(info.algorithm ?? 'hampel');
  const k = info.threshold ?? 4.5, eps = info.epsilon ?? 0;
  const line = pick => records.map(r => [r.t, pick(r)]).filter(([, v]) => finite(v));
  const model = {
    key, original: line(r => r.original), selected: line(r => derived(r) ? r[key] : null),
    mean: line(r => derived(r) ? r.mean : null), median: line(r => derived(r) ? r.median : null), hampel: line(r => derived(r) ? r.hampel : null),
    markers: records.filter(r => r.flags & (flags.suspicious | flags.outOfDomain | flags.outOfOrder)).map(r => ({
      t: r.t, v: r.original, kind: r.flags & flags.outOfOrder ? 'out_of_order' : r.flags & flags.outOfDomain ? 'out_of_domain' : 'suspicious' })),
    band: records.filter(r => derived(r) && finite(r.reference) && finite(r.mad)).map(r => ({ t: r.t, low: r.reference - k * Math.max(r.mad, eps), high: r.reference + k * Math.max(r.mad, eps) })),
    waveform: extras.waveform ?? [], guide: extras.guide ?? [], baseline: finite(info.baseline?.median) ? info.baseline : null, visibility
  };
  const windowMs = extras.windowMs ?? 120000;
  const newest = extras.end ?? Math.max(0, ...records.map(r => r.t).filter(finite), ...model.waveform.map(p => p[0]), ...model.guide.map(p => p[0]));
  const keep = ([t]) => t >= newest - windowMs && t <= newest;
  for (const name of seriesNames) model[name] = model[name].filter(keep);
  model.markers = model.markers.filter(m => m.t >= newest - windowMs);
  model.band = model.band.filter(b => b.t >= newest - windowMs);
  const shown = [];
  for (const name of seriesNames) if (visibility[name]) shown.push(...model[name].map(p => p[1]));
  if (visibility.band) shown.push(...model.band.flatMap(b => [b.low, b.high]));
  if (finite(info.reference)) shown.push(info.reference);
  model.range = shown.length ? { low: Math.min(...shown), high: Math.max(...shown) } : null;
  model.times = [...model.original, ...model.selected].map(p => p[0]);
  model.axis = { start: newest - windowMs, end: newest };
  // Rolling observed reference (median of the accepted samples): a statistic of this window, not a target or a physiological bound.
  model.reference = finite(info.reference) ? info.reference : null;
  // Latest value of every enabled series, for the numeric read-out.
  model.latest = {};
  for (const name of seriesNames) if (visibility[name] && model[name].length) model.latest[name] = model[name].at(-1);
  return model;
}

// Series labels that say what each line IS: a vendor original, a conditioned estimate, or an independent estimate.
export const seriesKinds = { original: 'original', selected: 'conditioned', mean: 'conditioned (comparison)', median: 'conditioned (comparison)', hampel: 'conditioned (comparison)', waveform: 'independent estimate', guide: 'guide (not a measurement)' };
export function latestText(model, unit = '', labels = visibilityLabels, digits = 1) {
  const parts = [];
  for (const name of seriesNames) {
    const p = model.latest?.[name];
    if (p) parts.push(`${labels[name] ?? visibilityLabels[name]}: ${p[1].toFixed(digits)}${unit}`);
  }
  if (model.reference !== null && model.reference !== undefined) parts.push(`Rolling observed reference: ${model.reference.toFixed(digits)}${unit}`);
  return parts.length ? parts.join(' · ') : 'No values yet';
}
// Nearest point of every visible series at time t (for hover / touch inspection): exact values, never interpolated.
export function inspectAt(model, t) {
  const rows = [];
  for (const name of seriesNames) {
    if (!model.visibility[name] || !model[name].length) continue;
    let best = model[name][0];
    for (const p of model[name]) if (Math.abs(p[0] - t) < Math.abs(best[0] - t)) best = p;
    rows.push({ name, t: best[0], v: best[1] });
  }
  const times = rows.map(r => r.t);
  const at = times.length ? times.reduce((a, b) => Math.abs(b - t) < Math.abs(a - t) ? b : a) : t;
  return { t: at, ageS: (model.axis.end - at) / 1000, rows, reference: model.reference };
}

// Visible algorithm name, nominal and effective window, bin and observation counts, coverage and quality status.
export function summaryText(info) {
  if (!info) return 'Robust pipeline: no data yet';
  const status = (info.status ?? 'warming_up').replaceAll('_', ' ');
  const name = { rolling_mean: algorithmNames[0], rolling_median: algorithmNames[1], hampel: algorithmNames[2] }[info.algorithm] ?? info.algorithm;
  const cov = finite(info.coverage) ? `${Math.round(info.coverage * 100)} %` : '—';
  const nominal = Math.round((info.window_ms ?? 0) / 1000);
  const effective = finite(info.span_ms) ? `${Math.round(info.span_ms / 1000)} s effective${info.partial ? ' (partial window)' : ''}` : 'effective n/a';
  const cadence = finite(info.observation_hz) ? ` · vendor ${info.observation_hz.toFixed(info.observation_hz < 10 ? 1 : 0)} Hz` : '';
  const bins = info.bin_ms ? ` (${info.bin_ms / 1000} s bins)` : '';
  return `${name} · window ${nominal} s nominal / ${effective} · ${info.count ?? 0} accepted${bins} / ${info.observations ?? 0} observed${cadence} · ` +
    `coverage ${cov} · ${info.suspicious_total ?? 0} suspicious · status ${status}`;
}
export function legendText(info, metricLabel) {
  const ref = finite(info?.reference) ? `${info.reference.toFixed(1)} ± ${(4.5 * (info.mad ?? 0)).toFixed(1)}` : '—';
  return `Thin grey: ${metricLabel} vendor originals (last value of each 1 s bin, always kept). Green: conditioned value (${info?.algorithm?.replaceAll('_', ' ') ?? 'hampel'}). ` +
    `Dashed line: rolling observed reference (median of accepted samples, ${ref}). Band: reference ± ${info?.threshold ?? 4.5}×scaled MAD — a statistical variability band, ` +
    `not a physiological minimum or maximum, and not a target. Red circles: suspicious originals; × : out-of-domain or no estimate (kept, not windowed).`;
}
export function conditionedText(info, digits = 1) {
  if (!info) return '—';
  if (info.status === 'bypassed') return 'bypassed';
  return finite(info.selected) ? `${info.selected.toFixed(digits)}` : (info.status ?? 'warming_up').replaceAll('_', ' ');
}

// Draws the chart and (once) wires hover / touch inspection. The model and options are kept on the canvas so that the cursor repaints
// without recomputation; the inspected values are also exposed as canvas.dataset.hover for assistive technology and tests.
export function drawRobustChart(canvas, model, { unit = '', width = 800, height = 180, hoverT = null, digits = 1 } = {}) {
  const ctx = canvas.getContext?.('2d');
  if (!ctx) return;
  canvas._robust = { model, unit, width, height, digits };
  if (!canvas._robustWired && canvas.addEventListener) {
    canvas._robustWired = true;
    const move = ev => {
      const st = canvas._robust;
      if (!st?.model.range) return;
      const rect = canvas.getBoundingClientRect();
      const point = ev.touches ? ev.touches[0] : ev;
      const px = (point.clientX - rect.left) * (st.width / Math.max(1, rect.width));
      const L = 40, R = st.width - 10, ax = st.model.axis;
      const t = ax.start + (ax.end - ax.start) * Math.min(1, Math.max(0, (px - L) / (R - L)));
      drawRobustChart(canvas, st.model, { unit: st.unit, width: st.width, height: st.height, hoverT: t, digits: st.digits });
      if (ev.cancelable && ev.touches) ev.preventDefault();
    };
    const leave = () => { const st = canvas._robust; if (st) drawRobustChart(canvas, st.model, { unit: st.unit, width: st.width, height: st.height, digits: st.digits }); };
    canvas.addEventListener('pointermove', move);
    canvas.addEventListener('touchstart', move, { passive: false });
    canvas.addEventListener('touchmove', move, { passive: false });
    canvas.addEventListener('pointerleave', leave);
    canvas.addEventListener('touchend', leave);
  }
  canvas.width = width; canvas.height = height;
  ctx.fillStyle = '#fbfcfb'; ctx.fillRect(0, 0, width, height);
  const vis = model.visibility;
  const summary = { series: {}, markers: model.markers.length, band: vis.band ? model.band.length : 0, reference: model.reference, axis: model.axis };
  for (const name of seriesNames) summary.series[name] = vis[name] ? model[name].length : 0;
  canvas.dataset.robust = JSON.stringify(summary);
  if (hoverT === null) delete canvas.dataset.hover;
  if (!model.range || model.times.length < 1) { ctx.fillStyle = '#263537'; ctx.font = '12px system-ui'; ctx.fillText('Waiting for readings', 330, 90); return; }
  const pad = Math.max(1, (model.range.high - model.range.low) * .12);
  const low = model.range.low - pad, high = model.range.high + pad;
  const { start, end } = model.axis;
  const L = 40, R = width - 10, T = 8, B = height - 22;
  const x = t => L + (R - L) * (t - start) / Math.max(1, end - start);
  const y = v => B - (B - T) * (Math.min(high, Math.max(low, v)) - low) / (high - low);
  ctx.font = '12px system-ui'; ctx.fillStyle = '#263537';
  ctx.fillText(`${high.toFixed(1)}${unit}`, 2, 16); ctx.fillText(low.toFixed(1), 2, B);
  ctx.fillText(`−${Math.round((end - start) / 1000)} s`, L, height - 6); ctx.fillText('now', R - 22, height - 6);
  if (vis.band && model.band.length > 1) {
    ctx.fillStyle = 'rgba(47,125,87,.14)';
    ctx.beginPath();
    model.band.forEach((b, i) => i ? ctx.lineTo(x(b.t), y(b.high)) : ctx.moveTo(x(b.t), y(b.high)));
    [...model.band].reverse().forEach(b => ctx.lineTo(x(b.t), y(b.low)));
    ctx.closePath(); ctx.fill();
  }
  if (model.reference !== null) {   // rolling observed reference, labelled with its value
    ctx.strokeStyle = '#2f7d57'; ctx.lineWidth = 1.2; ctx.setLineDash([6, 3]);
    ctx.beginPath(); ctx.moveTo(L, y(model.reference)); ctx.lineTo(R, y(model.reference)); ctx.stroke(); ctx.setLineDash([]);
    ctx.fillStyle = '#1f5b3d'; ctx.font = '11px system-ui';
    ctx.fillText(`ref ${model.reference.toFixed(digits)}${unit}`, L + 4, Math.max(T + 10, y(model.reference) - 4));
  }
  if (vis.baseline && model.baseline) {
    ctx.strokeStyle = '#5b6b6e'; ctx.setLineDash([1, 4]); ctx.lineWidth = 1.2;
    ctx.beginPath(); ctx.moveTo(L, y(model.baseline.median)); ctx.lineTo(R, y(model.baseline.median)); ctx.stroke(); ctx.setLineDash([]);
  }
  const stroke = name => {
    const s = styles[name];
    if (!vis[name] || model[name].length < 1) return;
    ctx.strokeStyle = s.color; ctx.fillStyle = s.color; ctx.lineWidth = s.width; ctx.setLineDash(s.dash ?? []);
    ctx.beginPath();
    model[name].forEach(([t, v], i) => i && t - model[name][i - 1][0] <= 5000 ? ctx.lineTo(x(t), y(v)) : ctx.moveTo(x(t), y(v)));   // gaps stay gaps
    ctx.stroke(); ctx.setLineDash([]);
    if (model[name].length === 1) { ctx.beginPath(); ctx.arc(x(model[name][0][0]), y(model[name][0][1]), 2.5, 0, 6.3); ctx.fill(); }
  };
  for (const name of ['guide', 'waveform', 'original', 'mean', 'median', 'hampel', 'selected']) stroke(name);   // selected is on top
  if (vis.markers) {
    ctx.lineWidth = 1.8; ctx.strokeStyle = '#c0392b';
    for (const m of model.markers) {
      const px = x(m.t), py = finite(m.v) ? y(m.v) : B;
      ctx.beginPath();
      if (m.kind === 'suspicious') ctx.arc(px, py, 4.5, 0, 6.3);
      else { ctx.moveTo(px - 4, py - 4); ctx.lineTo(px + 4, py + 4); ctx.moveTo(px + 4, py - 4); ctx.lineTo(px - 4, py + 4); }
      ctx.stroke();
    }
  }
  if (hoverT !== null) {   // hover / touch inspection: nearest recorded values with their timestamp
    const at = inspectAt(model, hoverT);
    canvas.dataset.hover = JSON.stringify(at);
    const px = x(at.t);
    ctx.strokeStyle = '#263537'; ctx.lineWidth = 1; ctx.setLineDash([2, 2]);
    ctx.beginPath(); ctx.moveTo(px, T); ctx.lineTo(px, B); ctx.stroke(); ctx.setLineDash([]);
    const lines = [`t −${at.ageS.toFixed(1)} s (${(at.t / 1000).toFixed(1)} s)`, ...at.rows.map(r => `${visibilityLabels[r.name] ?? r.name}: ${r.v.toFixed(digits)}${unit}`),
      ...(at.reference !== null ? [`Reference: ${at.reference.toFixed(digits)}${unit}`] : [])];
    ctx.font = '11px system-ui';
    const w = Math.max(...lines.map(l => ctx.measureText(l).width)) + 10, h = lines.length * 14 + 6;
    const bx = px + 8 + w > width ? px - 8 - w : px + 8, by = T + 2;
    ctx.fillStyle = 'rgba(255,255,255,.95)'; ctx.fillRect(bx, by, w, h);
    ctx.strokeStyle = '#8c9699'; ctx.strokeRect(bx, by, w, h);
    ctx.fillStyle = '#263537';
    lines.forEach((l, i) => ctx.fillText(l, bx + 5, by + 14 + i * 14));
  }
}

// Builds (once) a titled chart with series visibility controls, a numeric read-out, a summary line and a legend.
export function mountRobustChart(host, { id, title, unit, visibility, labels = visibilityLabels, controls: wanted = Object.keys(visibilityLabels) }) {
  let group = host.querySelector('#' + id);
  if (group && !group.classList.contains('robust-chart')) { group.remove(); group = null; }
  if (!group) {
    group = Object.assign(document.createElement('div'), { id, className: 'robust-chart' });
    const canvas = Object.assign(document.createElement('canvas'), { className: 'chart' });
    const summary = Object.assign(document.createElement('p'), { className: 'robust-summary' });
    const latest = Object.assign(document.createElement('p'), { className: 'robust-latest' });
    latest.setAttribute('aria-live', 'off');
    const legend = Object.assign(document.createElement('p'), { className: 'legend' });
    const controls = Object.assign(document.createElement('div'), { className: 'robust-controls' });
    controls.setAttribute('role', 'group'); controls.setAttribute('aria-label', `${title} series visibility`);
    for (const name of wanted) {
      const label = document.createElement('label'), box = document.createElement('input');
      box.type = 'checkbox'; box.dataset.series = name; box.checked = !!visibility[name];
      box.addEventListener('change', () => { visibility[name] = box.checked; group.dispatchEvent(new CustomEvent('robustvisibility', { bubbles: true })); });
      label.append(box, ' ' + (labels[name] ?? visibilityLabels[name]));
      controls.append(label);
    }
    group.append(Object.assign(document.createElement('h3'), { textContent: title }), summary, latest, canvas, legend, controls);
    host.append(group);
  }
  return { group, canvas: group.querySelector('canvas'), summary: group.querySelector('.robust-summary'), latest: group.querySelector('.robust-latest'), legend: group.querySelector('.legend'), unit };
}

export const robustSpecs = {
  rr: { id: 'chart-rr', title: 'Respiratory rate — vendor originals and conditioned value', unit: ' /min', label: 'RR', labels: { waveform: 'Waveform-derived RR (independent estimate)', guide: 'Guide rate (pacing reference)' },
    controls: ['original', 'selected', 'waveform', 'guide', 'markers', 'band', 'mean', 'median', 'hampel', 'baseline'] },
  // The respiratory guide rate is irrelevant to the cardiac chart and has no control there.
  hr: { id: 'chart-hr', title: 'Heart rate — vendor originals and conditioned value', unit: ' bpm', label: 'HR', labels: { waveform: 'BLE HRS (independent comparison)' },
    controls: ['original', 'selected', 'waveform', 'markers', 'band', 'mean', 'median', 'hampel', 'baseline'] }
};
// Shared by the dashboard and the Virtual Lab: renders one metric chart from the history and the latest block. RR and HR share the same temporal axis.
export function renderRobustChart(host, metric, { history, info, visibility, rows = [], waveformColumn = null, guideColumn = null, windowMs = 120000 }) {
  const spec = robustSpecs[metric];
  const labels = { ...visibilityLabels, ...spec.labels };
  const handle = mountRobustChart(host, { ...spec, visibility, labels });
  const series = column => column === null ? [] : rows.map(r => [r[0], r[column]]).filter(([, v]) => finite(v));
  const end = history.newest?.() || undefined;
  const model = chartModel(history[metric], info, visibility, { waveform: series(waveformColumn), guide: metric === 'rr' ? series(guideColumn) : [], windowMs, end });
  drawRobustChart(handle.canvas, model, { unit: spec.unit });
  handle.summary.textContent = summaryText(info);
  handle.latest.textContent = latestText(model, spec.unit, labels);
  handle.legend.textContent = legendText(info, spec.label);
  handle.canvas.setAttribute('role', 'img');
  handle.canvas.setAttribute('aria-label', `${spec.title}. ${summaryText(info)}. ${handle.latest.textContent}`);
  return handle.group;
}
// Lab: pack layout from lab_robust() (see simulator/abi.cpp): RR block [0..19], HR block [20..39], then bypass, window ms, algorithm, baselines, threshold, bin ms.
export function labInfo(v, metric) {
  const o = metric === 'hr' ? packedFields : 0, n = i => (finite(v[o + i]) ? v[o + i] : null);
  const status = v[2 * packedFields] ? 'bypassed' : ['warming_up', 'warming_up', 'ok', 'stale', 'insufficient_coverage'][v[o + 11]] ?? 'warming_up';
  const base = metric === 'hr' ? v[2 * packedFields + 4] : v[2 * packedFields + 3];
  return { status, algorithm: ['rolling_mean', 'rolling_median', 'hampel'][v[2 * packedFields + 2]] ?? 'hampel', window_ms: v[2 * packedFields + 1], threshold: v[2 * packedFields + 5],
    bin_ms: v[2 * packedFields + 6] || null,
    observations: n(13) ?? 0, count: n(9) ?? 0, coverage: n(10), suspicious_total: n(14) ?? 0, selected: n(6), original: n(2), reference: n(7), mad: n(8),
    span_ms: n(16), partial: !!n(17), observation_hz: n(18), repeat_fraction: n(19),
    baseline: finite(base) ? { median: base } : null, bypassed: !!v[2 * packedFields] };
}
