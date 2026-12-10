import createEngine from './breathe-lab.mjs';
import { $, download, node, reportPanel } from './app.mjs';
import { qualities, reasons, show } from './report.mjs';
import { LabObservation } from './lab-observation.mjs';
import { scenarios, scenarioFrame, scenarioHelp, scriptedState } from './scenarios.mjs';
import { RobustHistory, defaultVisibility, labInfo, labRecord, packedFields, renderRobustChart } from './robust-view.mjs';
import { advanceClock, cycleTiming, drawSignal, lightFrame, stepMs } from './lab-view.mjs';

const states = ['Idle', 'Baseline', 'Fixed pace', 'Finding rhythm', 'Adjusting pace', 'Holding pace',
  'Fixed pace during signal loss', 'Checking recovered signal', 'Observation'];
const settings = [
  ['rate', 'Spontaneous rate', 'number', 4, 35, .5, 14, '4–35 breaths/min. The simulated person’s own rhythm.'],
  ['heart', 'Heart rate', 'number', 20, 250, 1, 75, '20–250 bpm. A simulated heart rate independent of the guide.'],
  ['lag', 'Following delay', 'number', .2, 60, .1, 8, '0.2–60 seconds. How gradually the simulated person follows a change.'],
  ['motion', 'Movement', 'range', 0, 1, .01, 0, '0–1 relative amount. Adds movement interference to the signal.'],
  ['noise', 'Noise', 'range', 0, .5, .005, .015, '0–0.5 relative amount. Adds random variation.'],
  ['drift', 'Drift', 'range', 0, .3, .005, .02, '0–0.3 relative change per second. Moves the signal baseline.'],
  ['lux', 'Room light', 'number', 0, 20000, 1, 40, '0–20,000 lux. The engine uses room brightness to limit drive.'],
  ['follows', 'Follows guide', 'checkbox', true, 'Lets the model gradually follow the light.'],
  ['quality', 'Usable signal', 'checkbox', true, 'Allows the estimator to consider the simulated signal.'],
  ['drop', 'Dropout', 'checkbox', false, 'Temporarily removes radar displacement and the breathing estimate.'],
  ['invert', 'Invert phase', 'checkbox', false, 'Reverses the displacement signal and makes cycle position unverified.'],
  ['multibody', 'Second source', 'checkbox', false, 'Adds overlapping movement from a second simulated person.'],
  ['ble', 'Wearable connected', 'checkbox', true, 'Makes synthetic Bluetooth heart messages available.'],
  ['malformed', 'Malformed heart message', 'checkbox', false, 'Sends incomplete Bluetooth Heart Rate Service messages to the parser.']
];
for (const [id, name, type, ...args] of settings) {
  const label = node('label'), input = node('input');
  input.id = id;
  input.type = type;
  const info = node('small', args.at(-1));
  if (type === 'checkbox') {
    input.checked = args[0];
    const title = node('span');
    title.append(input, ' ' + name);
    label.append(title, info);
  } else {
    const [min, max, step, value] = args;
    Object.assign(input, { min, max, step, defaultValue: value });
    label.append(name, input, info);
  }
  $('sensor-settings').append(label);
}
const presence = node('select');
presence.id = 'presence';
for (const [name, value] of [['Present', 1], ['Unknown', 0], ['Absent', 2]]) presence.add(new Option(name, value));
const presenceLabel = node('label', 'Presence');
presenceLabel.append(presence, node('small', 'Confirmed absence ends the test. Unknown means the sensor cannot tell.'));
$('sensor-settings').append(presenceLabel);

const renderReport = reportPanel(true, available => {
  $('results-status').textContent = available ? 'Report ready' : 'No report yet';
});
let pendingReport = null;
function showReport(report) {
  pendingReport = report;
  $('results-status').textContent = 'Report ready';
  if ($('results').open) {
    renderReport(report);
    pendingReport = null;
  }
}
$('results').addEventListener('toggle', () => {
  if ($('results').open && pendingReport) showReport(pendingReport);
});
const options = scenarios.map(([id], i) => new Option(scenarioHelp[i][0] + ' · ' + id, i));
for (const [label, entries] of [['Experiential examples', options.slice(18)], ['Regression examples', options.slice(0, 18)]]) {
  const group = node('optgroup');
  group.label = label;
  group.append(...entries);
  $('scenario').append(group);
}
$('scenario').value = '18';
function describeScenario() {
  $('scenario-description').textContent = scenarioHelp[+$('scenario').value][1];
}
$('scenario').onchange = describeScenario;
describeScenario();

