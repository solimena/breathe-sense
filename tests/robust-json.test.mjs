// Verifies the REAL firmware serialization (robustMetricJson / robustJson extracted verbatim from firmware/web.cpp and compiled
// on the host against the real core/robust.hpp) against the contract the dashboard reads. Not a mocked fixture.
import test from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { mkdtempSync, readFileSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { RobustHistory, chartModel, conditionedText, summaryText } from '../web/robust-view.mjs';

const root = new URL('..', import.meta.url).pathname;
const web = readFileSync(join(root, 'firmware/web.cpp'), 'utf8');

function between(start, end) {
  const a = web.indexOf(start), b = web.indexOf(end, a);
  assert.ok(a >= 0 && b > a, `cannot extract ${start}`);
  return web.slice(a, b);
}

test('diagJson serializes the robust block at the top level', () => {
  assert.match(web.slice(web.indexOf('String diagJson(')), /\\"robust\\":" \+ robustJson\(rb\)/);
  assert.match(web, /diagJson\(diagnostics\(\), robust, snapshot\(\)\)/);
});

test('compiled firmware serializer matches what app.mjs and device-view.mjs consume', () => {
  const dir = mkdtempSync(join(tmpdir(), 'robust-json-'));
  const stub = `#pragma once
#include <string>
#include <cmath>
#include <cstdint>
#include <cstdio>
struct String : std::string {
  String() {}
  String(const char* s) : std::string(s) {}
  String(const std::string& s) : std::string(s) {}
  template <class T, class = typename std::enable_if<std::is_integral<T>::value>::type> String(T v) : std::string(std::to_string((long long)v)) {}
  String(double v, int d) { char b[48]; snprintf(b, sizeof b, "%.*f", d, v); assign(b); }
};
inline String operator+(const String& a, const String& b) { return String(std::string(a) + std::string(b)); }
inline String operator+(const char* a, const String& b) { return String(std::string(a) + std::string(b)); }
inline String operator+(const String& a, const char* b) { return String(std::string(a) + b); }
`;
  const jsonBool = web.split('\n').find(l => l.startsWith('String jsonBool('));
  const ms = between('String ms(', 'String hexId(');
  const num = between('String num(', 'String ms(');
  const serializers = between('const char* const robustStatusNames', 'String diagJson(');
  const main = `
int main() {
  using namespace bs::robust;
  Scalars s;
  RobustLive live;
  for (int i = 0; i < 14; ++i) { s.rr.observe(1000 + i * 1000, i == 9 ? 30 : 12 + (i % 3) * .1); s.hr.observe(1000 + i * 1000, i == 9 ? 150 : 70 + (i % 2)); }
  s.rr.observe(15000, 0, false);
  const uint64_t now = 15500;
  live.rr = s.rr.result(now); live.hr = s.hr.result(now);
  live.recentN[0] = s.rr.records(0, live.recent[0], 16); live.recentN[1] = s.hr.records(0, live.recent[1], 16);
  live.usLast = 80; live.usMax = 210;
  puts(std::string(robustJson(live)).c_str());
  live.bypass = true;
  puts(std::string(robustJson(live)).c_str());
}`;
  writeFileSync(join(dir, 'stub.h'), stub);
  writeFileSync(join(dir, 'main.cpp'), `#include "stub.h"\n#include "robust.hpp"\nusing namespace bs::robust;\nstruct RobustLive { Result rr, hr; Record recent[2][16]; uint8_t recentN[2] = {0, 0}; bool bypass = false;\n  uint32_t usLast = 0, usMax = 0, missed[2] = {0, 0}; float baseline[4] = {NAN, NAN, NAN, NAN}; };\n` +
    `${num}${ms}${jsonBool}\n${serializers}${main}`);
  execFileSync('g++', ['-std=c++17', '-I', join(root, 'core'), '-I', dir, join(dir, 'main.cpp'), '-o', join(dir, 'out')], { stdio: 'pipe' });
  const lines = execFileSync(join(dir, 'out')).toString().trim().split('\n');
  const robust = JSON.parse(lines[0]);   // must be strict JSON (NaN becomes null)
  // top-level keys read by app.mjs
  assert.equal(robust.observational_only, true);
  assert.equal(robust.bypassed, false);
  assert.equal(typeof robust.cost_us.last, 'number');
  for (const m of ['rr', 'hr']) {
    const r = robust[m];
    for (const key of ['name', 'status', 'algorithm', 'window_ms', 'epsilon', 'threshold', 'observations', 'count', 'coverage', 'suspicious_total',
      'out_of_domain_total', 'out_of_order_total', 'level_changes', 'selected', 'reference', 'mad', 'baseline', 'records']) assert.ok(key in r, `${m}.${key}`);
    assert.equal(r.algorithm, 'hampel');
    assert.equal(r.status, 'ok');
    assert.equal(r.window_ms, 20000);
    assert.equal(r.baseline.established, false);
    assert.ok(Number.isFinite(r.selected));
    assert.equal(r.records[0].length, 12);   // seq, t, original, mean, median, hampel, reference, mad, flags, count, coverage, observations
    for (const key of ['bin_ms', 'persist_ms', 'span_ms', 'partial', 'observation_hz', 'repeat_fraction']) assert.ok(key in r, `${m}.${key}`);
    assert.equal(r.bin_ms, 1000);
  }
  assert.equal(robust.rr.records.at(-1)[2], 0);   // the original "no estimate" value is kept, not dropped
  assert.ok(robust.rr.records.some(rec => rec[8] & 1) && robust.hr.records.some(rec => rec[8] & 1), 'suspicious flag serialized');
  assert.match(summaryText(robust.rr), /Hampel filter.*window 20 s.*status ok/);
  assert.ok(Number.isFinite(Number(conditionedText(robust.rr))));
  // the dashboard consumes it end to end: history, selected series, markers, band
  const history = new RobustHistory();
  history.ingestDiag(robust);
  const model = chartModel(history.rr, { ...robust.rr });
  assert.ok(model.original.length >= 13 && model.selected.length >= 8 && model.markers.length >= 2 && model.band.length >= 4);
  // bypass state
  const bypassed = JSON.parse(lines[1]);
  assert.equal(bypassed.bypassed, true);
  assert.equal(bypassed.rr.status, 'bypassed');
});
