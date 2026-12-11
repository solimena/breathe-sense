// Static policy checks on the firmware sources that cannot run on the host. These are SOURCE-LEVEL guards, not behavioural
// or hardware evidence: Wi-Fi stays off unless the owner types "enable" over USB; the recurring standalone profile starts
// only the bounded fixed-guidance bench session; idle tasks sleep instead of polling; chip temperature uses a verified API.
import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';

const read = path => readFileSync(new URL('../' + path, import.meta.url), 'utf8');
const main = read('firmware/main.cpp'), web = read('firmware/web.cpp'), nvs = read('firmware/standalone_nvs.hpp'), ble = read('firmware/ble.cpp');
const device = read('firmware/device.hpp'), ini = read('platformio.ini');
const bootBranch = main.slice(main.indexOf('StartSource::Boot) {'), main.indexOf('StartSource::Manual'));

test('Wi-Fi is enabled only by the explicit USB enable command', () => {
  const assignments = [...web.matchAll(/enableRequested\s*=\s*true/g)];
  assert.equal(assignments.length, 1);
  assert.match(web, /!strcmp\(line, "enable"\)\) \{ enableRequested = true;/);
  assert.doesNotMatch(main, /enableRequested|WiFi\.|softAP/);
  assert.match(web, /WiFi\.mode\(WIFI_AP\)/);   // only inside the enable branch of runWeb
  assert.equal([...web.matchAll(/WiFi\.mode\(/g)].length, 1);
});

test('standalone boot path starts only the bounded fixed bench profile: no recording, BLE, adaptation or network', () => {
  assert.doesNotMatch(main + web + device, /PaletteId|BenchGreenWhite|prodBlue|softGreen/);   // one guidance palette only
  assert.match(bootBranch, /boot\.config\.pace = startup\.pace\(\);/);
  assert.doesNotMatch(bootBranch, /boot\.(record|raw)\s*=|adaptive\s*=|WiFi|bleScan|selectBle/);
  assert.match(device, /bool record = false, raw = false;/);   // Command defaults: nothing is recorded without separate consent
  assert.match(ini, /-DBS_STANDALONE_BENCH=1 -DBS_STANDALONE_PACE=6/);
  assert.match(main, /constexpr bs::standalone::Profile benchProfile\{BS_STANDALONE_BENCH != 0, double\(BS_STANDALONE_PACE\)\}/);
});

test('the boot decision reads a persistent policy and never consumes or erases it; no lux or radar dependency', () => {
  assert.match(main, /bs::standalone::decide\(standaloneStore, reset, benchProfile\)/);
  assert.doesNotMatch(main, /firmwareId|fnv1a|bs::standalone::arm\(|standaloneArm|standaloneDisarm|luxValid|luxAgeMs/);
  assert.match(nvs, /static constexpr const char\* key = "policy"/);
  assert.match(main, /classifyReset\(\)/);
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
});

test('renderer: snapshot is read before the clock, idle cadence is 10 Hz, snapshot carries the stage; dark causes are published', () => {
  assert.ok(main.indexOf('snap = renderLatest;') < main.indexOf('const uint64_t t0 = esp_timer_get_time();', main.indexOf('void ledTask')));
  assert.match(main, /1000000ULL \/ \(wasLive \? stats\.hz : 10u\)/);
  assert.match(main, /settings\.config\.minimum, settings\.config\.dither, current\.guide\.stage\}/);
  assert.match(main, /darkLog\.observe\(snap\.active, result\.frame, t0\)/);
  assert.match(main, /diag\.terminationElapsedMs = now - sessionStart/);
  assert.match(web, /dark\\":\{\\"intervals/);
  assert.match(web, /number\("minimum"\) \/ 100\.0/);
  assert.match(main, /uint32_t hz = 100,/);   // default renderer cadence unchanged until the 50 Hz comparison is physically accepted
});

test('idle tasks sleep on notifications instead of polling', () => {
  assert.match(web, /ulTaskNotifyTake\(pdTRUE, pdMS_TO_TICKS\(busy \? 5 : 500\)\)/);
  assert.doesNotMatch(web, /vTaskDelay\(pdMS_TO_TICKS\(5\)\)/);
  assert.match(web, /pdMS_TO_TICKS\(snapshot\(\)\.guide\.active \? 50 : 250\)/);
  assert.match(ble, /ulTaskNotifyTake\(pdTRUE, portMAX_DELAY\)/);
  assert.match(ble, /void wakeBle\(\)/);
  assert.match(main, /&webTask/);
  assert.match(main, /&bleTask/);
  assert.match(main, /current\.guide\.active != wasActive && renderTask\) xTaskNotifyGive\(renderTask\)/);
});

