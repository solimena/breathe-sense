// Static policy checks on the firmware sources that cannot run on the host: Wi-Fi stays off unless the
// owner types "enable" over USB; nothing in the standalone start path enables it, and the standalone
// arm uses explicit NVS error codes. These are source-level guards, not behavioural evidence.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const read = path => readFileSync(new URL('../' + path, import.meta.url), 'utf8');
const main = read('firmware/main.cpp'), web = read('firmware/web.cpp'), nvs = read('firmware/standalone_nvs.hpp');

test('Wi-Fi is enabled only by the explicit USB enable command', () => {
  const assignments = [...web.matchAll(/enableRequested\s*=\s*true/g)];
  assert.equal(assignments.length, 1);
  assert.match(web, /!strcmp\(line, "enable"\)\) enableRequested = true/);
  assert.doesNotMatch(main, /enableRequested|WiFi\.|softAP/);
  assert.match(web, /WiFi\.mode\(WIFI_AP\)/);   // only inside the enable branch of runWeb
  assert.equal([...web.matchAll(/WiFi\.mode\(/g)].length, 1);
});

test('standalone path never starts BLE pairing or recording', () => {
  assert.match(main, /boot\.config\.palette = led::PaletteId::BenchGreenWhite;/);
  assert.doesNotMatch(main.slice(main.indexOf('StartSource::Boot) {'), main.indexOf('StartSource::Manual')), /record|raw|ble/i);
});

test('NVS store distinguishes not-found from storage errors and commits', () => {
  assert.match(nvs, /ESP_ERR_NVS_NOT_FOUND\) return bs::standalone::ReadResult::Absent/);
  assert.match(nvs, /err != ESP_OK\) return bs::standalone::ReadResult::Failed/);
  assert.equal([...nvs.matchAll(/nvs_commit/g)].length, 2);
  assert.doesNotMatch(nvs, /Preferences/);
});

test('control loop uses the shared arbiter and reports started only on controller acceptance', () => {
  assert.match(main, /startup\.decide\(tick\)/);
  assert.match(main, /startup\.result\(current\.guide\.reason == Reason::Started\)/);
  assert.doesNotMatch(main, /rgbLedWriteOrdered\(/.source ? /rgbLedWriteOrdered\(1,/ : /x/);
});

test('renderer snapshot carries the always-lit minimum and dither; dark causes are logged and published', () => {
  assert.match(main, /settings\.config\.minimum, settings\.config\.dither\}/);
  assert.match(main, /darkLog\.observe\(snap\.active, result\.frame, t0\)/);
  assert.match(main, /diag\.terminationElapsedMs = now - sessionStart/);
  assert.match(web, /"termination":\{"reason"/.source ? /termination\\":\{\\"reason/ : /x/);
  assert.match(web, /dark\\":\{\\"intervals/);
  assert.match(web, /number\("minimum"\) \/ 100\.0/);
});