const limit = 24000, reportFields = 27, frameFields = 31;
const engine = await createEngine().catch(error => {
  $('state').textContent = 'Engine could not load';
  $('message').textContent = 'Engine could not load. Reload to try again.';
  $('run-state').textContent = 'Error';
  throw error;
});
const buffer = engine._lab_input() / 8;
const labRobust = new RobustHistory(), labRobustVisibility = { ...defaultVisibility };
let robustValues = null;
let seed, frame, action, trace, history, session, replay, scenario, current, previous, activeConfig, count;
let terminated = false, lifecycle = 'Ready', firstStart, observation, events, lastEvent;
let playing = true, recording = false, pending = 0, lastWall = performance.now(), lastChart = -Infinity;
function setPlaying(next) {
  playing = next;
  lastWall = performance.now();
  pending = 0;
  $('play').textContent = playing ? 'Pause' : 'Resume';
}
function reset(nextSeed = 713) {
  seed = nextSeed;
  engine._lab_reset(seed);
  frame = action = count = 0;
  trace = [];
  history = [];
  labRobust.clear();
  robustValues = null;
  replay = scenario = session = current = previous = activeConfig = null;
  recording = false;
  terminated = false;
  lifecycle = 'Ready';
  firstStart = null;
  observation = new LabObservation();
  events = [];
  lastEvent = '';
  $('events').replaceChildren();
  $('reason').textContent = '';
  $('experiment-mode').textContent = 'Interactive';
  $('message').textContent = '';
  $('play').disabled = $('step').disabled = false;
  $('play').textContent = playing ? 'Pause' : 'Resume';
  lastWall = performance.now();
  pending = 0;
}
const checked = id => Number($(id).checked);
function numeric(id) {
  const el = $(id);
  return !el.value || !Number.isFinite(+el.value) ? +el.defaultValue : Math.max(+el.min, Math.min(+el.max, +el.value));
}
function input() {
  const flags = checked('follows') | checked('quality') << 1 | checked('drop') << 2 |
    checked('invert') << 3 | checked('ble') << 4 | checked('malformed') << 5 | checked('multibody') << 6;
  return ['rate', 'heart', 'lag', 'noise', 'motion', 'drift', 'lux'].map(numeric).concat([
    flags, +$('presence').value, action, $('pace').valueAsNumber || 0, $('target').valueAsNumber || 0,
    checked('long-exhale') ? .4 : .5, checked('evaluation') ? 600000 : 300000,
    checked('evaluation') ? 120000 : 0, checked('evaluation') ? 120000 : 0, checked('adaptive')
  ]);
}
function tick() {
  if (terminated) return;
  const replayEnded = (replay && frame >= replay.frames.length) ||
    (scenario !== null && frame >= scenarios[scenario][2]);
  const traceFull = trace.length >= limit;
  const blocked = replayEnded || traceFull;
  const safetyCommand = (action & 12) !== 0;
  const synthetic = replay || scenario !== null;
  if (blocked) {
    setPlaying(false);
    $('play').disabled = true;
    $('play').textContent = replayEnded ? 'Replay ended' : 'Trace full';
    if (!safetyCommand || !current?.[18]) {
      lifecycle = 'Completed';
      $('message').textContent = replayEnded ? 'Replay finished.' :
        'Trace capacity reached. Export and reset to start another trace.';
      if (session?.rows.length)
        showReport({ ...session, termination_reason: replayEnded ? 'trace ended' : 'trace capacity reached' });
      action = 0;
      return;
    }
  }
  let values = blocked ? trace.at(-1) :
    replay ? replay.frames[frame] : scenario !== null ? scenarioFrame(scenario, frame) : input();
  if ((synthetic || blocked) && safetyCommand)
    values = values.map((v, i) => i === 9 ? action : v);
  if (!traceFull) trace.push(values);
  action = 0;
  frame++;
  engine.HEAPF64.set(values, buffer);
  const pointer = engine._lab_step(stepMs) / 8;
  previous = current;
  current = Array.from(engine.HEAPF64.subarray(pointer, pointer + frameFields), n => Number.isFinite(n) ? n : null);
  history.push(current);
  {   // Additive: the SAME shared C++ robust pipeline results (no JS approximation); observational only.
    const at = engine._lab_robust() / 8;
    robustValues = Array.from(engine.HEAPF64.subarray(at, at + engine._lab_robust_size()));
    labRobust.add('rr', [labRecord(robustValues, 0)]);
    labRobust.add('hr', [labRecord(robustValues, packedFields)]);
  }

  if (current[2] === 1) {
    lifecycle = 'Running';
    $('message').textContent = 'Start accepted by the engine.';
    activeConfig = { ratio: values[12], target: values[16] ? values[11] : null };
    if (recording) {
      session = { schema_version: 1, session_id: `synthetic-${seed}-${++count}`, build_id: 'c1',
        simulated: true, consent_recording: true, protocol_id: values[14] ? 'V0' : 'synthetic',
        protocol_version: 1, start_monotonic_ms: current[0], time_quality: 'synthetic',
        profile: { duration: values[13], baseline: values[14], post: values[15],
          q: values[12], target: activeConfig.target, fallback: values[10], dwell: 30000 }, rows: [] };
    }
  }
  if (session) {
    session.rows.push(current.slice(0, reportFields));
    if (Number.isFinite(current[30])) {
      const timing = [current[28], current[29], current[30]];
      const last = session.timing_events?.at(-1);
      if (!last || timing.some((value, i) => last[i + 1] !== value))
        (session.timing_events ??= []).push([current[0], ...timing]);
    }
    if (!current[18]) {
      showReport({ ...session, end_ms: current[0], termination_reason: current[2] });
      session = null;
    }
  }
  if (current[2]) {
    $('reason').textContent = reasons[current[2]];
    if (current[2] === 8 || current[2] === 9) $('message').textContent = 'Guidance stopped.';
    if (current[2] === 15) {
      lifecycle = 'Rejected';
      $('message').textContent = 'Start refused. Check the test pace and endpoint.';
    }
  }
}

