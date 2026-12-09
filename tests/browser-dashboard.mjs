// Responsive dashboard check (WP-02). Uses a synthetic device API fixture; this is a browser layout test, not a hardware result.
import assert from 'node:assert/strict';
import { mkdir } from 'node:fs/promises';
import { pathToFileURL } from 'node:url';

const { chromium } = await import(process.env.BROWSER_MODULE ? pathToFileURL(process.env.BROWSER_MODULE) : 'playwright');
const browser = await chromium.launch({ executablePath: process.env.BROWSER_EXECUTABLE || undefined, headless: true, args: ['--no-sandbox', '--disable-dev-shm-usage'] });
const origin = process.env.DEVICE_UI_ORIGIN ?? 'http://127.0.0.1:3001';
const widths = [320, 390, 768, 1024, 1440];
const failures = [];
let variant = 'normal', events = 0;
const posts = [];

const stats = (hz, p95, max, n = 800) => ({ n, hz, mean_us: 1e6 / hz, p50_ms: 10, p95_ms: p95, p99_ms: p95 + 1, max_us: max, max_at_ms: 4200, max_flags: 1, missed: max > 20000 ? 2 : 0 });
const robustMetric = (name, base, spike, unit) => {
  const records = Array.from({ length: 6 }, (_, i) => { const k = Math.max(1, events - 5 + i), bad = k % 7 === 0, v = base + Math.sin(k / 3) * .3;
    return [k, 120000 + k * 600, bad ? spike : v, v + .2, v + .1, v, base, .3, bad ? 1 : 0, 12, .9]; });
  return { name, status: 'ok', algorithm: 'hampel', window_ms: 20000, epsilon: .5, threshold: 4.5, min_count: 4, min_coverage: .6, observations: events, count: 12, coverage: .9,
    suspicious_total: Math.floor(events / 7), out_of_domain_total: 0, out_of_order_total: 0, level_changes: 0, age_ms: 300, original: base, selected: base + .1, mean: base, median: base, hampel: base,
    reference: base, mad: .3, baseline: { established: false, median: null, mad: null }, records };
};
const diag = () => {
  const long = variant === 'long', missing = variant === 'missing', acquiring = variant === 'acquiring', ended = variant === 'ended';
  const t = events * 600;
  return {
    schema_version: 1, now_ms: 120000 + t,
    session: { active: !ended, elapsed_ms: 92000 + t, uptime_ms: 400000, duration_ms: 300000, stage: 1, last_loop_gap_ms: 20, max_loop_gap_ms: 166, baseline_ms: 0, post_ms: 0,
      ...(ended ? { termination_reason: 8, terminated_at_ms: 100, termination: { reason: 8, elapsed_ms: 92000, presence: 1, presence_age_ms: 300, fault_cause: 0, renderer_age_ms: 10, loop_gap_ms: 20, raw_good: true, dark_intervals_before: 0 } } : {}) },
    led: { guidance: { white: '#FFFFFF', green: '#20FF40' }, command_rgb: [20, 27, 22], written_rgb: [20, 27, 22], intensity: .4, ceiling_luma_code: 96,
      ambient_luma_code: 32, levels_white: 32, levels_green: 34, level_top: 32, requested_level: 25.4, min_fraction: 0, dither: false, startup_gain: 1, color_mix: acquiring ? 0 : 1,
      render_hz: 100, render_writes: 5000, render_overruns: 0, render_max_jitter_us: 2100, render_max_write_us: 800, render_failures: 0, render_blocked_before_send: 0, render_late_dark: 0,
      dark: { frames: [0, 0, 0, 0, 3100, 0, 0, 0, 0], intervals: 0, longest_ms: 0, last_cause: 0 } },
    ambient: missing ? {} : { lux_raw: 0, lux_effective: 0, self_illumination_estimate: 0 },
    acquisition: { raw_good: !acquiring, debounced_good: !acquiring, candidate: !acquiring, blocker: acquiring ? 'warming_up' : 'none', dwell_ms: 3200, dwell_up_required_ms: 8000, dwell_down_required_ms: 4000,
      dwell_resets: 1, interruptions: 1, last_interruption_blocker: 'presence_expired', cycles: 5, period_spread: .1, spread_limit: .25, presence_expiry_ms: 5000 },
    radar: { signal: acquiring ? 'warming_up' : long ? 'unsupported_range' : 'unverified', acquisition_good: !acquiring, waveform_age_ms: 90, waveform_hz: 10, gap_ms: 700, presence_seen: true, presence_fresh: true, presence_age_ms: 900,
      raw: { rx_ms: 900, rx_uncertainty_ms: 20, drain_limited: 0 }, estimate: { cycles: 5, period_spread: .1, phase: { value: (events * .4) % 6.28 } },
      counters: { waveform_frames: 9000, presence_frames: 120, same_tick_samples: 0, non_finite: 0, estimator_resets: 1, scalar_no_estimate: 0, scalar_out_of_range: 0, malformed: 0, gaps: 0, duplicates: 0, presence_interval_min_ms: 900, presence_interval_max_ms: 1100 } },
    power: { memory: { heap_largest_block: 90000, stacks: [{ task: 'control', size: 6144, min_free: 1800 }, { task: 'usb', size: 3072, min_free: 400 }] }, cpu_mhz: 160, control_busy_avg_us: 180, control_busy_max_us: 900, render_busy_avg_us: 300, render_busy_max_us: 1200, wakes: { control: 20000, render: 40000, lux: 400, usb: 10, web: 100, ble: 0 }, heap_free: 140000, heap_min_free: 120000, chip_temp_c: 38 },
    robust: { observational_only: true, bypassed: variant === 'bypassed', cost_us: { last: 80, max: 210 }, rr: robustMetric('RR', 12, 30), hr: robustMetric('HR', 70, 150) },
    cycle: { valid: true, available_codes: 32, distinct_nonzero: 31, peak_code: 32, zero_plateau_ms: 190, peak_plateau_ms: 460, cycle_ms: 5000, extra_reversals: 0, requested_peak: 32.1, transmitted_peak_rgb: [32, 32, 32] },
    timing: { flags: 'bit 0 access point on, 1 HTTP, 2 recording, 3 USB, 4 session start', render: { startup: stats(96, 14, 169854, 1200), steady: stats(100, 10, 11500), wifi_activation: stats(99, 12, 24000, 300), dashboard: stats(100, 11, 12500) }, control: { startup: stats(48, 40, 166000, 700), steady: stats(50, 20, 21000), wifi_activation: stats(50, 22, 30000, 150) } },
    firmware_report: long ? { raw: 0x1234, candidate_decode: 'V' + 'ery-long-unbroken-firmware-revision-string-'.repeat(6) } : { raw: 0 }
  };
};
const row = n => {
  const t = 120000 + n * 600, r = Array(40).fill(null);
  Object.assign(r, { 0: t, 1: 1, 2: 1, 3: 12, 4: (n * .45) % 6.28, 6: 12 + Math.sin(n / 3), 8: 70 + 3 * Math.cos(n / 4), 9: 71 + 2 * Math.cos(n / 5), 10: Math.sin(n / 2), 11: Math.sin(n / 2 + .3),
    20: 1, 21: 1, 24: 0, 28: 1, 29: 1, 30: 1, 31: 0, 32: 0, 33: 0, 34: 0, 35: 0, 38: 11.6 + Math.sin(n / 5), 39: 0x2a });
  if (variant === 'missing') { r[6] = r[8] = r[9] = r[38] = NaN; r[6] = null; r[8] = null; r[9] = null; r[38] = null; }
  return r;
};
const longText = 'unbrokenLongTokenWithoutAnySpacesToTestWrapping'.repeat(5);

