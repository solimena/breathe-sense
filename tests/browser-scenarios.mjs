import assert from 'node:assert/strict';
import { mkdir } from 'node:fs/promises';
import { pathToFileURL } from 'node:url';
import { scenarios, scenarioFrame } from '../web/scenarios.mjs';

const { chromium, webkit } = await import(process.env.BROWSER_MODULE ?
  pathToFileURL(process.env.BROWSER_MODULE) : 'playwright');
const webKit = process.env.BROWSER_ENGINE === 'webkit';
const browser = await (webKit ? webkit : chromium).launch({
  executablePath: process.env.BROWSER_EXECUTABLE || undefined,
  args: webKit ? [] : ['--no-sandbox', '--disable-dev-shm-usage']
});
const origin = process.env.PREVIEW_ORIGIN ?? 'http://127.0.0.1:3000';
const captures = process.env.C12_SCREENSHOTS;
const rgb = page => page.locator('#light').evaluate(el => el.style.backgroundColor);
async function open(url, mobile = webKit) {
  const page = await browser.newPage({
    isMobile: mobile, hasTouch: mobile,
    viewport: mobile ? { width:390, height:844 } : { width:1440, height:900 }
  });
  await page.clock.install();
  await page.goto(url);
  await page.waitForFunction(() => document.getElementById('state').textContent === 'Idle');
  return page;
}
async function run(page, index, fast = true) {
  await page.locator('#scenario').selectOption(String(index));
  await page.locator('#speed').selectOption(fast ? '10' : '1');
  await page.locator('#run-scenario').click();
}
try {
  const page = await open(origin);
  await page.locator('#start-form button[type=submit]').click();
  assert.match(await page.locator('#message').textContent(), /Authorize/);
  await page.locator('#consent').check();
  await page.locator('#target').evaluate(el => { el.value = '5'; });
  await page.locator('#start-form button[type=submit]').click();
  assert.match(await page.locator('#message').textContent(), /endpoint/);
  assert.ok(await page.locator('#advanced').evaluate(el => el.open));
  await page.locator('#target').fill('12');
  await page.locator('#advanced summary').click();
  for (const [index, [id, , frames]] of scenarios.entries()) {
    await run(page, index);
    const first = Array.from({ length: frames }, (_, i) => i).find(i => scenarioFrame(index, i)[9] & 1);
    if (id === 'S05') {
      await page.locator('#stop').click();
      assert.match(await page.locator('#message').textContent(), /No session was active/);
      assert.ok(await page.locator('#play').isDisabled() && await page.locator('#step').isDisabled());
      await page.clock.runFor(3000);
      assert.equal(await rgb(page), 'rgb(0, 0, 0)');
      await run(page, index);
    }
    const dark = first == null || id === 'S15';
    const baseline = first == null ? 0 : scenarioFrame(index, first)[14];
    await page.clock.runFor(Math.ceil((baseline + (first ?? 0) * 100) / 10) + 400);
    await page.locator('#speed').selectOption('1');
    const colors = new Set();
    for (let i = 0; i < 8; i++) {
      await page.clock.runFor(350);
      colors.add(await rgb(page));
    }
    if (dark) assert.deepEqual([...colors], ['rgb(0, 0, 0)'], id);
    else {
      assert.ok(colors.size > 1, id + ' must pulse at 1×');
      for (const color of colors) {
        const [r,g,b] = color.match(/\d+/g).map(Number);
        assert.ok(g >= b && b >= r, id + ' must preserve the participant hue');
      }
    }
    if (id === 'S01') {
      await page.locator('#speed').selectOption('10');
      await page.clock.runFor(4000);
      assert.match(await page.locator('#run-state').textContent(), /^Completed/);
    }
    if (id === 'S15') assert.match(await page.locator('#message').textContent(), /Start refused/);
    if (id === 'S20') assert.match(await page.locator('#observation').textContent(), /Insufficient reference/);
    await page.locator('#stop').click();
    assert.equal(await rgb(page), 'rgb(0, 0, 0)', id);
    assert.match(await page.locator('#run-state').textContent(), /^Stopped/, id);
    console.log(id + ' browser light and stop PASS');
  }
  await page.emulateMedia({ reducedMotion: 'reduce' });
  await run(page, 16, false);
  await page.clock.runFor(700);
  assert.match(await page.locator('#phase-label').textContent(), /static preview/);
  const steadyColor = await rgb(page);
  await page.clock.runFor(1500);
  assert.equal(await rgb(page), steadyColor);
  await page.close();

  if (captures) {
    await mkdir(captures, { recursive: true });
    for (const mobile of [false, true]) {
      const suffix = mobile ? 'mobile' : 'desktop';
      if (process.env.BASELINE_ORIGIN) {
        const before = await open(process.env.BASELINE_ORIGIN, mobile);
        await run(before, 4);
        await before.clock.runFor(3500);
        assert.equal(await rgb(before), 'rgb(0, 0, 0)');
        await before.locator('#speed').selectOption('1');
        let seenPulse = false;
        for (let i = 0; i < 10; i++) {
          await before.clock.runFor(250);
          seenPulse ||= await rgb(before) !== 'rgb(0, 0, 0)';
        }
        assert.ok(seenPulse, 'deployed S05 pulses at 1×');
        await run(before, 0, false);
        await before.clock.runFor(1000);
        assert.equal(await rgb(before), 'rgb(0, 0, 0)');
        await before.screenshot({ path: `${captures}/before-${suffix}.png` });
        await before.close();
      }
      const after = await open(origin, mobile);
      await run(after, 18);
      await after.clock.runFor(22000);
      await after.locator('#speed').selectOption('1');
      await after.locator('#full-trend').check();
      await after.clock.runFor(1600);
      assert.match(await after.locator('#active-timing').textContent(), /accepted 40%/);
      await after.evaluate(() => scrollTo(0, 0));
      await after.screenshot({ path: `${captures}/s19-${suffix}.png` });
      if (!mobile) {
        await after.locator('#events').evaluate(el => { el.parentElement.open = true; });
        await after.locator('#research-title').scrollIntoViewIfNeeded();
        await after.screenshot({ path: `${captures}/s19-timing.png` });
      }
      await after.close();
    }
  }
} finally {
  await browser.close();
}
