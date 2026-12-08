export const stepMs = 100;
const windowMs = 50000;
const green = '#a6e1bf', blue = '#87bfdc', amber = '#f4be83';

export function advanceClock(pending, wallDelta, speed) {
  // Bound catch-up after a long foreground stall. The hidden-tab path discards it entirely.
  return pending + Math.min(Math.max(wallDelta, 0), 250) * speed;
}

export function lightFrame(previous, current, fraction, enhanced) {
  const sample = row => {
    const drive = row?.[13] ?? 0;
    const cap = row?.[27] ?? 0;
    const scale = enhanced && cap > 0 ? 1 / cap : 1;
    return {
      rgb: (row?.slice(14, 17) ?? [0, 0, 0]).map(value => Math.min(255, value * scale)),
      halo: Math.min(1, drive * scale)
    };
  };
  const next = sample(current);
  if (!previous?.[18] || !current?.[18] || !Number.isFinite(previous[4]) || !Number.isFinite(current[4]))
    return next;
  const last = sample(previous);
  const mix = (a, b) => a + (b - a) * Math.max(0, Math.min(1, fraction));
  return { rgb: next.rgb.map((value, i) => mix(last.rgb[i], value)),
    halo: mix(last.halo, next.halo) };
}

export function cycleTiming(pace, inhaleFraction) {
  if (!Number.isFinite(pace) || pace <= 0) return null;
  const total = 60 / pace;
  return { total, inhale: total * inhaleFraction, exhale: total * (1 - inhaleFraction) };
}

export function drawSignal(canvas, rows, { series, min, max, target, includeZero = false, full = false, markers = [] }) {
  if (!canvas.getClientRects().length || document.hidden) return;
  const width = canvas.clientWidth, height = canvas.clientHeight;
  if (!width || !height) return;
  const scale = Math.min(2, window.devicePixelRatio || 1);
  const pixelWidth = Math.round(width * scale), pixelHeight = Math.round(height * scale);
  if (canvas.width !== pixelWidth || canvas.height !== pixelHeight) {
    canvas.width = pixelWidth;
    canvas.height = pixelHeight;
  }
  const ctx = canvas.getContext('2d');
  ctx.setTransform(scale, 0, 0, scale, 0, 0);
  ctx.clearRect(0, 0, width, height);
  let hasData = false;
  if (min == null) {
    const values = rows.flatMap(row => series.map(index => row[index]).filter(Number.isFinite));
    min = values.length ? Math.floor(Math.min(...values, ...(includeZero ? [0] : []))) : 0;
    max = values.length ? Math.ceil(Math.max(...values, ...(includeZero ? [0] : []))) : 1;
    if (max === min) max++;
  }
  const left = 29, right = width - 8, top = 8, bottom = height - 17;
  const end = rows.at(-1)?.[0] ?? 0;
  const start = full ? 0 : end - windowMs;
  const x = t => left + (t - start) / Math.max(1, end - start) * (right - left);
  const y = v => bottom - (v - min) / (max - min) * (bottom - top);
  ctx.font = '10px system-ui';
  ctx.fillStyle = '#adbec7';
  ctx.textBaseline = 'middle';
  ctx.strokeStyle = '#314853';
  ctx.lineWidth = 1;
  for (let i = 0; i <= 2; i++) {
    const value = min + i * (max - min) / 2;
    const yy = y(value);
    ctx.beginPath();
    ctx.moveTo(left, yy);
    ctx.lineTo(right, yy);
    ctx.stroke();
    ctx.fillText(String(Math.round(value * 10) / 10), 0, yy);
  }
  ctx.textBaseline = 'alphabetic';
  ctx.fillText(full ? 'Start' : '−50 s', left, height - 3);
  ctx.textAlign = 'right';
  ctx.fillText('now', right, height - 3);
  ctx.textAlign = 'left';
  ctx.save();
  ctx.beginPath();
  ctx.rect(left, top - 2, right - left, bottom - top + 4);
  ctx.clip();
  if (Number.isFinite(target)) {
    ctx.strokeStyle = amber;
    ctx.setLineDash([2, 4]);
    ctx.beginPath();
    ctx.moveTo(left, y(target));
    ctx.lineTo(right, y(target));
    ctx.stroke();
  }
  if (markers.length) {
    ctx.strokeStyle = '#617982';
    ctx.setLineDash([1, 5]);
    ctx.beginPath();
    for (const [time] of markers) {
      if (time < start || time > end) continue;
      ctx.moveTo(x(time), top);
      ctx.lineTo(x(time), bottom);
    }
    ctx.stroke();
  }
  for (const [i, column] of series.entries()) {
    ctx.strokeStyle = [green, blue, '#d6adf2'][i];
    ctx.lineWidth = 1.7;
    ctx.setLineDash(i === 2 ? [2, 3] : i ? [5, 3] : []);
    ctx.beginPath();
    let last = null;
    for (const row of rows) {
      const value = row[column];
      if (!Number.isFinite(value)) { last = null; continue; }
      hasData = true;
      if (last === null || row[0] - last > stepMs) ctx.moveTo(x(row[0]), y(value));
      else ctx.lineTo(x(row[0]), y(value));
      last = row[0];
    }
    ctx.stroke();
  }
  ctx.restore();
  if (!hasData) {
    ctx.textAlign = 'center';
    ctx.fillText('Waiting for readings', (left + right) / 2, (top + bottom) / 2);
    ctx.textAlign = 'left';
  }
}