const reducedMotion = matchMedia('(prefers-reduced-motion: reduce)');
function paintLight(interpolate = true) {
  const muted = +$('speed').value > 1 || reducedMotion.matches;
  if ($('speed-notice').hidden === muted) $('speed-notice').hidden = !muted;
  put('speed-notice', +$('speed').value > 1 ?
    'Light animation paused at 10×. Use 1× to see the breathing cycle.' :
    'Light animation is paused by your reduced-motion setting.');
  const { rgb, halo } = lightFrame(interpolate ? previous : null, muted ? null : current,
    interpolate ? pending / stepMs : 1, $('led-mode').value !== 'raw');
  if (muted && Number.isFinite(current?.[4])) {
    if ($('led-mode').value === 'participant') [50, 76, 62].forEach((value, index) => { rgb[index] = value; });
    else rgb.fill(70);
  }
  else if ($('led-mode').value === 'participant')
    [32, 255, 64].forEach((value, index) => { rgb[index] = value * halo; });
  const color = rgb.map(Math.round).join(' ');
  $('light').style.backgroundColor = `rgb(${color})`;
  $('light-halo').style.background = halo > 0 ?
    `radial-gradient(circle closest-side at center, rgb(${color} / ${.6 * halo}), transparent ${45 + 40 * halo}%)` : 'none';
}

