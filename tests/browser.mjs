import assert from 'node:assert/strict';
import { mkdir } from 'node:fs/promises';
import { pathToFileURL } from 'node:url';

const { chromium, webkit } = await import(process.env.BROWSER_MODULE ?
  pathToFileURL(process.env.BROWSER_MODULE) : 'playwright');
const browserName = process.env.BROWSER_ENGINE ?? 'chromium';
const browser = await (browserName === 'webkit' ? webkit : chromium).launch({
  executablePath: process.env.BROWSER_EXECUTABLE || undefined, headless: true,
  args: browserName === 'chromium' ? ['--no-sandbox', '--disable-dev-shm-usage'] : []
});
const preview = process.env.PREVIEW_ORIGIN ?? 'http://127.0.0.1:3000';
const local = process.env.DEVICE_UI_ORIGIN ?? 'http://127.0.0.1:3001';
const failures = [];
const errors = page => page.on('pageerror', error => failures.push(error.message));
async function noOverflow(page) {
  const layout = await page.evaluate(() => ({
    viewport: innerWidth,
    width: document.documentElement.scrollWidth,
    overflowing: [...document.querySelectorAll('body *')].filter(el => el.getBoundingClientRect().right > innerWidth + 1)
      .slice(0, 8).map(el => el.tagName + '#' + el.id + '.' + el.className)
  }));
  assert.ok(layout.width <= layout.viewport + 1, JSON.stringify(layout));
}
try {
  const mobile = await browser.newPage({ viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true,
    acceptDownloads: true });
  errors(mobile);
  await mobile.goto(preview);
  await mobile.waitForFunction(() => document.getElementById('state').textContent === 'Idle');
  await noOverflow(mobile);
  assert.equal(await mobile.locator('#advanced').evaluate(el => el.open), false);
  assert.equal(await mobile.locator('#results').evaluate(el => el.open), false);
  assert.equal(await mobile.locator('#diagnostic-summary').textContent(), '');
  assert.equal(await mobile.locator('#breathing-chart').isVisible(), true);
  assert.equal(await mobile.locator('#heart-chart').isVisible(), true);
  const heartBounds = await mobile.locator('#heart-chart').boundingBox();
  assert.ok(heartBounds.y + heartBounds.height <= 844, JSON.stringify(heartBounds));
  assert.match(await mobile.locator('#heart-chart').getAttribute('aria-label'), /radar vs wearable/i);
  assert.match(await mobile.locator('#breathing-chart').getAttribute('aria-label'), /measured vs guide/i);
  assert.equal(await mobile.locator('#run-scenario').isVisible(), true);
  assert.equal(await mobile.locator('#scenario option').count(), 22);
  assert.equal(await mobile.locator('#wearable-heart').textContent(), '—');
  assert.match(await mobile.locator('#cycle-time').textContent(), /4\.29 s/);
  await mobile.locator('#consent').check();
  await mobile.locator('#record').check();
  await mobile.locator('#preset').selectOption('6');
  assert.match(await mobile.locator('#cycle-time').textContent(), /10\.00 s/);
  await mobile.locator('#preset').selectOption('14');
  await mobile.locator('#start-form button[type=submit]').click();
  await mobile.waitForFunction(() =>
    Number(document.querySelector('#light').style.backgroundColor.match(/\d+/g)?.at(1)) > 70);
  await mobile.locator('#play').click();
  await mobile.locator('#advanced summary').click();
  const enhanced = await mobile.locator('#light').evaluate(el => el.style.backgroundColor);
  // Robust RR/HR conditioning from the shared WASM core: originals, conditioned line, visible status and controls.
  await mobile.locator('#play').click();   // the lab was paused above: resume so synthetic time (and vendor scalars) advance
  await mobile.waitForFunction(() => { const c = document.querySelector('#robust-lab canvas'); return c?.dataset.robust && JSON.parse(c.dataset.robust).series.original >= 3; }, null, { timeout: 90000 });
  assert.match(await mobile.locator('#robust-lab').textContent(), /Hampel filter .* window 20 s .* accepted .* coverage .* status/s);
  assert.ok(await mobile.locator('#robust-lab .robust-controls input').count() >= 16);
  await mobile.locator('#play').click();   // pause again, as before
  await mobile.locator('#led-mode').selectOption('raw');
  assert.notEqual(await mobile.locator('#light').evaluate(el => el.style.backgroundColor), enhanced);
  await mobile.waitForFunction(() =>
    /ambient cap/.test(
      document.getElementById('led-diagnostics').textContent
    )
  );
  assert.match(await mobile.locator('#led-diagnostics').textContent(), /ambient cap/);
  await mobile.locator('#stop').click();
  assert.equal(await mobile.locator('#light-halo').evaluate(el => el.style.background), 'none');
  await mobile.locator('#results summary').click();
  await mobile.waitForFunction(() =>
    document.getElementById('report-body').textContent.includes(' · Stop'));
  await mobile.evaluate(() => { window.print = () => { window.printed = true; }; });
  await mobile.getByRole('button', { name: 'Print / PDF' }).click();
  assert.ok(await mobile.evaluate(() => window.printed));
  for (const label of ['CSV', 'JSON', 'NDJSON']) {
    const [file] = await Promise.all([mobile.waitForEvent('download'), mobile.getByRole('button', { name: label, exact: true }).click()]);
    assert.match(file.suggestedFilename(), new RegExp('\.' + label.toLowerCase() + '$'));
  }
  const [trace] = await Promise.all([mobile.waitForEvent('download'), mobile.locator('#trace').click()]);
  await mobile.locator('#record').check();
  await mobile.locator('#import-trace').setInputFiles(await trace.path());
  await mobile.waitForFunction(() => document.getElementById('message').textContent.includes('Replay finished'));
  // A trace can end with an authorized session still active.
  const sessionFrame = [14, 75, 5, 0, 0, 0, 40, 3, 1, 3, 14, 12, .5, 600000, 0, 0, 0];
  for (const [command, reason, length] of [['stop', 'Stop', 1], ['discomfort', 'Discomfort', 24000]]) {
    if (length > 1) {
      await mobile.locator('#speed').evaluate(select => {
        select.add(new Option('Regression test batch', '24001', true, true));
      });
    }
    const frames = Array(length - 1).fill(sessionFrame.map((value, i) => i === 9 ? 0 : value));
    frames.push(sessionFrame);
    await mobile.locator('#record').check();
    await mobile.locator('#import-trace').setInputFiles({
      name: 'active-session.json',
      mimeType: 'application/json',
      buffer: Buffer.from(JSON.stringify({ schema_version: 1, simulated: true, seed: 713, recording: true, frames }))
    });
    await mobile.waitForFunction(() => document.getElementById('message').textContent === 'Replay finished.' &&
      document.getElementById('state').textContent === 'Fixed pace');
    assert.ok(await mobile.locator('#play').isDisabled());
    assert.match(await mobile.locator('#phase-label').textContent(), /^Paused/);
    await mobile.locator('#' + command).click();
    assert.equal(await mobile.locator('#state').textContent(), 'Idle');
    assert.equal(await mobile.locator('#reason').textContent(), reason);
    assert.equal(await mobile.locator('#light').evaluate(el => el.style.backgroundColor), 'rgb(0, 0, 0)');
    assert.match(await mobile.locator('#report-body').textContent(), new RegExp(` · ${reason}`));
  }
  await noOverflow(mobile);
  // Drive browser wall time independently of the fixed synthetic step.
  const timing = await browser.newPage({ viewport: { width: 1440, height: 900 } });
  errors(timing);
  await timing.clock.install();
  await timing.goto(preview);
  await timing.waitForFunction(() => document.querySelector('#state').textContent === 'Idle');
  const elapsed = async () => parseFloat(await timing.locator('#elapsed').textContent());
  const desktopHeart = await timing.locator('#heart-chart').boundingBox();
  assert.ok(desktopHeart.y + desktopHeart.height <= 900);
  let startTime = await elapsed();
  await timing.clock.runFor(2000);
  assert.ok(Math.abs(await elapsed() - startTime - 2) <= .4, '1× speed');
  await timing.locator('#speed').selectOption('10');
  startTime = await elapsed();
  await timing.clock.runFor(2000);
  assert.ok(Math.abs(await elapsed() - startTime - 20) <= 3, '10× speed');
  assert.equal(await timing.locator('#speed-notice').isVisible(), true);
  await timing.evaluate(() => {
    Object.defineProperty(document, 'hidden', { configurable: true, value: true });
    document.dispatchEvent(new Event('visibilitychange'));
  });
  startTime = await elapsed();
  await timing.clock.runFor(2000);
  assert.equal(await elapsed(), startTime);
  await timing.evaluate(() => {
    delete document.hidden;
    document.dispatchEvent(new Event('visibilitychange'));
  });
  await timing.locator('#play').click();
  startTime = await elapsed();
  await timing.clock.runFor(2000);
  assert.equal(await elapsed(), startTime);
  await timing.close();
  const desktop = await browser.newPage({ viewport: { width: 1440, height: 900 }, acceptDownloads: true });
  errors(desktop);
  const mutations = [];
  const sample = Array(40).fill(null);
  Object.assign(sample, { 0: 1000, 1: 0, 2: 0, 20: 0, 21: 0, 24: 0, 28: 1, 29: 1, 30: 0 });
  // Real device row format with advancing time and varying values, so the live charts have curves.
  let eventCount = 0;
  const liveSample = () => {
    const n = eventCount++;
    const t = 1000 + 600 * n;
    return Object.assign(Array(40).fill(null), { 0: t, 1: 0, 2: 0, 3: 12, 4: (n * .45) % 6.28, 6: 12 + Math.sin(n / 3), 8: 70 + 3 * Math.cos(n / 4),
      10: Math.sin(n / 2), 11: Math.sin(n / 2 + .3), 20: 0, 21: 0, 24: 0, 28: 1, 29: 1, 30: 1, 38: 11 + Math.sin(n / 5) });
  };
  await desktop.route('**/api/v1/**', async route => {
    const req = route.request();
    const endpoint = new URL(req.url()).pathname.split('/').at(-1);
    assert.equal(req.headers().authorization, 'Bearer synthetic-browser-test');
    if (req.method() === 'POST') {
      assert.equal(req.headers()['x-breathesense'], '1');
      mutations.push(endpoint);
      await route.fulfill({ status: 202, json: {} });
      return;
    }
    if (endpoint === 'events') {
      await route.fulfill({ contentType: 'text/event-stream', body: 'data: ' + JSON.stringify(eventCount < 0 ? sample : liveSample()) + '\n\n' });
    } else if (endpoint === 'diag') {
      await route.fulfill({ json: { schema_version: 1, now_ms: 1000 + 600 * eventCount, session: { active: false, elapsed_ms: 91000, uptime_ms: 400000,
        termination_reason: 8, terminated_at_ms: 900 },
        led: { guidance: { white: '#FFFFFF', green: '#20FF40' }, command_rgb: [0, 3, 2], written_rgb: [0, 3, 2], intensity: .4, ceiling_luma_code: 10,
          ambient_luma_code: 10, startup_gain: 1, color_mix: 1, render_hz: 100, render_writes: 5, render_overruns: 0, render_max_jitter_us: 90, render_max_write_us: 800, render_failures: 0, render_consecutive_failures: 0, render_blocked_before_send: 0, render_late_dark: 0, transport: 'rmtWrite timeout 4 ms, explicit GRB' },
        ambient: { lux_raw: 12, lux_effective: 12, self_illumination_estimate: 0 },
        acquisition: { raw_good: true, debounced_good: false, candidate: true, blocker: 'none', dwell_ms: 3200, dwell_up_required_ms: 8000,
          dwell_down_required_ms: 4000, dwell_resets: 1, interruptions: 1, last_interruption_blocker: 'presence_expired', cycles: 5, period_spread: .1,
          spread_limit: .25, presence_expiry_ms: 5000 },
        radar: { signal: 'stale', acquisition_good: false, waveform_age_ms: 2500, waveform_hz: 10, gap_ms: 700, presence_seen: true,
          presence_fresh: false, presence_age_ms: 9000, raw: { rx_ms: 900, rx_uncertainty_ms: 20, drain_limited: 0 }, estimate: { cycles: 2, period_spread: .1, phase: { value: (eventCount * .4) % 6.28, quality: 'unverified' } },
          counters: { waveform_frames: 9, presence_frames: 1, same_tick_samples: 0, non_finite: 0, estimator_resets: 1, scalar_no_estimate: 0,
            scalar_out_of_range: 0, malformed: 0, gaps: 0, duplicates: 0, presence_interval_min_ms: 0, presence_interval_max_ms: 0 } },
        firmware_report: { raw: 0 } } });
    } else if (endpoint === 'history') {
      await route.fulfill({ json: ['facefeed'] });
    } else if (endpoint === 'ble') {
      await route.fulfill({ json: { status: 'select', malformed: 0,
        candidates: [{ id: 1, label: 'Synthetic HRS', advertisesHrs: true }] } });
    } else await route.fulfill({ json: {} });
  });
  await desktop.goto(local);
  await desktop.locator('#code').fill('synthetic-browser-test');
  await desktop.locator('#login button').click();
  await desktop.waitForFunction(() => document.getElementById('state').textContent === 'Idle');
  await desktop.locator('#pace').fill('14');
  await desktop.locator('#consent').check();
  await desktop.locator('#start-form button[type=submit]').click();
  await desktop.locator('#stop').click();
  await desktop.locator('#candidates option').waitFor({ state: 'attached' });
  await desktop.locator('#subject').check();
  await desktop.locator('#connect').click();
  assert.deepEqual(mutations, ['start', 'stop', 'ble']);
  await desktop.waitForFunction(() => document.getElementById('acq').textContent.startsWith('Stale data'));
  assert.match(await desktop.locator('#session-info').textContent(), /session elapsed 1:31 .*Stop/);
  assert.match(await desktop.locator('#led-text').textContent(), /#FFFFFF → #20FF40/);
  assert.equal(await desktop.locator('#plots-main canvas, #plots-secondary canvas').count(), 5);
  // Rendered curves, not just canvases: summary of plotted points and real non-background pixels.
  await desktop.waitForFunction(() => document.querySelectorAll('#plots-main canvas, #plots-secondary canvas').length === 5 &&
    [...document.querySelectorAll('#plots-main canvas, #plots-secondary canvas')].every(c => c.dataset.plot && JSON.parse(c.dataset.plot).series.some(s => s.points >= 4)));
  const charts = await desktop.evaluate(() => [...document.querySelectorAll('#plots-main canvas, #plots-secondary canvas')].map(canvas => {
    const summary = JSON.parse(canvas.dataset.plot);
    const { data, width, height } = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height);
    const background = [0xf2, 0xf8, 0xf5];
    let curve = 0;
    for (let y = 18; y < 141; y++) for (let x = 44; x < 811; x++) {
      const i = 4 * (y * width + x);
      // series colours are saturated and clearly differ from the pale background and dark text
      const spread = Math.max(data[i], data[i + 1], data[i + 2]) - Math.min(data[i], data[i + 1], data[i + 2]);
      if (spread > 40 && Math.abs(data[i] - background[0]) + Math.abs(data[i + 1] - background[1]) + Math.abs(data[i + 2] - background[2]) > 60) curve++;
    }
    return { title: summary.title, low: summary.low, high: summary.high, series: summary.series, curve };
  }));
  assert.equal(charts.length, 5);
  for (const chart of charts) {
    assert.ok(Number.isFinite(chart.low) && Number.isFinite(chart.high) && chart.high > chart.low, `${chart.title}: axes ${chart.low} ${chart.high}`);
    assert.ok(chart.curve > 60, `${chart.title}: only ${chart.curve} curve pixels were drawn`);
  }
  const byTitle = Object.fromEntries(charts.map(c => [c.title, c]));
  assert.ok(byTitle['Respiratory rate by source'].series.filter(s => s.points > 0).length >= 3);
  assert.ok(byTitle['Heart rate by source'].series[0].points > 0);
  assert.ok(byTitle['Respiratory phase (0–2π)'].series[0].points > 0 && byTitle['Respiratory phase (0–2π)'].series[1].points === 0);
  assert.match(await desktop.locator('#acq-detail').textContent(), /Raw acquisition \(instantaneous\)good/);
  assert.match(await desktop.locator('#acq-detail').textContent(), /Displayed colour state \(debounced\)white/);
  assert.equal(await desktop.locator('#palette, #palette-next, #palette-active').count(), 0);   // no palette selection exists
  assert.match(await desktop.locator('#diag-list').textContent(), /not a verified bound on sample age/);
  assert.match(await desktop.locator('#diag-list').textContent(), /dark after in-flight 0/);
  await noOverflow(desktop);
  await desktop.setViewportSize({ width: 375, height: 812 });
  await noOverflow(desktop);
  assert.deepEqual(failures, []);
  if (process.env.BROWSER_SCREENSHOTS) {
    await mkdir(process.env.BROWSER_SCREENSHOTS, { recursive: true });
    await mobile.screenshot({ path: process.env.BROWSER_SCREENSHOTS + '/virtual-lab-mobile.png', fullPage: true });
    await desktop.screenshot({ path: process.env.BROWSER_SCREENSHOTS + '/dashboard-mobile.png', fullPage: true });
  }
  console.log(`Browser ${browserName}: live WASM, 390 px preview, device API fixture, 1440/375 px dashboard, stop, replay, PDF action and exports PASS`);
} finally {
  await browser.close();
}