test('chip temperature uses the verified Arduino API behind a capability guard and is labelled as die temperature', () => {
  assert.match(main, /#if SOC_TEMP_SENSOR_SUPPORTED[\s\S]*chipTempC = temperatureRead\(\);[\s\S]*#endif/);
  assert.match(web, /internal die temperature, not enclosure, radar or touch temperature/);
});

test('CPU frequency is not reduced by default', () => {
  assert.doesNotMatch(main, /setCpuFrequencyMhz|esp_pm_configure/);
  assert.match(web, /!strcmp\(line, "cpu80"\)\) \{ setCpuFrequencyMhz\(80\)/);   // laboratory command, inactive sessions only
});

// BLE physiological ingestion (docs/architecture/BLE_INGEST_V1.md). SOURCE-LEVEL guards, not behavioural or hardware evidence.
const ingest = read('firmware/ingest.cpp'), core = read('core/ingest.hpp');
test('ingestion is isolated from control: no session, guidance, LED, STOP or radar state is touched', () => {
  assert.doesNotMatch(ingest, /snapshot\(|stopRequest|guide\.|ledTask|renderTask|controlHandle|observations|rawFrames|beats\b|recordingSession|Config\b/);
  assert.doesNotMatch(core, /#include\s+["<](breathe|led|radar|robust)/);
  assert.doesNotMatch(read('core/breathe.cpp') + read('core/led.cpp') + read('core/radar.cpp') + read('firmware/ble.cpp'), /ingest/);
  assert.match(web, /\/api\/v1\/ingest/);
  assert.match(web, /if \(!authenticate\(true\)\) return;\n\s+reply\(ingestCommand/);   // enrollment commands need the write-protected dashboard authorization
});
test('the service is opt-in, bonded and authenticated; the NimBLE default passkey is never used', () => {
  assert.match(ingest, /setSecurityAuth\(true, true, true\)/);                       // bonding + MITM + LE Secure Connections
  assert.match(ingest, /BLE_HS_IO_DISPLAY_ONLY/);
  assert.match(ingest, /value == 123456/);
  for (const flag of ['WRITE_ENC', 'WRITE_AUTHEN', 'READ_ENC', 'READ_AUTHEN']) assert.match(ingest, new RegExp(flag));
  // every write: ingestion enabled, exactly the enrolled identity, encrypted + authenticated + bonded
  assert.match(ingest, /!enabled\.load\(\) \|\| !peer \|\| keyOf\(info\.getIdAddress\(\)\) != peer \|\| !info\.isEncrypted\(\) \|\| !info\.isAuthenticated\(\) \|\| !info\.isBonded\(\)/);
  // scoped revocation: only the enrolled phone's bond is ever deleted, so unrelated HRS wearable bonds survive
  assert.doesNotMatch(ingest, /deleteAllBonds/);
  assert.match(ingest, /NimBLEDevice::deleteBond\(addressOf\(key\)\)/);
  assert.match(ingest, /id != peerKey\.load\(\)\) NimBLEDevice::deleteBond\(info\.getIdAddress\(\)\)/);
  // withdrawal is immediate: flags are cleared in the caller before the task runs, and any live link is dropped
  assert.match(ingest, /if \(command == Forget \|\| command == Disable\) \{ enabled = false; enrolling = false; \}/);
  assert.match(ingest, /case Disable:\s+saveEnabled\(false\);\s+dropLink\(\);/);
  assert.match(ingest, /case Forget:[\s\S]*?revokePeer\(\);\s+dropLink\(\);/);
  assert.match(ingest, /resetPeer\(\)/);                                              // replacement phone gets a fresh replay window
  assert.match(ingest, /loadEnabled\(\) && startService\(\)/);                        // the stack is untouched without a persisted opt-in
  assert.doesNotMatch(main, /startService|NimBLEDevice::init/);
  assert.match(main, /xTaskCreate\(runIngest, "ing", 3584/);
});
test('the host callback only validates and stores, never blocks, and cannot be flooded', () => {
  assert.match(ingest, /xSemaphoreTake\(mutex, pdMS_TO_TICKS\(20\)\)/);
  assert.match(core, /bucketBurst/);
  assert.match(core, /static_assert\(sizeof\(Ingestor\) <= 6144/);
  assert.doesNotMatch(ingest, /vTaskDelay|delay\(/);
});
