import { RobustHistory, conditionedText, defaultVisibility, summaryText } from './robust-view.mjs';
import { acquisitionLines, compactDiagnostics, drawLedCurve, guidanceText, hexOk, mainChartIds, secondaryChartIds, duration, firmwareText, ledLines, ledText, powerLines, renderCharts, sessionElapsed, sessionLines, signalLabels, standaloneText, swatches } from './device-view.mjs';
import { counterLines, externalHeartRate, externalHeartText, observationRows, serviceText } from './ingest-view.mjs';
import { csv, modes, qualities, readSession, reasons, samples, show, summarize, validate } from './report.mjs';
let diagRows = [];
let ingestState = null, externalPoints = [];
const robustHistory = new RobustHistory(), robustVisibility = { ...defaultVisibility };
export const $ = id => document.getElementById(id);
export function node(tag, text = '') {
  const el = document.createElement(tag);
  el.textContent = text;
  return el;
}
export function download(name, text, type = 'application/json') {
  const url = URL.createObjectURL(new Blob([text], { type }));
  const link = node('a');
  link.href = url;
  link.download = name;
  link.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}
let lastLive = null;
export function live(row, previous, diag = null) {
  lastLive = { row, rows: previous, diag };
  $('state').textContent = modes[row[1]] ?? 'Unknown';
  if (row[2]) $('reason').textContent = reasons[row[2]];
  if ($('light')) $('light').style.backgroundColor = `rgb(${row.slice(14, 17).join(' ')})`;
  const elapsed = diag ? sessionElapsed(diag, row[0]) : null;
  const total = diag?.session?.duration_ms;
  const continuous = diag?.session?.active && diag.session.continuous;
  const remaining = continuous ? 'Continuous' : diag?.session?.active && Number.isFinite(elapsed) && total ? Math.max(0, total - elapsed) : null;
  const values = [
    ['Guide breaths/min', show(row[3])], ['Estimated breaths/min', row.length === 40 ? show(row[38]) : show(row[6])],
    ['Radar breaths/min (original)', show(row[6])], ['Conditioned breaths/min', diag?.robust ? conditionedText(diag.robust.rr) : '—'],
    ['Radar HR (original)', show(row[8], 0)], ['Conditioned HR', diag?.robust ? conditionedText(diag.robust.hr, 0) : '—'], ['BLE HR', show(row[9], 0)], ...(document.body.dataset.mode === 'device' ? [['External HR (phone)', externalHeartText(ingestState)]] : []),
    ['HR difference', Number.isFinite(row[8]) && Number.isFinite(row[9]) ? show(row[9] - row[8], 0) : '—'],
    ['Elapsed', diag ? duration(elapsed) : show(row[0] / 1000) + ' s'], ['Remaining', remaining === null ? '—' : typeof remaining === 'string' ? remaining : duration(remaining)],
    ['Phase quality', qualities[row[20]]], ['BLE quality', qualities[row[21]]]
  ];
  if (row.length === 40) values.push(['Presence', ['Unknown', 'Present', 'Absent'][row[30]]],
    ['Radar rate quality', qualities[row[28]]], ['Lux', show(row[31], 0)],
    ['Dropped / raw', `${row[32]} / ${row[33]}`], ['Malformed / gaps', `${row[34]} / ${row[35]}`],
    ['Radar revision', row[39] ? row[39].toString(16) : '—']);
  $('stats').replaceChildren(...values.map(([label, value]) => {
    const div = node('div');
    div.append(node('span', label), node('strong', value ?? '—'));
    return div;
  }));
  if (row.length === 40 && document.body.dataset.mode === 'device') {
    renderCharts($('plots-main'), previous, { diag: diagRows, robust: diag?.robust ? { history: robustHistory, info: diag.robust, visibility: robustVisibility } : null, external: externalPoints }, mainChartIds);
    renderCharts($('plots-secondary'), previous, { diag: diagRows }, secondaryChartIds);
  }
  else plots($('plots'), previous);
}

