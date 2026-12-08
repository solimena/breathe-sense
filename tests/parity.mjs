import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import createEngine from '../build/wasm/breathe-lab.mjs';
import { scenarios, scenarioFrame } from '../web/scenarios.mjs';

const seed = 713;
const engine = await createEngine();
let verified = 0;
const present = (rows, fn) => assert.ok(rows.some(fn));
for (const [index, [id, , count]] of scenarios.entries()) {
  engine._lab_reset(seed);
  const inputs = Array.from({ length: count }, (_, i) => scenarioFrame(index, i));
  const replay = spawnSync('build/native/native-replay', [], {
    input: seed + '\n' + inputs.map(row => '100 ' + row.join(' ')).join('\n') + '\n',
    encoding: 'utf8', maxBuffer: 36 * 1024 * 1024
  });
  assert.equal(replay.status, 0, replay.stderr);
  const expected = replay.stdout.trim().split('\n');
  const rows = inputs.map((values, i) => {
    engine.HEAPF64.set(values, engine._lab_input() / 8);
    const pointer = engine._lab_step(100) / 8;
    const row = Array.from(engine.HEAPF64.subarray(pointer, pointer + 31));
    const native = expected[i].split(' ').map(Number);
    row.forEach((value, k) => assert.ok(
      Number.isNaN(value) && Number.isNaN(native[k]) || Math.abs(value - native[k]) <= 1e-8,
      `${id} row ${i} column ${k}: wasm ${value}, native ${native[k]}`
    ));
    return row;
  });
  verified += rows.length;
  switch (id) {
    case 'S01': assert.ok(rows.every(x => !x[18])); break;
    case 'S02': present(rows, x => x[2] === 4 && x[5] < 22 && x[5] >= 12); break;
    case 'S03': case 'S04': assert.ok(rows.every(x => x[2] !== 4)); break;
    case 'S05': case 'S06': present(rows, x => x[1] === 6 && x[5] === 14); break;
    case 'S07': {
      const lost = rows.findIndex(x => x[1] === 6);
      assert.ok(lost > 0);
      present(rows.slice(lost + 100), x => x[17]);
      break;
    }
    case 'S08': case 'S14': assert.ok(rows.every(x => !x[17])); break;
    case 'S09': present(rows, x => x[2] === 11 && !x[18]); break;
    case 'S10': present(rows, x => x[2] === 10 && x[13] === 0); break;
    case 'S11': assert.ok(rows.slice(410, 550).every(x => !Number.isFinite(x[9]))); break;
    case 'S12': present(rows.slice(350), x => x[21] === 4); break;
    case 'S13': {
      // Sink deliberately drops telemetry frames. The producer still accepts STOP.
      const delivered = rows.filter((_, i) => i < 300 || i >= 800);
      assert.ok(delivered.some((x, i) => i && x[0] - delivered[i - 1][0] > 1000));
      present(delivered, x => x[2] === 8 && !x[18] && x[13] === 0);
      break;
    }
    case 'S15': present(rows, x => x[2] === 15 && !x[18]); break;
    case 'S16': assert.ok(rows.slice(650).every(x => !x[17])); break;
    case 'S17': present(rows, x => x[1] === 2 && x[13] > 0); break;
    case 'S18': present(rows, x => x[19] === 2 && x[13] === 0); break;
    case 'S19': {
      present(rows, x => x[26] > 21 && x[8] > 90);
      present(rows, x => x[28] === .4 && x[17] && x[3] === 12);
      const extended = rows.findIndex(x => x[28] === .4);
      present(rows.slice(extended), x => x[28] === .5 && x[17]);
      present(rows, x => x[19] === 2 && x[13] === 0);
      rows.forEach((row, i) => {
        if (i && Number.isFinite(row[28]) && Number.isFinite(rows[i-1][28]) && row[28] !== rows[i-1][28]) {
          assert.ok(row[4] < rows[i-1][4] && row[17]);
          assert.ok(Math.abs(row[28] - rows[i-1][28]) <= .02000001);
          assert.equal(row[3], rows[i-1][3]);
        }
      });
      break;
    }
    case 'S20': assert.ok(rows.every(x => x[2] !== 4)); assert.ok(rows.at(-1)[26] >= 19); break;
    case 'S21': present(rows, x => !Number.isFinite(x[6]) && !Number.isFinite(x[9]) && x[13] > 0); break;
    case 'S22': assert.ok(rows.every(x => x[26] === 4 && !Number.isFinite(x[6]) && !x[18] && !x[13])); break;
  }
  console.log(`${id} ${rows.length} frames PASS`);
}
console.log(`${verified} frames × 31 fields, native/WASM parity (absolute tolerance 1e-8)`);

for (const rate of [4, 4.5, 5.5, 6, 14]) {
  engine._lab_reset(seed);
  const input = scenarioFrame(21, 0);
  input[0] = rate;
  let measured = false;
  for (let i = 0; i < 1200; i++) {
    engine.HEAPF64.set(input, engine._lab_input() / 8);
    const ptr = engine._lab_step(100) / 8;
    const row = engine.HEAPF64.subarray(ptr, ptr + 31);
    assert.equal(row[26], rate);
    assert.equal(row[18], 0);
    assert.equal(row[13], 0);
    if (Number.isFinite(row[6])) {
      measured = true;
      assert.ok(Math.abs(row[6] - rate) < 1);
    }
  }
  assert.equal(measured, rate >= 5);
}
console.log('Slow spontaneous observation matrix PASS');

function researchRun(transform) {
  engine._lab_reset(seed);
  return Array.from({length: 2900}, (_, i) => {
    const row = scenarioFrame(18, i);
    transform(row, i);
    engine.HEAPF64.set(row, engine._lab_input() / 8);
    const base = engine._lab_step(100) / 8;
    return Array.from(engine.HEAPF64.subarray(base, base + 31));
  });
}
const original = researchRun(() => {});
const alteredHeart = researchRun(row => { row[1] = 150; });
assert.deepEqual(alteredHeart.map(x => [x[3],x[4],x[13],x[28]]), original.map(x => [x[3],x[4],x[13],x[28]]));
const missingComfort = researchRun(row => { if (row[9] & 768) row[9] &= ~16; });
assert.ok(missingComfort.every(x => !Number.isFinite(x[28]) || x[28] === .5));
const signalLoss = researchRun((row, i) => { if (i >= 1980 && i < 2050) row[7] |= 4; });
assert.ok(signalLoss.slice(1980,2550).every(x => x[28] === signalLoss[1979][28]));
for (const at of [2000, 2650]) {
  const stopped = researchRun((row, i) => { if (i === at) row[9] = 4; });
  assert.ok(stopped.slice(at).every(x => !x[18] && x[13] === 0));
}
console.log('Research timing acceptance, signal loss, cardiac independence and STOP PASS');