function put(id, value) {
  if ($(id).textContent !== value) $(id).textContent = value;
}
function updateTiming() {
  const timing = cycleTiming(current?.[3] ?? $('pace').valueAsNumber,
    current?.[18] ? current[28] ?? activeConfig?.ratio ?? .5 : checked('long-exhale') ? .4 : .5);
  put('cycle-time', timing ? `${show(timing.total, 2)} s · in ${show(timing.inhale, 2)} · out ${show(timing.exhale, 2)}` : '—');
}
function refresh() {
  if (document.hidden) return;
  const row = current ?? [];
  put('state', states[row[1] ?? 0]);
  const inhaling = row[4] < 2 * Math.PI * (row[28] ?? activeConfig?.ratio ?? .5);
  const phase = inhaling ? 'Inhale phase' : 'Exhale phase';
  put('phase-label', !Number.isFinite(row[4]) ? 'Light off' :
    !playing ? 'Paused · ' + phase.toLowerCase() :
    (+$('speed').value > 1 || reducedMotion.matches) ? phase + ' · static preview' : phase + (inhaling ? ' · light rising' : ' · light fading'));
  const notes = ['Choose an example or start a test.', 'The baseline light stays off.',
    'Blue · a steady rhythm.', 'Blue · looking for the breathing rhythm.', 'Green · synchronized guidance.',
    'Green · synchronized guidance.', 'Blue · holding the last accepted pace.',
    'Blue · checking that the rhythm is stable again.', 'The light is off during observation.'];
  put('mode-help', scenario === 0 || scenario === 21 ? 'Observing synthetic breathing — light intentionally off.' :
    notes[row[1] ?? 0].replace(/^(Blue|Green) · /, ''));
  const duration = scenario !== null ? scenarios[scenario][2] * stepMs : replay ? replay.frames.length * stepMs : null;
  const waiting = firstStart !== null && row[0] < firstStart ? firstStart - row[0] : 0;
  put('run-state', [lifecycle, scenario !== null ? scenarios[scenario][0] + ' ' + scenarioHelp[scenario][0] : '',
    duration ? show(100 * Math.min(row[0] / duration, 1), 0) + '% complete' : '',
    waiting ? 'guide in ' + show(waiting / 1000, 0) + ' s' :
      !Number.isFinite(row[6]) && !terminated ? (row[26] < 5 ? 'model below the estimate range' :
        'acquiring readings · at least three complete cycles after initial crossing') : '']
    .filter(Boolean).join(' · '));
  put('model-rate', show(row[26]));
  const subject = scriptedState(scenario, row[0]);
  put('scripted-state', 'Scripted state: ' + subject);
  const comparison = observation.update(history, [18,20].includes(scenario) && row[0] < 45000 ||
    scenario === null && !replay && !!row[18] && row[19] === 0);
  put('observation', `${comparison.state} · reference ${show(comparison.reference)} · recent ${show(comparison.rate)} breaths/min · coverage ${show(100 * comparison.coverage, 0)}% · cycle variability (MAD) ${show(comparison.intervalMad, 2)} s`);
  const timing = cycleTiming(row[3], row[28] ?? .5);
  const timingLabel = timing ? `Guide: inhale ${show(timing.inhale, 2)} s, exhale ${show(timing.exhale, 2)} s` : 'No active guide timing';
  put('active-timing', timingLabel + (Number.isFinite(row[30]) ?
    ` · requested inhale share ${show(row[29] * 100, 0)}%, accepted ${show(row[30] * 100, 0)}%` : ''));
  const event = [subject, comparison.state, states[row[1] ?? 0], row[28]?.toFixed(2)].filter(Boolean).join(' · ');
  if (lastEvent !== event && events.length < 250) {
    lastEvent = event;
    const stamp = [row[0] ?? 0, event];
    events.push(stamp);
    $('events').append(node('li', show(stamp[0] / 1000) + ' s · ' + event));
  }
  put('elapsed', `${show((row[0] ?? 0) / 1000)} s`);
  put('measured', show(row[6]));
  put('guide', show(row[3]));
  put('radar-heart', show(row[8], 0));
  put('wearable-heart', show(row[9], 0));
  const target = Number.isFinite(row[3]) ? activeConfig?.target : null;
  $('target-key').hidden = !Number.isFinite(target);
  put('active-target', show(target));
  $('comfort').disabled = !Number.isFinite(row[3]);
  updateTiming();
  const chartRows = checked('full-trend') ? history : history.slice(-501);
  const chartOptions = { full: !!checked('full-trend'), markers: events };
  const extent = chartOptions.full ? 'full synthetic run' : 'recent 50 synthetic seconds';
  $('breathing-chart').setAttribute('aria-label', 'Breathing — measured vs guide, with model rate (breaths/min), ' + extent);
  $('heart-chart').setAttribute('aria-label', 'Heart rate — radar vs wearable (bpm), ' + extent);
  drawSignal($('breathing-chart'), chartRows, { ...chartOptions, series: [6, 3, 26], min: 0, max: 40, target });
  drawSignal($('heart-chart'), chartRows, { ...chartOptions, series: [8, 9], min: 20, max: 260 });
  if ($('advanced').open && robustValues) {
    for (const metric of ['rr', 'hr'])
      renderRobustChart($('robust-lab'), metric, { history: labRobust, info: labInfo(robustValues, metric), visibility: labRobustVisibility,
        rows: chartRows, waveformColumn: metric === 'rr' ? 6 : 9, guideColumn: 3 });
  }
  if ($('advanced').open) {
    put('led-diagnostics', `RGB ${row.slice(14, 17).join(', ') || '0, 0, 0'} · drive ${show(100 * (row[13] ?? 0))}% · ambient cap ${row[27] ? show(100 * row[27]) + '%' : '—'}`);
    put('diagnostic-summary', `Model’s actual breathing rate ${show(row[26])} breaths/min · phase ${qualities[row[20]] ?? 'Missing'} · wearable ${qualities[row[21]] ?? 'Missing'} · heart-rate difference ${Number.isFinite(row[8]) && Number.isFinite(row[9]) ? row[9] - row[8] + ' bpm' : '—'} · synchronization ${row[17] ? 'locked' : 'not locked'}.`);
    drawSignal($('displacement-chart'), history.slice(-501), { series: [10, 11], includeZero: true });
    drawSignal($('phase-chart'), history.slice(-501), { series: [7, 4], min: -3.2, max: 6.4 });
  }
  lastChart = performance.now();
}