const colors = ['#246c51', '#306d9c', '#c15037'];
function chart(rows, columns, title, maxGap) {
  const group = node('div');
  group.append(node('h3', title));
  const canvas = node('canvas');
  canvas.className = 'chart';
  canvas.setAttribute('aria-label', title);
  canvas.setAttribute('role', 'img');
  canvas.width = 820;
  canvas.height = 165;
  const context = canvas.getContext('2d');
  const values = rows.flatMap(row => columns.map(([column]) => row[column]).filter(Number.isFinite));
  if (rows.length > 1 && values.length) {
    const low = values.reduce((a, b) => Math.min(a, b)), high = values.reduce((a, b) => Math.max(a, b));
    const start = rows[0][0], end = rows.at(-1)[0];
    const x = t => 40 + 770 * (t - start) / Math.max(1, end - start);
    const y = v => 133 - 112 * (v - low) / Math.max(.01, high - low);
    context.fillStyle = '#f2f8f5';
    context.fillRect(0, 0, 820, 165);
    for (const row of rows) {
      if (!row[18]) continue;
      context.fillStyle = ['#dde6e4', '#e1efe9', '#efe8d6'][row[19]] ?? '#dde6e4';
      context.fillRect(x(row[0]), 10, Math.max(2, 770 / rows.length), 127);
    }
    context.fillStyle = '#263537';
    context.fillText(show(high), 3, 23);
    context.fillText(show(low), 3, 133);
    context.fillText('0 s', 40, 151);
    context.fillText(`${show((end - start) / 1000, 0)} s`, 768, 151);
    for (const [[column], i] of columns.map((column, i) => [column, i])) {
      context.beginPath();
      context.strokeStyle = colors[i];
      context.lineWidth = 1.9;
      let last = null;
      for (const row of rows) {
        if (!Number.isFinite(row[column])) { last = null; continue; }
        if (last === null || row[0] - last > maxGap) context.moveTo(x(row[0]), y(row[column]));
        else context.lineTo(x(row[0]), y(row[column]));
        last = row[0];
      }
      context.stroke();
    }
  }
  group.append(canvas, node('p', columns.map(([, label]) => label).join(' · ')));
  return group;
}

function plots(target, rows, maxGap = 1300, report = false) {
  if (!target) return;
  const group = [
    chart(rows, [[6, 'Measured respiration (breaths/min)'], [3, 'Guide']], 'Respiration', maxGap),
    chart(rows, [[8, 'Radar (bpm)'], [9, 'BLE HRS']], 'Heart rate by source', maxGap),
    chart(rows, [[7, 'Calibrated respiratory phase'], [4, 'Guide phase (rad)']], 'Phase', maxGap)
  ];
  if (!report) group.push(chart(rows, [[10, 'Raw vendor or synthetic displacement'],
    [11, 'Filtered displacement']], 'Radar waveform', maxGap));
  else group.push(chart(rows, [[1, 'Controller mode index'], [13, 'Brightness']], 'Guide timeline', maxGap));
  target.replaceChildren(...group);
}