async function open(width, height = 900) {
  const page = await browser.newPage({ viewport: { width, height }, isMobile: width < 700, hasTouch: width < 700 });
  page.on('pageerror', error => failures.push(error.message));
  await page.route('**/api/v1/**', async route => {
    const request = route.request(), endpoint = new URL(request.url()).pathname.split('/').at(-1);
    if (request.method() === 'POST') { posts.push([endpoint, request.postData()]); await route.fulfill({ status: 202, json: {} }); return; }
    if (endpoint === 'events') { events++; await route.fulfill({ contentType: 'text/event-stream', body: 'data: ' + JSON.stringify(row(events)) + '\n\n' }); }
    else if (endpoint === 'diag') await route.fulfill({ json: diag() });
    else if (endpoint === 'ledcurve') {
      const level = Array.from({ length: 160 }, (_, i) => Math.max(0, Math.round(16 + 16 * Math.sin(i * 2 * Math.PI / 62 - 1.6))));
      await route.fulfill({ json: { step_ms: 80, count: 160, green: true, level, requested: level.map(v => v + .3) } });
    } else if (endpoint === 'history') await route.fulfill({ json: variant === 'long' ? [longText] : ['facefeed'] });
    else if (endpoint === 'ble') await route.fulfill({ json: { status: variant === 'long' ? longText : 'select', malformed: 0, candidates: [{ id: 1, label: variant === 'long' ? longText : 'Heart-rate strap', advertisesHrs: true }] } });
    else if (endpoint === 'standalone') await route.fulfill({ json: { persisted: 'none', profile: true, profilePace: 12, resetClass: 0, bootReason: 0, outcome: 2 } });
    else await route.fulfill({ json: {} });
  });
  await page.goto(origin);
  await page.locator('#code').fill('synthetic');
  await page.locator('#login button').click();
  await page.waitForFunction(() => document.getElementById('state').textContent === 'Guiding' || document.getElementById('state').textContent.length > 0);
  await page.waitForFunction(() => document.querySelectorAll('#plots-main canvas, #plots-secondary canvas').length === 5 && document.getElementById('led-detail').children.length > 3);
  return page;
}
async function layout(page, label) {
  const result = await page.evaluate(() => {
    const vw = innerWidth;
    const over = [...document.querySelectorAll('body *')].filter(el => { const r = el.getBoundingClientRect(); return r.width && (r.right > vw + 1 || r.left < -1); }).slice(0, 6).map(el => el.tagName + '#' + el.id + '.' + el.className);
    const blocks = [...document.querySelectorAll('#care > *')].filter(el => el.offsetParent).map(el => ({ id: el.id, ...el.getBoundingClientRect().toJSON() }));
    const overlaps = [];
    blocks.forEach((a, i) => blocks.slice(i + 1).forEach(b => { if (a.left < b.right - 1 && b.left < a.right - 1 && a.top < b.bottom - 1 && b.top < a.bottom - 1) overlaps.push([a.id, b.id]); }));
    return { vw, scroll: document.documentElement.scrollWidth, over, overlaps };
  });
  assert.ok(result.scroll <= result.vw + 1, `${label}: horizontal scroll ${JSON.stringify(result)}`);
  assert.deepEqual(result.over, [], `${label}: overflowing elements`);
  assert.deepEqual(result.overlaps, [], `${label}: overlapping blocks`);
}

