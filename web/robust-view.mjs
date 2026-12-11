// Presentation for the robust RR/HR scalar pipeline. No signal processing lives here: every conditioned value, flag,
// reference and MAD is produced by the shared C++ core (core/robust.hpp) and drawn exactly as reported. Originals are
// always kept and drawn; a missing value is a gap, never zero.
const finite = Number.isFinite;
export const flags = { suspicious: 1, levelChange: 4, rapid: 8, outOfDomain: 16, outOfOrder: 32 };
export const algorithmNames = ['Rolling mean (comparison)', 'Rolling median', 'Hampel filter (median + MAD)'];
export const statusNames = ['bypassed', 'warming up', 'ok', 'stale', 'insufficient coverage'];
export const defaultVisibility = { original: true, selected: true, waveform: true, guide: true, markers: true, band: true,
  mean: false, median: false, hampel: false, baseline: true, external: true };
export const visibilityLabels = { original: 'Vendor original', selected: 'Conditioned (selected)', waveform: 'Waveform-derived RR', guide: 'Guide rate',
  markers: 'Suspicious markers', band: 'Reference ± MAD band', mean: 'Mean', median: 'Median', hampel: 'Hampel', baseline: 'Pre-guidance baseline', external: 'External HR (phone, original timestamps)' };
export const styles = {
  original: { color: '#8c9699', width: 1 }, selected: { color: '#1f9d4a', width: 3.2 },
  mean: { color: '#c28a1d', width: 1.6, dash: [5, 3] }, median: { color: '#2f78b7', width: 1.6, dash: [5, 3] }, hampel: { color: '#7b5aa6', width: 1.6, dash: [5, 3] },
  waveform: { color: '#2d6a8a', width: 1.6, dash: [7, 3] }, guide: { color: '#b4472f', width: 1.6, dash: [2, 3] },
  external: { color: '#d9822b', width: 1.6, dots: true }   // sparse measurements: drawn as points, never joined across gaps
};

// Record arrays arrive as [seq, t_ms, original, mean, median, hampel, reference, mad, flags, count, coverage].
export function record(a) {
  const [seq, t, original, mean, median, hampel, reference, mad, flag, count, coverage] = a;
  return { seq, t, original, mean, median, hampel, reference, mad, flags: flag, count, coverage };
}
// Lab packed block: seq, t, original, mean, median, hampel, selected, reference, mad, count, coverage, status, flags, observations, suspicious, levelChanges.
export function labRecord(v, offset = 0) {
  const n = i => (finite(v[offset + i]) ? v[offset + i] : null);
  return { seq: n(0), t: n(1), original: n(2), mean: n(3), median: n(4), hampel: n(5), reference: n(7), mad: n(8), flags: n(12) ?? 0, count: n(9), coverage: n(10) };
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
}

const selectedKey = name => /median/i.test(name) ? 'median' : /mean/i.test(name) ? 'mean' : 'hampel';
const derived = r => !(r.flags & (flags.outOfDomain | flags.outOfOrder));

// Everything the chart draws, derived from records only (pure and testable). `info` is the diag robust metric block.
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
    waveform: extras.waveform ?? [], guide: extras.guide ?? [], external: extras.external ?? [], baseline: finite(info.baseline?.median) ? info.baseline : null, visibility
  };
  const shown = [];
  for (const name of ['original', 'selected', 'mean', 'median', 'hampel', 'waveform', 'guide', 'external']) if (visibility[name]) shown.push(...model[name].map(p => p[1]));
  if (visibility.band) shown.push(...model.band.flatMap(b => [b.low, b.high]));
  const windowMs = extras.windowMs ?? 120000;
  const newest = Math.max(0, ...records.map(r => r.t).filter(finite), ...model.waveform.map(p => p[0]), ...model.guide.map(p => p[0]));
  const keep = ([t]) => t >= newest - windowMs;
  for (const name of ['original', 'selected', 'mean', 'median', 'hampel', 'waveform', 'guide', 'external']) model[name] = model[name].filter(keep);
  model.markers = model.markers.filter(m => m.t >= newest - windowMs);
  model.band = model.band.filter(b => b.t >= newest - windowMs);
  shown.length = 0;
  for (const name of ['original', 'selected', 'mean', 'median', 'hampel', 'waveform', 'guide', 'external']) if (visibility[name]) shown.push(...model[name].map(p => p[1]));
  if (visibility.band) shown.push(...model.band.flatMap(b => [b.low, b.high]));
  model.range = shown.length ? { low: Math.min(...shown), high: Math.max(...shown) } : null;
  model.times = [...model.original, ...model.selected, ...model.external].map(p => p[0]);
  return model;
}