const pct = n => Number.isFinite(n) ? `${show(100 * n, 0)}%` : '—';
export function reportPanel(syntheticOnly, onAvailability = () => {}) {
  const root = $('report');
  const controls = $('report-controls');
  const body = $('report-body');
  controls.className = 'row no-print';
  let current;
  const save = (label, action) => {
    const button = node('button', label);
    button.disabled = true;
    button.onclick = () => action(current);
    controls.append(button);
    return button;
  };
  const buttons = [
    save('Print / PDF', () => window.print()),
    save('CSV', session => download(`${session.session_id}.csv`, csv(session), 'text/csv')),
    save('JSON', session => download(`${session.session_id}.json`, JSON.stringify({ ...session, report: summarize(session) }))),
    save('NDJSON', session => {
      const { rows, ...metadata } = session;
      download(`${session.session_id}.ndjson`, [metadata, ...samples(session)].map(x => JSON.stringify(x)).join('\n') + '\n',
        'application/x-ndjson');
    }),
    save('Clear report', () => {
      current = null;
      body.replaceChildren();
      onAvailability(false);
      for (const button of buttons) button.disabled = true;
    })
  ];
  const file = node('input');
  file.type = 'file';
  file.accept = '.json,application/json';
  const label = node('label', 'Import session ');
  label.append(file);
  controls.append(label);
  const status = node('p');
  status.setAttribute('role', 'status');
  controls.after(status);
  file.onchange = async () => {
    try {
      if (!file.files[0] || file.files[0].size > 3500000) throw new Error('File is missing or too large');
      render(JSON.parse(await file.files[0].text()));
      status.textContent = 'Imported locally.';
    } catch (error) { status.textContent = error.message; }
    file.value = '';
  };
  function render(session) {
    if (!root) return;
    current = validate(session, syntheticOnly);
    onAvailability(true);
    root.hidden = false;
    for (const button of buttons) button.disabled = false;
    const result = summarize(current);
    const summary = node('p', `${session.simulated ? 'Synthetic' : 'Device'} · ${session.session_id} · ${session.protocol_id} v${session.protocol_version} · ${session.build_id} · ${reasons[session.termination_reason] ?? session.termination_reason}`);
    const details = node('p', `Monotonic start ${session.start_monotonic_ms} ms · end ${session.end_ms ?? 'interrupted'} · ${session.time_quality} · dropped ${session.dropped ?? 0} · raw dropped ${session.raw_dropped ?? 0} · storage errors ${session.storage_errors ?? 0}`);
    const table = node('table');
    const columns = ['Stage', 'Duration (s)', 'Respiration', 'Radar HR', 'BLE HR', 'Phase coverage'];
    const tr = node('tr');
    tr.append(...columns.map(text => node('th', text)));
    table.append(node('thead'));
    table.tHead.append(tr);
    const tbody = table.createTBody();
    result.stages.forEach((stage, i) => {
      const row = tbody.insertRow();
      const metrics = [stage.respiration, stage.radar_hr, stage.ble_hr];
      row.append(node('th', ['Before', 'During', 'After'][i]), node('td', show(stage.duration_ms / 1000, 0)),
        ...metrics.map(m => {
          const cell = node('td', `${show(m.median)} · ${pct(m.coverage)}`);
          if (m.reason) cell.title = m.reason;
          return cell;
        }), node('td', pct(stage.phase.coverage)));
    });
    const scrolling = node('div');
    scrolling.className = 'table';
    scrolling.append(table);
    const kpis = node('ul');
    const lines = [
      `After − before respiration: ${show(result.changes.respiration.delta)} breaths/min (${pct((result.changes.respiration.percent ?? NaN) / 100)})`,
      `After − before HR: radar ${show(result.changes.radar_hr.delta)} bpm, BLE ${show(result.changes.ble_hr.delta)} bpm`,
      `Synchronization MAE: ${show(result.synchronization_mae)} breaths/min · phase lock: ${pct(result.phase_lock)}`,
      `Regularity CV: ${pct(result.regularity_cv)} over ${result.regularity_cycles} cycles`,
      `Time to sustained target: ${result.target_censored ? 'unavailable / censored' : show(result.target_time_ms / 1000) + ' s'}`,
      `Autonomous retention: ${pct(result.autonomous_retention)} · post coverage: ${pct(result.stages[2].respiration.coverage)}`,
      `Recovery: ${result.episodes.map(e => show(e.duration_ms / 1000) + ' s' + (e.censored ? ' censored' : '')).join(', ') || 'No fallback episodes'}`,
      `Mode fractions: ${Object.entries(result.fractions).filter(([, n]) => n > 0).map(([name, n]) => name + ' ' + pct(n)).join(' · ') || '—'}`,
      `Comfort: ${session.comfort_before ?? '—'} / ${session.comfort_after ?? '—'} · HRV unavailable`
    ];
    kpis.append(...lines.map(text => node('li', text)));
    const charts = node('div');
    plots(charts, session.rows, session.simulated ? 120 : 1100, true);
    const events = node('details');
    events.append(node('summary', `Controller events (${result.events.length})`));
    const list = node('ul');
    list.append(...result.events.map(e => node('li', `${show((e.timestamp_ms - session.start_monotonic_ms) / 1000)} s · ${e.state_from} → ${e.state_to} · ${e.reason_code} · ${show(e.old_target)} → ${show(e.new_target)} · ${e.quality}`)));
    events.append(list);
    if (syntheticOnly) {
      const help = node('details');
      help.className = 'report-help';
      help.append(node('summary', 'How to read the report'),
        node('p', 'Before, During and After refer to the baseline, guidance and observation windows. Rate and heart-rate values are typical readings within a window. Coverage is the share with usable readings. A dash means unavailable.'),
        node('p', 'After minus before is a difference between windows. Synchronization error is the average gap between measured and guide breathing, in breaths/min. Phase lock counts how often breaths and the light were aligned. Regularity describes variation in cycle length.'),
        node('p', 'Time to target needs a sustained measured rate near the test endpoint. Censored means the run ended before it could be confirmed. Retention is time near that endpoint after guidance. Recovery is time from fallback to verified alignment.'),
        node('p', 'Mode fractions divide session time among controller states. Comfort is entered by a participant when available. Heart rate variability (HRV) requires validated beat intervals and is unavailable here. The controller event list records transitions and their reasons.'));
      charts.prepend(help);
    }
    body.replaceChildren(summary, details, scrolling, kpis, charts, events,
      node('p', 'Descriptive observations only. Gaps and unavailable estimates are shown as missing. Compare sessions only under matching protocol, posture and source.'));
  }
  return render;
}

