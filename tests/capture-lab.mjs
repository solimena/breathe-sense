import { mkdir } from 'node:fs/promises';
import { pathToFileURL } from 'node:url';

const [stage, directory, origin] = process.argv.slice(2);
if (!['before', 'after'].includes(stage) || !directory || !origin)
  throw new Error('Usage: node tests/capture-lab.mjs before|after output-directory URL');
const { chromium } = await import(process.env.BROWSER_MODULE ?
  pathToFileURL(process.env.BROWSER_MODULE) : 'playwright');
await mkdir(directory, { recursive: true });
const browser = await chromium.launch({
  executablePath: process.env.BROWSER_EXECUTABLE || undefined,
  args: ['--no-sandbox', '--disable-dev-shm-usage']
});
try {
  for (const [size, width, height] of [['desktop', 1440, 900], ['mobile', 390, 844]]) {
    const mobile = size === 'mobile';
    const page = await browser.newPage({ viewport: { width, height }, isMobile: mobile, hasTouch: mobile });
    await page.goto(origin);
    await page.waitForFunction(() => document.getElementById('state').textContent === 'Idle');
    const sample = [14,75,8,.015,0,.02,40,19,1,0,14,12,.5,300000,0,0,0];
    const frames = Array.from({ length: 322 }, (_, index) =>
      sample.map((value, field) => field === 9 && index === 0 ? 3 : value));
    const advanced = page.locator('#advanced');
    if (stage === 'after') await advanced.evaluate(el => { el.open = true; });
    await page.locator('#speed').selectOption('10');
    await page.locator('#import-trace').setInputFiles({
      name: 'same-synthetic-session.json', mimeType: 'application/json',
      buffer: Buffer.from(JSON.stringify({ schema_version: 1, simulated: true, seed: 713, recording: false, frames }))
    });
    await page.waitForFunction(() => document.getElementById('message').textContent.includes('Replay finished.'));
    await page.locator('#speed').selectOption('1');
    if (stage === 'after') await advanced.evaluate(el => { el.open = false; });
    await page.evaluate(() => scrollTo(0, 0));
    await page.screenshot({ path: `${directory}/${stage}-${size}.png`, animations: 'disabled' });
    await page.close();
  }
} finally {
  await browser.close();
}