// Visible algorithm name, window, observation count, coverage and quality status.
export function summaryText(info) {
  if (!info) return 'Robust pipeline: no data yet';
  const status = (info.status ?? 'warming_up').replaceAll('_', ' ');
  const name = { rolling_mean: algorithmNames[0], rolling_median: algorithmNames[1], hampel: algorithmNames[2] }[info.algorithm] ?? info.algorithm;
  const cov = finite(info.coverage) ? `${Math.round(info.coverage * 100)} %` : '—';
  return `${name} · window ${Math.round((info.window_ms ?? 0) / 1000)} s · ${info.count ?? 0} accepted / ${info.observations ?? 0} observed · ` +
    `coverage ${cov} · ${info.suspicious_total ?? 0} suspicious · status ${status}`;
}
export function legendText(info, metricLabel) {
  const ref = finite(info?.reference) ? `${info.reference.toFixed(1)} ± ${(4.5 * (info.mad ?? 0)).toFixed(1)}` : '—';
  return `Thin grey: ${metricLabel} vendor originals (always kept). Green: conditioned value (${info?.algorithm?.replaceAll('_', ' ') ?? 'hampel'}). ` +
    `Band: rolling observed reference (median of accepted samples, ${ref}) ± ${info?.threshold ?? 4.5}×scaled MAD — an observed reference, not a target. ` +
    `Red circles: suspicious originals; × : out-of-domain or no estimate (kept, not windowed).`;
}
export function conditionedText(info, digits = 1) {
  if (!info) return '—';
  if (info.status === 'bypassed') return 'bypassed';
  return finite(info.selected) ? `${info.selected.toFixed(digits)}` : (info.status ?? 'warming_up').replaceAll('_', ' ');
}

export function drawRobustChart(canvas, model, { unit = '', width = 800, height = 180 } = {}) {
  const ctx = canvas.getContext?.('2d');
  if (!ctx) return;
  canvas.width = width; canvas.height = height;
  ctx.fillStyle = '#fbfcfb'; ctx.fillRect(0, 0, width, height);
  const vis = model.visibility;
  const summary = { series: {}, markers: model.markers.length, band: vis.band ? model.band.length : 0 };
  for (const name of ['original', 'selected', 'mean', 'median', 'hampel', 'waveform', 'guide', 'external']) summary.series[name] = vis[name] ? model[name].length : 0;
  canvas.dataset.robust = JSON.stringify(summary);
  if (!model.range || model.times.length < 1) { ctx.fillStyle = '#263537'; ctx.font = '12px system-ui'; ctx.fillText('Waiting for readings', 330, 90); return; }
  const pad = Math.max(1, (model.range.high - model.range.low) * .12);
  const low = model.range.low - pad, high = model.range.high + pad;
  const start = Math.min(...model.times), end = Math.max(...model.times);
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
  if (vis.baseline && model.baseline) {
    ctx.strokeStyle = '#5b6b6e'; ctx.setLineDash([1, 4]); ctx.lineWidth = 1.2;
    ctx.beginPath(); ctx.moveTo(L, y(model.baseline.median)); ctx.lineTo(R, y(model.baseline.median)); ctx.stroke(); ctx.setLineDash([]);
  }
  const stroke = name => {
    const s = styles[name];
    if (!vis[name] || model[name].length < 1) return;
    ctx.strokeStyle = s.color; ctx.fillStyle = s.color; ctx.lineWidth = s.width; ctx.setLineDash(s.dash ?? []);
    if (s.dots) { for (const [t, v] of model[name]) { ctx.beginPath(); ctx.arc(x(t), y(v), 3.6, 0, 6.3); ctx.fill(); } return; }
    ctx.beginPath();
    model[name].forEach(([t, v], i) => i && t - model[name][i - 1][0] <= 5000 ? ctx.lineTo(x(t), y(v)) : ctx.moveTo(x(t), y(v)));   // gaps stay gaps
    ctx.stroke(); ctx.setLineDash([]);
    if (model[name].length === 1) { ctx.beginPath(); ctx.arc(x(model[name][0][0]), y(model[name][0][1]), 2.5, 0, 6.3); ctx.fill(); }
  };
  for (const name of ['guide', 'waveform', 'original', 'mean', 'median', 'hampel', 'selected', 'external']) stroke(name);   // selected is on top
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
}

