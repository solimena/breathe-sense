// Presentation for externally ingested physiological observations (docs/architecture/BLE_INGEST_V1.md).
// No physiology is computed here and nothing is invented: every value, timestamp and classification is drawn exactly as
// the firmware stored it. Original measurement timestamps (UTC, from the source) are always shown; the position of a point on
// the device timeline is derived from receive time and is labelled as an estimate.
const finite = Number.isFinite;
export const unitText = { bpm: 'bpm', ms: 'ms', percent: '%', per_min: '/min', code: '' };
export const metricText = { hr: 'Heart rate', sdnn: 'HRV (SDNN)', spo2: 'SpO₂', resp: 'Respiratory rate', ecg_hr: 'ECG mean HR', ecg_class: 'ECG classification', beats: 'Heartbeat series (beats in chunk)' };
export const classText = { live: 'live', intermittent: 'intermittent', historical: 'historical' };
export const liveMs = 30000;

export const isoUtc = ms => finite(ms) ? new Date(ms).toISOString().replace('.000Z', 'Z') : '—';
// Age of a measurement at the moment the phone sent it, in the phone's own clock domain (needs no clock synchronisation).
export const sendAge = o => (o.tx - (o.t0 + o.d)) / 1000;
// Estimated device-timeline position of the measurement end: receive time minus the phone-side age. Receive-based, not synchronised.
export const deviceTime = o => o.esp - Math.max(0, o.tx - (o.t0 + o.d));

// Points for the HR chart on the device timeline. Historical observations are never placed on the live timeline.
export function externalHeartRate(state) {
  const obs = state?.ingest?.obs ?? [];
  return obs.filter(o => o.m === 'hr' && o.cls !== 'historical').map(o => [deviceTime(o), o.v, o]).sort((a, b) => a[0] - b[0]);
}
// Stats-card text. Never claims "live" for a sample older than the live window, and says "waiting" when nothing arrived.
export function externalHeartText(state) {
  if (!state?.ingest) return 'waiting';
  const hr = (state.ingest.obs ?? []).filter(o => o.m === 'hr');
  if (!hr.length) return state.service?.connected ? 'waiting for first sample' : 'waiting';
  const last = hr.reduce((a, b) => (b.n > a.n ? b : a));
  const since = (state.ingest.now - last.esp) / 1000;
  const label = last.cls === 'historical' ? 'historical' : since * 1000 <= liveMs && last.cls === 'live' ? 'live' : last.cls === 'live' ? 'last value' : last.cls;
  return `${last.v.toFixed(0)} bpm · ${label} · measured ${isoUtc(last.t0 + last.d)} · received ${since.toFixed(0)} s ago`;
}
export function serviceText(state) {
  const s = state?.service;
  if (!s) return 'Ingestion status unavailable (older firmware or fixture).';
  const bits = [s.enrolling ? `enrollment open (${Math.ceil(s.enroll_left_ms / 1000)} s left)` : s.enabled ? 'enrolled · reconnecting automatically' : s.started ? 'service ready, no phone enrolled' : 'off (nothing advertised)'];
  if (s.connected) bits.push(s.encrypted ? 'phone connected (encrypted, bonded)' : 'phone connecting (not yet authenticated)');
  if (s.lockout_ms) bits.push(`pairing locked for ${Math.ceil(s.lockout_ms / 1000)} s after repeated failures`);
  return bits.join(' · ');
}
// Completeness of the stored heartbeat series: missing chunks and truncation are stated, never hidden.
export function seriesText(series = []) {
  if (!series.length) return 'none received';
  return series.map(r => `${r.stored} beats stored, ${r.complete ? 'complete' : 'incomplete'}${r.truncated ? `, truncated (${r.not_stored} beats not stored)` : ''}${r.complete ? '' : `, chunks ${r.mask.toString(2).split('').reverse().map((b, i) => (b === '1' ? i : null)).filter(x => x !== null).join('/') || 'none'} of ${r.total}`} · ${r.cls}`).join(' | ');
}
export function counterLines(state) {
  const c = state?.ingest?.counters;
  if (!c) return [];
  const rejected = Object.entries(c.rejected).filter(([, n]) => n).map(([k, n]) => `${k} ${n}`).join(', ') || 'none';
  return [['Frames / accepted', `${c.frames} / ${c.accepted}`], ['Duplicates / reclassified', `${c.duplicates} / ${c.reclassified}`],
    ['Rejected', rejected], ['Heartbeat chunks / beats', `${c.chunks} / ${c.beats}`],
    ['Heartbeat series', seriesText(state.ingest.series)],
    ['Per metric', Object.entries(c.metrics).filter(([, n]) => n).map(([k, n]) => `${k} ${n}`).join(', ') || 'none received'],
    ['Peers rejected / pairings', `${state.service?.rejected_peers ?? '—'} / ${state.service?.pairings ?? '—'}`], ['Notify failures', String(state.service?.notify_failures ?? '—')]];
}
// Newest first; the original measurement timestamp is the first column.
export function observationRows(state) {
  return [...(state?.ingest?.obs ?? [])].sort((a, b) => b.n - a.n).map(o => ({
    measured: isoUtc(o.t0) + (o.d ? ` (+${(o.d / 1000).toFixed(0)} s)` : ''),
    metric: metricText[o.m] ?? o.m,
    value: o.m === 'beats' ? String(o.v) : `${o.v.toFixed(o.m === 'sdnn' ? 1 : 0)} ${unitText[o.u] ?? ''}`.trim(),
    cls: o.cls === o.decl ? classText[o.cls] : `${classText[o.cls]} (declared ${o.decl})`,
    timing: o.tq, source: `${o.sk} ${o.src}`, phoneReceived: isoUtc(o.rx), age: `${sendAge(o).toFixed(1)} s at send`, device: `${(o.esp / 1000).toFixed(1)} s uptime`
  }));
}