function command(which) {
  action = which;
  pending = 0;
  lastWall = performance.now();
  tick();
  paintLight(false);
  refresh();
}
function beginCapture() {
  recording = $('record').checked;
  $('record').checked = false;
}
$('start-form').onsubmit = event => {
  event.preventDefault();
  if (current?.[18] && !terminated && lifecycle !== 'Completed') {
    $('message').textContent = 'A session is active. Stop before starting another.';
    return;
  }
  if (scenario !== null || replay || terminated || trace.length >= limit) reset();
  beginCapture();
  setPlaying(true);
  command(3);
  $('consent').checked = false;
};
function stopRun(which) {
  if (terminated) return;
  const active = current?.[18];
  setPlaying(false);
  command(which);
  terminated = true;
  lifecycle = 'Stopped';
  $('play').disabled = $('step').disabled = true;
  $('consent').checked = $('record').checked = false;
  $('message').textContent = active ? 'Guidance stopped.' : 'Run stopped. No session was active.';
  refresh();
}
$('stop').onclick = () => stopRun(4);
$('discomfort').onclick = () => stopRun(8);
$('previous').onclick = () => command(64);
$('comfort').onclick = () => command(16);
$('play').onclick = () => { setPlaying(!playing); lifecycle = playing ? 'Running' : 'Paused'; paintLight(false); refresh(); };
$('step').onclick = () => { setPlaying(false); lifecycle = 'Paused'; command(0); };
$('speed').onchange = () => { setPlaying(playing); paintLight(false); };
$('led-mode').onchange = () => paintLight(false);
$('advanced').addEventListener('toggle', refresh);
$('long-exhale').onchange = updateTiming;
$('full-trend').onchange = refresh;
$('robust-bypass').onchange = () => { engine._lab_robust_bypass($('robust-bypass').checked ? 1 : 0); labRobust.clear(); refresh(); };
document.addEventListener('robustvisibility', () => refresh());
$('start-form').addEventListener('invalid', event => {
  lifecycle = 'Rejected';
  $('message').textContent = event.target.id === 'consent' ? 'Authorize simulated guidance before starting.' :
    'Check the starting pace and endpoint (6–30 breaths/min).';
  refresh();
}, true);
$('target').addEventListener('invalid', () => {
  $('advanced').open = true;
  lifecycle = 'Rejected';
  $('message').textContent = 'Check the test endpoint (6–30 breaths/min).';
  refresh();
});
$('pace').oninput = () => { $('preset').value = 'custom'; updateTiming(); };
$('preset').onchange = () => {
  if ($('preset').value !== 'custom') {
    $('pace').value = $('rate').value = $('preset').value;
    $('target').value = Math.min(12, +$('preset').value);
    updateTiming();
  }
};
$('run-scenario').onclick = () => {
  if (current?.[18] && !terminated && lifecycle !== 'Completed') {
    $('message').textContent = 'A session is active. Stop before running another example.';
    return;
  }
  if (session?.rows.length) showReport({ ...session, termination_reason: 'trace ended' });
  reset();
  beginCapture();
  $('consent').checked = false;
  scenario = +$('scenario').value;
  lifecycle = 'Running';
  const first = Array.from({ length: scenarios[scenario][2] }, (_, i) => i)
    .find(i => scenarioFrame(scenario, i)[9] & 1);
  firstStart = first == null ? null : (first + 1) * stepMs + (scenario === 18 ? 55000 : 0);
  $('experiment-mode').textContent = 'Example replay';
  $('message').textContent = scenarioHelp[scenario][1];
  setPlaying(true);
  command(0);
};
$('reset').onclick = () => {
  if (session?.rows.length) stopRun(4);
  reset();
  $('consent').checked = false;
  command(0);
  $('message').textContent = 'Engine reset to idle.';
};
$('trace').onclick = () => download('breathesense-synthetic-trace.json', JSON.stringify({
  schema_version: 1, simulated: true, seed, recording, frames: trace
}));
$('import-trace').onchange = async event => {
  try {
    const file = event.target.files[0];
    if (!file || file.size > 6000000) throw new Error('Trace is missing or too large');
    const draft = JSON.parse(await file.text());
    if (draft.schema_version !== 1 || draft.simulated !== true ||
        !Number.isInteger(draft.seed) || draft.seed < 1 || draft.seed > 0xffffffff ||
        !Array.isArray(draft.frames) || !draft.frames.length || draft.frames.length > limit ||
        !draft.frames.every(row => Array.isArray(row) && row.length === 17 &&
          row.every(v => Number.isFinite(v) && Math.abs(v) <= 600000) &&
          row[0] >= 4 && row[0] <= 35 && row[1] >= 20 && row[1] <= 250 &&
          row[2] >= .2 && row[7] >= 0 && row[7] <= 127 && row[8] >= 0 && row[8] <= 2 &&
          row[9] >= 0 && row[9] <= 1023 && row.slice(13, 16).every(v => v >= 0)))
      throw new Error('Unsupported synthetic trace');
    if (current?.[18] && !terminated && lifecycle !== 'Completed') throw new Error('Stop the active session before importing.');
    reset(draft.seed);
    beginCapture();
    replay = draft;
    lifecycle = 'Running';
    $('experiment-mode').textContent = 'Imported replay';
    $('message').textContent = 'Replaying imported synthetic trace.';
    setPlaying(true);
    command(0);
  } catch (error) { $('message').textContent = error.message; }
  event.target.value = '';
};
document.addEventListener('visibilitychange', () => {
  pending = 0;
  lastWall = performance.now();
  if (!document.hidden) { refresh(); paintLight(false); }
});
reducedMotion.addEventListener('change', () => paintLight(false));
window.addEventListener('resize', refresh);

function animate(now) {
  if (playing && !document.hidden) {
    pending = advanceClock(pending, now - lastWall, +$('speed').value);
    while (pending >= stepMs && playing) {
      pending -= stepMs;
      tick();
    }
    paintLight(playing);
    if (now - lastChart >= 250 || !playing) refresh();
  }
  lastWall = now;
  requestAnimationFrame(animate);
}
reset();
command(0);
requestAnimationFrame(animate);
