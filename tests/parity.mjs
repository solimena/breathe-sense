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
    const row = Array.from(engine.HEAPF64.subarray(pointer, pointer + 28));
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
  }
  console.log(`${id} ${rows.length} frames PASS`);
}
console.log(`${verified} frames × 28 fields, native/WASM parity (absolute tolerance 1e-8)`);