try {
  for (const width of widths) {
    variant = 'normal';
    const page = await open(width);
    await layout(page, `${width}px normal`);
    // reading order: overview, then main charts, then secondary charts and technical sections
    const order = await page.evaluate(() => ['overview', 'main-charts', 'secondary-charts', 'technical'].map(id => document.getElementById(id).getBoundingClientRect().top));
    assert.ok(order[0] < order[1] && order[1] < order[3], `${width}px: section order ${order}`);
    const overview = await page.locator('#stats').textContent();
    for (const label of ['Guide breaths/min', 'Estimated breaths/min', 'Radar HR', 'BLE HR', 'Elapsed', 'Remaining']) assert.ok(overview.includes(label), `${width}px: overview lacks ${label}`);
    // robust conditioning: originals and conditioned series, markers, visibility controls, visible algorithm/window/count/coverage/status
    await page.waitForFunction(() => { const c = document.querySelector('#chart-rr canvas'); return c?.dataset.robust && JSON.parse(c.dataset.robust).series.selected >= 2; });
    const robust = await page.evaluate(() => ({ rr: JSON.parse(document.querySelector('#chart-rr canvas').dataset.robust), hr: JSON.parse(document.querySelector('#chart-hr canvas').dataset.robust),
      text: document.getElementById('chart-rr').textContent, boxes: document.querySelectorAll('#chart-rr .robust-controls input').length }));
    assert.ok(robust.rr.series.original >= robust.rr.series.selected && robust.rr.series.original >= 2, `${width}px: originals drawn`);
    assert.equal(robust.rr.series.mean, 0, 'comparison series are off by default');
    for (const needle of ['Hampel', 'window 20 s', 'accepted', 'coverage', 'status ok', 'not a target']) assert.ok(robust.text.includes(needle), `${width}px: robust chart text lacks ${needle}`);
    assert.ok(robust.boxes >= 8, 'series visibility controls');
    await page.locator('#chart-rr input[data-series=mean]').check();
    await page.waitForFunction(() => JSON.parse(document.querySelector('#chart-rr canvas').dataset.robust).series.mean >= 1);
    await page.locator('#chart-rr input[data-series=original]').uncheck();
    await page.waitForFunction(() => JSON.parse(document.querySelector('#chart-rr canvas').dataset.robust).series.original === 0);
    await page.locator('#chart-rr input[data-series=original]').check();
    assert.ok((await page.locator('#stats').textContent()).includes('Conditioned breaths/min'), 'conditioned value in overview, original retained');
    assert.equal(await page.locator('#stop').isVisible(), true);
    assert.equal(await page.locator('#stop2').isVisible(), true);
    for (const id of ['tech-led', 'tech-acq', 'tech-power', 'standalone', 'tech-session', 'tech-other']) assert.equal(await page.locator('#' + id).evaluate(el => el.open), false, `${id} starts collapsed`);
    assert.equal(await page.locator('#palette, #palette-next').count(), 0);
    // expand everything: open state must survive live updates and layout must still hold
    await page.evaluate(() => document.querySelectorAll('details').forEach(d => { d.open = true; }));
    const before = events;
    await page.waitForTimeout(1700);
    assert.ok(events > before + 1, 'live updates continued');
    assert.equal(await page.locator('details[open]').count() >= 7, true, `${width}px: sections stay open during updates`);
    assert.ok((await page.locator('#power-detail').textContent()).includes('Stack free at deepest point · control'), 'stack high-water marks shown');
    const led = await page.locator('#led-detail').textContent();
    for (const needle of ['#FFFFFF → #20FF40', 'Native levels available now', '32 / 34', 'Levels used last cycle', '31 / 32', 'Renderer interval, steady state', 'Renderer interval, first 15 s', 'Worst control gap']) assert.ok(led.includes(needle), `${width}px: LED diagnostics lack "${needle}"`);
    await page.waitForFunction(() => { const c = document.getElementById('led-curve'); return c.dataset.plot && JSON.parse(c.dataset.plot).points >= 100; });
    await layout(page, `${width}px expanded`);
    if (width === 390 || width === 1440) {
      if (process.env.BROWSER_SCREENSHOTS) {
        await mkdir(process.env.BROWSER_SCREENSHOTS, { recursive: true });
        await page.evaluate(() => document.querySelectorAll('details').forEach(d => { d.open = false; }));
        await page.waitForTimeout(700);
        await page.screenshot({ path: `${process.env.BROWSER_SCREENSHOTS}/dashboard-${width}-overview.png`, fullPage: true });
        await page.evaluate(() => { for (const id of ['tech-led']) document.getElementById(id).open = true; });
        await page.waitForTimeout(900);
        await page.locator('#technical').screenshot({ path: `${process.env.BROWSER_SCREENSHOTS}/dashboard-${width}-led-diagnostics.png` });
      }
    }
    if (width === 1024) {   // diagnostic bypass posts to the device and never to the session controls
      await page.evaluate(() => { document.getElementById('tech-robust').open = true; });
      await page.locator('#robust-toggle').click();
      await page.waitForFunction(() => true);
      assert.ok(posts.some(([endpoint, body]) => endpoint === 'robust' && String(body).includes('mode=off')), 'bypass request sent');
    }
    await page.close();
  }

  // calibration controls reach the device as bounded parameters; palette selection is gone
  variant = 'normal';
  let page = await open(390);
  await page.locator('#calibration summary').click();
  await page.locator('#ceiling').fill('64');
  await page.locator('#pace').fill('12');
  await page.locator('#consent').check();
  await page.locator('#start-form button[type=submit]').click();
  await page.waitForFunction(() => true);
  await page.waitForTimeout(300);
  const start = posts.find(([endpoint]) => endpoint === 'start');
  assert.ok(start, 'start was posted');
  const body = new URLSearchParams(start[1]);
  assert.equal(body.get('ceiling'), '64');
  assert.equal(body.has('dark'), false);   // no dark-room fraction exists
  assert.equal(body.get('dither'), '0');
  assert.equal(body.has('palette'), false);
  assert.equal(body.has('minimum'), false);   // laboratory floor stays off unless typed
  assert.match(await page.locator('#guidance-text').textContent(), /#FFFFFF .*#20FF40/);
  assert.equal(await page.locator('#swatch-green').evaluate(el => getComputedStyle(el).backgroundColor), 'rgb(32, 255, 64)');
  await page.close();

  for (const v of ['long', 'missing', 'acquiring', 'ended']) {
    variant = v;
    for (const width of [320, 768, 1440]) {
      page = await open(width);
      await page.evaluate(() => document.querySelectorAll('details').forEach(d => { d.open = true; }));
      await page.waitForTimeout(800);
      await layout(page, `${width}px ${v}`);
      if (v === 'missing') assert.match(await page.locator('#stats').textContent(), /BLE HR—/);
      if (v === 'acquiring') assert.match(await page.locator('#acq').textContent(), /Estimator warming up/);
      if (v === 'ended') assert.match(await page.locator('#session-detail').textContent(), /STOP \(user\)/);
      await page.close();
    }
  }
  assert.deepEqual(failures, []);
  console.log(`Dashboard browser: ${widths.join('/')} px, long strings, missing values, acquisition, termination, expand/collapse, live updates and calibration PASS (synthetic fixture)`);
} finally {
  await browser.close();
}
