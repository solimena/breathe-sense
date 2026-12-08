import assert from 'node:assert/strict';
import { test } from 'node:test';
import { advanceClock, cycleTiming, drawSignal, lightFrame, stepMs } from '../web/lab-view.mjs';

const frame = ({ active = true, rgb = [26, 32, 38], drive = .17, cap = .17 } = {}) =>
  Object.assign(Array(28).fill(null), { 4: 1, 13: drive, 14: rgb[0], 15: rgb[1], 16: rgb[2], 18: active, 27: cap });

test('enhanced and raw use engine drive, current cap and output color', () => {
  for (const cap of [.07, .17, .337]) {
    for (const palette of [[155, 191, 221], [158, 217, 180]]) {
      const peak = frame({ rgb: palette.map(value => Math.round(value * cap)), drive: cap, cap });
      const raw = lightFrame(null, peak, 1, false);
      const enhanced = lightFrame(null, peak, 1, true);
      assert.deepEqual(raw.rgb, peak.slice(14, 17));
      assert.equal(raw.halo, cap);
      assert.equal(enhanced.halo, 1);
      enhanced.rgb.forEach((value, i) => assert.ok(Math.abs(value - palette[i]) <= .5 / cap));
      const mid = lightFrame(frame({ rgb: [0, 0, 0], drive: 0, cap }), peak, .5, true);
      assert.equal(mid.halo, .5);
      const off = frame({ active: false, rgb: [0, 0, 0], drive: 0, cap: 0 });
      assert.deepEqual(lightFrame(peak, off, 0, true), { rgb: [0, 0, 0], halo: 0 });
    }
  }
});

test('cycle durations and simulated time at 1× and 10×', () => {
  for (const [pace, total] of [[6, 10], [8, 7.5], [12, 5], [14, 60 / 14], [20, 3]]) {
    for (const ratio of [.5, .4]) {
      const timing = cycleTiming(pace, ratio);
      assert.equal(timing.total, total);
      assert.equal(timing.inhale, total * ratio);
      assert.ok(Math.abs(timing.exhale + timing.inhale - total) < 1e-12);
    }
  }
  for (const speed of [1, 10]) {
    let pending = 0, samples = 0;
    for (let wall = 0; wall < 10000; wall += 16) {
      pending = advanceClock(pending, Math.min(16, 10000 - wall), speed);
      while (pending >= stepMs) { pending -= stepMs; samples++; }
    }
    assert.equal(samples * stepMs, 10000 * speed);
    assert.equal(pending, 0);
  }
  assert.equal(advanceClock(0, 30000, 1), 250);
});

test('live charts break missing series independently and skip hidden work', () => {
  globalThis.document = { hidden: false };
  globalThis.window = { devicePixelRatio: 1 };
  const moves = [], lines = [];
  const ctx = {
    strokeStyle: '',
    moveTo(x, y) { if (this.strokeStyle !== '#314853') moves.push([this.strokeStyle, x, y]); },
    lineTo(x, y) { if (this.strokeStyle !== '#314853') lines.push([this.strokeStyle, x, y]); }
  };
  for (const name of ['setTransform', 'clearRect', 'beginPath', 'stroke', 'fillText', 'save', 'restore', 'rect', 'clip', 'setLineDash'])
    ctx[name] = () => {};
  const canvas = { clientWidth: 500, clientHeight: 100, getClientRects: () => [{}], getContext: () => ctx };
  const rows = [[0, 74, 72], [100, 74, 72], [200, 75, null], [300, 75, 73], [400, 76, 73]];
  drawSignal(canvas, rows, { series: [1, 2], min: 20, max: 260 });
  assert.deepEqual(moves.map(row => row[0]), ['#a6e1bf', '#87bfdc', '#87bfdc']);
  assert.deepEqual(lines.map(row => row[0]), ['#a6e1bf', '#a6e1bf', '#a6e1bf', '#a6e1bf', '#87bfdc', '#87bfdc']);
  document.hidden = true;
  canvas.getContext = () => { throw new Error('Hidden chart accessed'); };
  drawSignal(canvas, rows, { series: [1, 2], min: 20, max: 260 });
});

test('descriptive comparison needs a reference and gates lost measurements', async () => {
  const { LabObservation } = await import('../web/lab-observation.mjs');
  const observer = new LabObservation();
  const window = (rate, time) => Array.from({length:250}, (_, i) =>
    Object.assign([], {0: time - (249 - i)*100, 6: rate, 23: i % 40 === 0 ? 4 : null}));
  assert.equal(observer.update(window(14,25000), false).state, 'Insufficient reference');
  observer.update(window(14,25000), true);
  assert.equal(observer.update(window(14,30000), false).state, 'Within individual reference');
  observer.update(window(19,65000), false);
  assert.equal(observer.update(window(19,70000), false).state, 'Sustained change');
  observer.update(window(17,75000), false);
  assert.equal(observer.update(window(17,80000), false).state, 'Returning toward reference');
  assert.equal(observer.update(window(null,85000), false).state, 'Unreliable or missing readings');
  const recovering = new LabObservation();
  recovering.update(window(14,25000), true);
  recovering.update(window(14,30000), false);
  recovering.update(window(null,55000), false);
  recovering.update(window(15.5,80000), false);
  assert.equal(recovering.update(window(15.5,85000), false).state, 'Within individual reference');
});
