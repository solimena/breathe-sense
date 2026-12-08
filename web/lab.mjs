import createEngine from './breathe-lab.mjs';
import { $, download, live, node, reportPanel } from './app.mjs';
import { scenarios, scenarioFrame } from './scenarios.mjs';

const render = reportPanel(true);
const option = scenarios.map(([id, title], i) => {
  const element = node('option', `${id} · ${title}`);
  element.value = i;
  return element;
});
$('scenario').replaceChildren(...option);
const limit = 24000;
const engine = await createEngine().catch(error => {
  $('state').textContent = 'WebAssembly could not load';
  $('message').textContent = error.message;
  throw error;
});
const buffer = engine._lab_input() / 8;
let seed = 713, frame = 0, action = 0, playing = true, replay = null, scenario = null;
let trace = [], history = [], session = null, current = null, count = 0;
let recording = false, lastPaint = 0;
function reset(nextSeed = 713) {
  seed = nextSeed;
  engine._lab_reset(seed);
  frame = action = count = 0;
  trace = [];
  history = [];
  replay = scenario = session = current = null;
  $('reason').textContent = '';
}
reset();
const checked = id => Number($(id).checked);
function numeric(id) {
  const el = $(id);
  const value = +el.value;
  if (!el.value || !Number.isFinite(value)) return +el.defaultValue;
  return Math.max(+el.min, Math.min(+el.max, value));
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
  const replayEnded = (replay && frame >= replay.frames.length) ||
    (scenario !== null && frame >= scenarios[scenario][2]);
  const traceFull = trace.length >= limit;
  const playbackBlocked = replayEnded || traceFull;
  const safetyCommand = (action & 12) !== 0;
  const synthetic = replay || scenario !== null;
  if (playbackBlocked) {
    playing = false;
    $('play').textContent = 'Play';
    if (!safetyCommand || !current?.[18]) {
      $('message').textContent = replayEnded ? 'Replay finished.' :
        'Trace capacity reached. Export and reset to start another trace.';
      if (session?.rows.length)
        render({ ...session, termination_reason: replayEnded ? 'trace ended' : 'trace capacity reached' });
      action = 0;
      return;
    }
  }
  // After the last input frame, reuse the previous sensor values for the safety tick.
  let values = playbackBlocked ? trace.at(-1) :
    replay ? replay.frames[frame] : scenario !== null ? scenarioFrame(scenario, frame) : input();
  if ((synthetic || playbackBlocked) && safetyCommand)
    values = values.map((v, i) => i === 9 ? action : v);
  if (!traceFull) trace.push(values);
  action = 0;
  frame++;
  engine.HEAPF64.set(values, buffer);
  const pointer = engine._lab_step(100) / 8;
  current = Array.from(engine.HEAPF64.subarray(pointer, pointer + 27), n => Number.isFinite(n) ? n : null);
  history.push(current);
  if (history.length > 450) history.shift();
  if (current[2] === 1 && (synthetic ? !replay || replay.recording : recording)) {
    session = { schema_version: 1, session_id: `synthetic-${seed}-${++count}`, build_id: 'c1',
      simulated: true, consent_recording: true, protocol_id: values[14] ? 'V0' : 'synthetic',
      protocol_version: 1, start_monotonic_ms: current[0], time_quality: 'synthetic',
      profile: { duration: values[13], baseline: values[14], post: values[15],
        q: values[12], target: values[16] ? values[11] : null, fallback: values[10], dwell: 30000 }, rows: [] };
  }
  if (session) {
    session.rows.push(current);
    if (!current[18]) {
      render({ ...session, end_ms: current[0], termination_reason: current[2] });
      session = null;
    }
  }
}
function paint() {
  if (current) live(current, history);
}
function emergency(which) {
  action = which;
  tick();
  paint();
}
$('start-form').onsubmit = event => {
  event.preventDefault();
  if (scenario !== null || replay) reset();
  recording = $('record').checked;
  action = 3;
  tick();
  paint();
  $('consent').checked = $('record').checked = false;
};
$('stop').onclick = () => emergency(4);
$('discomfort').onclick = () => emergency(8);
$('previous').onclick = () => emergency(64);
$('comfort').onclick = () => emergency(16);
$('play').onclick = () => {
  playing = !playing;
  $('play').textContent = playing ? 'Pause' : 'Play';
};
$('step').onclick = () => {
  playing = false;
  $('play').textContent = 'Play';
  tick();
  paint();
};
$('run-scenario').onclick = () => {
  reset();
  scenario = +$('scenario').value;
  playing = true;
  $('speed').value = '10';
  $('play').textContent = 'Pause';
  $('message').textContent = option[scenario].textContent;
};
$('reset').onclick = () => {
  reset();
  tick();
  paint();
  $('message').textContent = 'Engine reset to idle.';
};
$('trace').onclick = () => download('breathesense-synthetic-trace.json', JSON.stringify({
  schema_version: 1, simulated: true, seed, recording: replay ? !!replay.recording : scenario !== null || recording, frames: trace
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
          row[0] >= 5 && row[0] <= 35 && row[1] >= 20 && row[1] <= 250 &&
          row[2] >= .2 && row[7] >= 0 && row[7] <= 127 && row[8] >= 0 && row[8] <= 2 &&
          row[9] >= 0 && row[9] <= 127 && row.slice(13, 16).every(v => v >= 0)))
      throw new Error('Unsupported synthetic trace');
    reset(draft.seed);
    replay = draft;
    playing = true;
    $('play').textContent = 'Pause';
    $('message').textContent = 'Replaying imported synthetic trace.';
  } catch (error) { $('message').textContent = error.message; }
  event.target.value = '';
};
setInterval(() => {
  if (playing) {
    for (let i = 0, speed = +$('speed').value; i < speed && playing; i++) tick();
    if (performance.now() - lastPaint >= 180) {
      paint();
      lastPaint = performance.now();
    }
  }
}, 100);
