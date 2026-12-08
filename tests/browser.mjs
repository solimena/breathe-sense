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
  assert.equal(await mobile.locator('#scenario option').count(), 18);
  assert.equal(await mobile.locator('#wearable-heart').textContent(), '—');
  assert.match(await mobile.locator('#cycle-time').textContent(), /4\.29 s/);
  await mobile.locator('#consent').check();
  await mobile.locator('#record').check();
  await mobile.locator('#preset').selectOption('6');
  assert.match(await mobile.locator('#cycle-time').textContent(), /10\.00 s/);
  await mobile.locator('#preset').selectOption('14');
  await mobile.locator('#start-form button[type=submit]').click();
  await mobile.waitForFunction(() =>
    Number(document.querySelector('#light').style.backgroundColor.match(/\d+/g)?.at(-1)) > 70);
  await mobile.locator('#play').click();
  await mobile.locator('#advanced summary').click();
  const enhanced = await mobile.locator('#light').evaluate(el => el.style.backgroundColor);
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
      await route.fulfill({ contentType: 'text/event-stream', body: 'data: ' + JSON.stringify(sample) + '\n\n' });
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