// Builds (once) a titled chart with series visibility controls, a summary line and a legend; returns update(model, info, label).
export function mountRobustChart(host, { id, title, unit, visibility, labels = visibilityLabels, showExternal = false }) {
  let group = host.querySelector('#' + id);
  if (group && !group.classList.contains('robust-chart')) { group.remove(); group = null; }
  if (!group) {
    group = Object.assign(document.createElement('div'), { id, className: 'robust-chart' });
    const canvas = Object.assign(document.createElement('canvas'), { className: 'chart' });
    const summary = Object.assign(document.createElement('p'), { className: 'robust-summary' });
    const legend = Object.assign(document.createElement('p'), { className: 'legend' });
    const controls = Object.assign(document.createElement('div'), { className: 'robust-controls' });
    controls.setAttribute('role', 'group'); controls.setAttribute('aria-label', `${title} series visibility`);
    for (const name of Object.keys(visibilityLabels)) {
      if (name === 'external' && !showExternal) continue;   // only the dashboard HR chart has an external source
      const label = document.createElement('label'), box = document.createElement('input');
      box.type = 'checkbox'; box.dataset.series = name; box.checked = !!visibility[name];
      box.addEventListener('change', () => { visibility[name] = box.checked; group.dispatchEvent(new CustomEvent('robustvisibility', { bubbles: true })); });
      label.append(box, ' ' + (labels[name] ?? visibilityLabels[name]));
      controls.append(label);
    }
    group.append(Object.assign(document.createElement('h3'), { textContent: title }), summary, canvas, legend, controls);
    host.append(group);
  }
  return { group, canvas: group.querySelector('canvas'), summary: group.querySelector('.robust-summary'), legend: group.querySelector('.legend'), unit };
}

export const robustSpecs = {
  rr: { id: 'chart-rr', title: 'Respiratory rate — vendor originals and conditioned value', unit: ' /min', label: 'RR', labels: {} },
  hr: { id: 'chart-hr', title: 'Heart rate — vendor originals and conditioned value', unit: ' bpm', label: 'HR', labels: { waveform: 'BLE HRS (comparison)', external: 'External HR (phone, original timestamps; sparse points)', guide: 'Guide rate (not used for HR)' } }
};
// Shared by the dashboard and the Virtual Lab: renders one metric chart from the history and the latest block.
export function renderRobustChart(host, metric, { history, info, visibility, rows = [], waveformColumn = null, guideColumn = null, external = null }) {
  const spec = robustSpecs[metric];
  const handle = mountRobustChart(host, { ...spec, visibility, showExternal: metric === 'hr' && external !== null, labels: { ...visibilityLabels, ...spec.labels } });
  const series = column => column === null ? [] : rows.map(r => [r[0], r[column]]).filter(([, v]) => finite(v));
  const model = chartModel(history[metric], info, visibility, { waveform: series(waveformColumn), guide: metric === 'rr' ? series(guideColumn) : [], external: metric === 'hr' && external ? external.map(([t, v]) => [t, v]) : [] });
  drawRobustChart(handle.canvas, model, { unit: spec.unit });
  handle.summary.textContent = summaryText(info);
  handle.legend.textContent = legendText(info, spec.label);
  handle.canvas.setAttribute('role', 'img');
  handle.canvas.setAttribute('aria-label', `${spec.title}. ${summaryText(info)}`);
  return handle.group;
}
// Lab: pack layout from lab_robust() (see simulator/abi.cpp): RR block [0..15], HR block [16..31], then bypass, window ms, algorithm, baselines, threshold.
export function labInfo(v, metric) {
  const o = metric === 'hr' ? 16 : 0, n = i => (finite(v[o + i]) ? v[o + i] : null);
  const status = v[2 * 16] ? 'bypassed' : ['warming_up', 'warming_up', 'ok', 'stale', 'insufficient_coverage'][v[o + 11]] ?? 'warming_up';
  const base = metric === 'hr' ? v[2 * 16 + 4] : v[2 * 16 + 3];
  return { status, algorithm: ['rolling_mean', 'rolling_median', 'hampel'][v[2 * 16 + 2]] ?? 'hampel', window_ms: v[2 * 16 + 1], threshold: v[2 * 16 + 5],
    observations: n(13) ?? 0, count: n(9) ?? 0, coverage: n(10), suspicious_total: n(14) ?? 0, selected: n(6), original: n(2), reference: n(7), mad: n(8),
    baseline: finite(base) ? { median: base } : null, bypassed: !!v[2 * 16] };
}