if (document.body.dataset.mode === 'device') {
  let token = '';
  let reading = false;
  let updates = 0, ingestTick = 0;
  let liveRows = [];
  const render = reportPanel(false);
  const showError = error => { $('message').textContent = error.message; };
  const robustRender = () => { if (lastLive) live(lastLive.row, lastLive.rows, lastLive.diag); };
  document.addEventListener('robustvisibility', robustRender);
  async function api(path, data) {
    const headers = { Authorization: 'Bearer ' + token };
    if (data) headers['X-BreatheSense'] = '1';
    const result = await fetch('/api/v1/' + path, { headers, cache: 'no-store', signal: AbortSignal.timeout(4500),
      method: data ? 'POST' : 'GET', body: data ? new URLSearchParams(data) : undefined });
    if (!result.ok) throw new Error(`Device response ${result.status}`);
    return result;
  }
  async function readIngest() {
    try {
      ingestState = await (await api('ingest')).json();
      externalPoints = externalHeartRate(ingestState);
      $('ingest-status').textContent = serviceText(ingestState);
      const service = ingestState.service;
      $('ingest-passkey').textContent = service?.enrolling && service.passkey ? `Enter this code on the iPhone when asked: ${service.passkey}` : '';
      $('ingest-counters').replaceChildren(...counterLines(ingestState).map(([label, value]) => {
        const div = node('div');
        div.append(node('span', label), node('strong', value));
        return div;
      }));
      const rows = observationRows(ingestState);
      $('ingest-table').replaceChildren(...rows.map(r => {
        const entry = node('div');
        entry.className = 'obs';
        entry.append(node('strong', `${r.metric} ${r.value} · ${r.cls}`));
        for (const line of [`Measured ${r.measured}`, `Timing ${r.timing} · source ${r.source}`, `Phone received ${r.phoneReceived} · ${r.age} · device ${r.device}`]) entry.append(node('small', line));
        return entry;
      }));
      $('ingest-empty').hidden = rows.length > 0;
    } catch { ingestState = null; externalPoints = []; $('ingest-status').textContent = 'Ingestion status unavailable.'; }
  }
  async function update() {
    if (!token || reading) return;
    reading = true;
    try {
      const data = await (await api('events')).text();
      const row = JSON.parse(data.slice(6));
      liveRows.push(row);
      liveRows = liveRows.slice(-120);
      live(row, liveRows, diag);
      {
        try { const next = await (await api('diag')).json(); if (next?.radar) {
            diag = next;
            robustHistory.ingestDiag(next.robust);
            const phase = next.radar.estimate?.phase?.value;
            diagRows.push([next.now_ms, Number.isFinite(phase) ? phase : NaN]);
            diagRows = diagRows.slice(-120);
          } } catch { /* older firmware or fixture: keep last */ }
      }
      if (ingestTick++ % 3 === 0) await readIngest();
      renderDiag(row[0]);
      if ($('tech-led').open) api('ledcurve').then(r => r.json()).then(curve => drawLedCurve($('led-curve'), curve)).catch(() => {});
      if (updates % 30 === 0) api('standalone').then(standaloneShow).catch(() => {});   // policy state, refreshed every ~30 reads
      if (updates++ % 3 === 0) await discover();
    } catch (error) { showError(error); }
    finally { reading = false; }
  }
  let diag = null;
  function renderDiag(rowNow) {
    if (!diag?.radar) return;
    const [title, why] = signalLabels[diag.radar.signal] ?? [String(diag.radar.signal), ''];
    $('acq').textContent = `${title}${diag.radar.acquisition_good ? ' · signal acquired (green only means acquisition quality)' : ''}`;
    $('acq-why').textContent = why;
    const elapsed = sessionElapsed(diag, rowNow);
    $('session-info').textContent = `${diag.session.active ? 'Session active' : 'No active session'} · session elapsed ${duration(elapsed)} · device uptime ${duration(diag.session.uptime_ms)}` +
      (!diag.session.active && diag.session.terminated_at_ms ? ` · last ended: ${reasons[diag.session.termination_reason] ?? 'unknown'}` : '');
    $('led-text').textContent = ledText(diag.led);
    for (const [id, lines] of [['session-detail', sessionLines(diag, rowNow)], ['led-detail', ledLines(diag)], ['power-detail', powerLines(diag)]]) {
      $(id).replaceChildren(...lines.map(([label, value]) => {
        const div = node('div');
        div.append(node('span', label), node('strong', value));
        return div;
      }));
    }
    $('guidance-text').textContent = guidanceText(diag);
    const g = diag.led?.guidance;
    if (hexOk(g?.white)) $('swatch-white').style.backgroundColor = g.white;
    if (hexOk(g?.green)) $('swatch-green').style.backgroundColor = g.green;
    $('acq-detail').replaceChildren(...acquisitionLines(diag).map(([label, value]) => {
      const div = node('div');
      div.append(node('span', label), node('strong', value));
      return div;
    }));
    const sw = swatches(diag.led);
    $('led-literal').style.backgroundColor = sw.literal;
    $('led-hue').style.backgroundColor = sw.hue;
    $('firmware').textContent = firmwareText(diag.firmware_report);
    if (diag.robust) {
      const r = diag.robust;
      $('robust-info').textContent = `${r.bypassed ? 'Bypassed (diagnostic)' : 'Active'} · RR: ${summaryText(r.rr)} · HR: ${summaryText(r.hr)}`;
      $('robust-toggle').textContent = r.bypassed ? 'Enable conditioning' : 'Bypass conditioning';
      $('robust-toggle').setAttribute('aria-pressed', String(!!r.bypassed));
      $('robust-detail').replaceChildren(...[['Pipeline cost', `${r.cost_us.last} µs last · ${r.cost_us.max} µs max per control pass`],
        ['RR suspicious / out of domain / out of order', `${r.rr.suspicious_total} / ${r.rr.out_of_domain_total} / ${r.rr.out_of_order_total}`],
        ['HR suspicious / out of domain / out of order', `${r.hr.suspicious_total} / ${r.hr.out_of_domain_total} / ${r.hr.out_of_order_total}`],
        ['RR level changes accepted', String(r.rr.level_changes)], ['HR level changes accepted', String(r.hr.level_changes)],
        ['RR reference (observed, rolling)', `${show(r.rr.reference)} · scaled MAD ${show(r.rr.mad, 2)}`], ['HR reference (observed, rolling)', `${show(r.hr.reference)} · scaled MAD ${show(r.hr.mad, 2)}`],
        ['Pre-guidance baseline RR / HR', `${r.rr.baseline.established ? show(r.rr.baseline.median) : 'none (not required)'} / ${r.hr.baseline.established ? show(r.hr.baseline.median) : 'none (not required)'}`]
      ].map(([label, value]) => { const div = node('div'); div.append(node('span', label), node('strong', value)); return div; }));
    }
    $('diag-list').replaceChildren(...compactDiagnostics(diag).map(([label, value]) => {
      const div = node('div');
      div.append(node('span', label), node('strong', value));
      return div;
    }));
  }
  async function history() {
    const list = await (await api('history')).json();
    $('sessions').replaceChildren(...list.map(id => node('option', id)));
  }
  async function discover() {
    if (!token) return;
    const info = await (await api('ble')).json();
    $('ble-status').textContent = `${info.status} · malformed packets ${info.malformed}`;
    const selected = $('candidates').value;
    $('candidates').replaceChildren(...info.candidates.map(s => {
      const option = node('option', `#${s.id} ${s.label}${s.advertisesHrs ? ' · HRS advertised' : ''}`);
      option.value = s.id;
      return option;
    }));
    if ([...$('candidates').options].some(s => s.value === selected)) $('candidates').value = selected;
    $('connect').disabled = info.status === 'scanning' || !info.candidates.length;
  }
  $('login').onsubmit = async event => {
    event.preventDefault();
    token = $('code').value.trim();
    try {
      await api('meta');
      $('code').value = '';
      $('onboarding').hidden = true;
      for (const id of ['care', 'lab', 'ingest', 'history', 'report']) $(id).hidden = false;
      await history();
    } catch (error) {
      token = '';
      $('login-status').textContent = error.message;
    }
  };
  $('start-form').onsubmit = event => {
    event.preventDefault();
    const data = { pace: $('pace').value };
    for (const id of ['consent', 'record', 'raw', 'evaluation']) data[id] = +$(id).checked;
    data.longExhale = +$('long-exhale').checked;
    if ($('ceiling').value) data.ceiling = $('ceiling').value;
    if ($('minimum').value) data.minimum = $('minimum').value;
    data.dither = $('dither').checked ? '1' : '0';   // laboratory A/B only, default off
    api('start', data).then(() => {
      $('consent').checked = $('record').checked = $('raw').checked = false;
      $('message').textContent = 'Start accepted.';
    }).catch(showError);
  };
  for (const id of ['stop', 'stop2']) $(id).onclick = () => api('stop', {}).catch(showError);
  const standaloneShow = async response => { $('sa-status').textContent = standaloneText(await response.json()); };
  $('sa-enable').onclick = () => api('standalone', { pace: $('sa-pace').value, consent: $('sa-consent').checked ? '1' : '0', risk: $('sa-risk').checked ? '1' : '0' })
    .then(standaloneShow).catch(showError);
  $('sa-disable').onclick = () => api('standalone/disable', {}).then(standaloneShow).catch(showError);
  $('sa-default').onclick = () => api('standalone/default', {}).then(standaloneShow).catch(showError);
  $('robust-toggle').onclick = () => api('robust', { mode: diag?.robust?.bypassed ? 'on' : 'off' }).catch(showError);
  $('discomfort').onclick = () => api('stop', { discomfort: 1 }).catch(showError);
  $('scan').onclick = () => api('ble', { command: 'scan' }).then(discover).catch(showError);
  $('forget').onclick = () => api('ble', { command: 'forget' }).then(discover).catch(showError);
  $('connect').onclick = () => api('ble', { command: 'select', candidate: $('candidates').value,
    subject: +$('subject').checked }).then(() => { $('subject').checked = false; return discover(); }).catch(showError);
  for (const [id, command] of [['ingest-enroll', 'enroll'], ['ingest-cancel', 'cancel'], ['ingest-forget', 'forget']]) {
    $(id).onclick = () => {
      if (command === 'forget' && !window.confirm('Forget the enrolled phone? It must be enrolled again.')) return;
      api('ingest', { command }).then(readIngest).catch(showError);
    };
  }
  $('refresh').onclick = () => history().catch(showError);
  const path = () => 'session?id=' + encodeURIComponent($('sessions').value);
  $('open-session').onclick = () => api(path()).then(r => r.text()).then(readSession).then(render).catch(showError);
  for (const kind of ['raw', 'hrs']) $([kind, 'export'].join('-')).onclick = () =>
    api(path() + '&kind=' + kind).then(r => r.text()).then(text =>
      download(`${$('sessions').value}.${kind}.ndjson`, text, 'application/x-ndjson')).catch(showError);
  $('delete').onclick = () => {
    if (!$('sessions').value || !window.confirm('Delete this device session and its captures?')) return;
    api('delete', { id: $('sessions').value }).then(history).catch(showError);
  };
  setInterval(update, 600);
}
