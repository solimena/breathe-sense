#include "device.hpp"
#include "storage_policy.hpp"
#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_timer.h>

#ifndef BS_BUILD_ID
#define BS_BUILD_ID "development"
#endif

namespace device {
namespace {
WebServer server(80);
String token;
bool mounted = false, enabled = false;
std::atomic<bool> enableRequested{false};
uint32_t storageErrors = 0;
uint64_t lastWrite = 0;
constexpr const char* root = "/session/";

String num(double value, int decimals = 5) {
    return std::isfinite(value) ? String(value, decimals) : String("null");
}
String ms(uint64_t value) {
    char buffer[24];
    snprintf(buffer, sizeof(buffer), "%llu", static_cast<unsigned long long>(value));
    return buffer;
}
String hexId(uint32_t id) {
    char buffer[9];
    snprintf(buffer, sizeof(buffer), "%08lx", static_cast<unsigned long>(id));
    return buffer;
}
String fileName(uint32_t id, const char* suffix = "") { return root + hexId(id) + suffix; }
String row(const Snapshot& s) {
    String out;
    out.reserve(310);
    const double data[] = {
        double(s.now), double(s.guide.mode), double(s.guide.reason), s.guide.pace, s.guide.phase,
        s.guide.target, s.rate.value, s.phase.valid() ? s.phase.value : missing(),
        s.radarHeart.value, s.bleHeart.valid() ? s.bleHeart.value : missing(),
        s.vendorBreath, s.filtered, s.guide.error, s.guide.brightness,
        double(s.guide.rgb[0]), double(s.guide.rgb[1]), double(s.guide.rgb[2]),
        double(s.guide.closedLoop), double(s.guide.active), double(s.guide.stage),
        double(s.phase.quality), double(s.bleHeart.quality), missing(), missing(),
        double(s.guide.previousMode), s.guide.previousTarget, double(s.distance.quality),
        double(s.sequence), double(s.rate.quality), double(s.radarHeart.quality),
        double(s.presence), s.lux, double(s.dropped), double(s.rawDropped),
        double(s.malformed), double(s.gaps), double(s.duplicates), s.distance.value,
        s.estimate.value, double(s.revision)
    };
    out = '[';
    for (unsigned i = 0; i < std::size(data); ++i) {
        if (i) out += ',';
        out += num(data[i], i == 0 ? 0 : 5);
    }
    return out + ']';
}


const char* const signalNames[] = {"no_data", "stale", "invalid", "absent", "ambiguous_presence", "warming_up",
                                   "unsupported_range", "unverified", "ok"};
const char* const blockerNames[] = {"none", "no_data", "stale", "non_finite", "absent", "multi_target", "presence_never_reported",
                                    "presence_expired", "warming_up", "rate_missing", "rate_out_of_domain", "irregular_period_spread"};
const char* const qualityNames[] = {"missing", "unverified", "valid", "invalid", "stale"};
String hexColour(uint32_t value) {
    char text[8];
    snprintf(text, sizeof(text), "#%06X", static_cast<unsigned>(value & 0xFFFFFF));
    return String(text);
}
String jsonBool(bool value) { return value ? "true" : "false"; }
String metric(const Metric& m) {
    return "{\"value\":" + num(m.value) + ",\"quality\":\"" + qualityNames[static_cast<int>(m.quality)] + "\"}";
}
// Named live diagnostics. Receive times are control-tick times; sample times are unknown and carried
// with an explicit uncertainty. Nothing here is a validation of any measurement.

const char* const acquisitionStateNames[] = {"searching", "establishing", "established", "interrupted", "reacquiring"};
const char* const acquisitionAnomalyNames[] = {"none", "absent", "presence_unresolved", "waveform_stale", "waveform_invalid"};
const char* const robustStatusNames[] = {"bypassed", "warming_up", "ok", "stale", "insufficient_coverage"};
const char* const robustAlgorithmNames[] = {"rolling_mean", "rolling_median", "hampel"};
String robustMetricJson(const bs::robust::Result& r, const bs::robust::Record* rec, uint8_t n, bool bypass, const bs::robust::Params& p, float baseMedian, float baseMad) {
    String o = "{\"name\":\"" + String(p.name) + "\",\"status\":\"" + (bypass ? "bypassed" : robustStatusNames[uint8_t(r.status) < 5 ? uint8_t(r.status) : 0]) +
        "\",\"algorithm\":\"" + robustAlgorithmNames[uint8_t(p.selected)] + "\",\"window_ms\":" + String(p.windowMs) +
        ",\"epsilon\":" + num(p.epsilon, 2) + ",\"threshold\":" + num(p.threshold, 2) + ",\"min_count\":" + String(p.minCount) + ",\"min_coverage\":" + num(p.minCoverage, 2) +
        ",\"observations\":" + String(r.observations) + ",\"count\":" + String(r.count) + ",\"coverage\":" + num(r.coverage, 3) +
        ",\"bin_ms\":" + String(r.binMs) + ",\"persist_ms\":" + String(p.persistMs) + ",\"span_ms\":" + String(r.spanMs) + ",\"partial\":" + jsonBool(r.partial) +
        ",\"observation_hz\":" + num(r.observationHz, 2) + ",\"repeat_fraction\":" + num(r.repeatFraction, 3) +
        ",\"suspicious_total\":" + String(r.suspiciousTotal) + ",\"out_of_domain_total\":" + String(r.outOfDomainTotal) +
        ",\"out_of_order_total\":" + String(r.outOfOrderTotal) + ",\"level_changes\":" + String(r.levelChanges) +
        ",\"age_ms\":" + ms(r.ageMs) + ",\"original\":" + num(r.original, 3) + ",\"selected\":" + num(r.selected, 3) +
        ",\"mean\":" + num(r.mean, 3) + ",\"median\":" + num(r.median, 3) + ",\"hampel\":" + num(r.hampel, 3) +
        ",\"reference\":" + num(r.reference, 3) + ",\"mad\":" + num(r.mad, 3) +
        ",\"baseline\":{\"established\":" + jsonBool(!std::isnan(baseMedian)) + ",\"median\":" + num(baseMedian, 3) + ",\"mad\":" + num(baseMad, 3) +
        "},\"records\":[";
    for (uint8_t i = 0; i < n; ++i) {
        const auto& k = rec[i];
        if (i) o += ",";
        o += "[" + String(k.seq) + "," + ms(k.timeMs) + "," + num(k.original, 3) + "," + num(k.mean, 3) + "," + num(k.median, 3) + "," + num(k.hampel, 3) +
             "," + num(k.reference, 3) + "," + num(k.mad, 3) + "," + String(k.flags) + "," + String(k.count) + "," + num(k.coverage, 3) + "," + String(k.observations) + "]";
    }
    return o + "]}";
}
String robustJson(const RobustLive& r) {
    return "{\"observational_only\":true,\"bypassed\":" + jsonBool(r.bypass) + ",\"cost_us\":{\"last\":" + String(r.usLast) +
           ",\"max\":" + String(r.usMax) + "},\"missed_observations\":{\"rr\":" + String(r.missed[0]) + ",\"hr\":" + String(r.missed[1]) + "}" +
           ",\"record_fields\":[\"seq\",\"t_ms\",\"original\",\"mean\",\"median\",\"hampel\",\"reference\",\"mad\",\"flags\",\"count\",\"coverage\",\"observations\"]" +
           ",\"flag_bits\":{\"suspicious\":1,\"level_change\":4,\"rapid_change\":8,\"out_of_domain\":16,\"out_of_order\":32}" +
           ",\"rr\":" + robustMetricJson(r.rr, r.recent[0], r.recentN[0], r.bypass, bs::robust::respiratoryParams(), r.baseline[0], r.baseline[1]) +
           ",\"hr\":" + robustMetricJson(r.hr, r.recent[1], r.recentN[1], r.bypass, bs::robust::cardiacParams(), r.baseline[2], r.baseline[3]) + "}";
}
String diagJson(const LiveDiag& d, const RobustLive& rb, const Snapshot& s) {
    String o;
    o.reserve(11000);   // includes the robust block (about 3.5 kB with 16 records per metric) and the persistent acquisition block
    const auto& r = d.radar;
    char rev[16] = "null";
    if (d.revision) snprintf(rev, sizeof(rev), "\"%u.%u.%u\"", unsigned(d.revision >> 16 & 255), unsigned(d.revision >> 8 & 255), unsigned(d.revision & 255));
    o = "{\"schema_version\":1,\"now_ms\":" + ms(d.now) +
        ",\"session\":{\"active\":" + jsonBool(d.sessionActive) + ",\"elapsed_ms\":" + ms(d.sessionElapsedMs) +
        ",\"mode\":" + String(int(s.guide.mode)) + ",\"termination_reason\":" + String(int(d.termination)) +
        ",\"terminated_at_ms\":" + ms(d.terminatedAtMs) + ",\"uptime_ms\":" + ms(d.now) +
        ",\"stage\":" + String(d.stage) + ",\"continuous\":" + String(d.continuous ? "true" : "false") + ",\"duration_ms\":" + String(d.durationMs) + ",\"baseline_ms\":" + String(d.baselineMs) +
        ",\"post_ms\":" + String(d.postMs) + ",\"max_loop_gap_ms\":" + String(d.maxLoopGapMs) +
        ",\"last_loop_gap_ms\":" + String(d.lastLoopGapMs) +
        ",\"termination\":{\"reason\":" + String(int(d.termination)) + ",\"elapsed_ms\":" + ms(d.terminationElapsedMs) +
        ",\"fault_cause\":" + String(d.terminationFault) + ",\"presence\":" + String(d.terminationPresence) +
        ",\"presence_age_ms\":" + String(d.terminationPresenceAgeMs) + ",\"loop_gap_ms\":" + String(d.terminationLoopGapMs) +
        ",\"renderer_age_ms\":" + String(d.terminationRendererAgeMs) + ",\"raw_good\":" + jsonBool(d.terminationRawGood) +
        ",\"dark_intervals_before\":" + String(d.terminationDarkIntervals) + "}}" +
        ",\"led\":{\"guidance\":{\"white\":\"" + hexColour(led::guidanceWhite) + "\",\"green\":\"" + hexColour(led::guidanceGreen) +
        "\"},\"command_rgb\":[" +
        String(d.command[0]) + "," + String(d.command[1]) + "," + String(d.command[2]) + "],\"written_rgb\":[" +
        String(d.written[0]) + "," + String(d.written[1]) + "," + String(d.written[2]) + "],\"intensity\":" + num(d.intensity, 6) +
        ",\"scale_cap\":" + num(d.cap, 6) + ",\"ceiling_luma_code\":" + num(d.ceiling, 1) +
        ",\"levels_white\":" + String(led::scalarMaxLevel(d.ambientLuma, false)) + ",\"levels_green\":" + String(led::scalarMaxLevel(d.ambientLuma, true)) +
        ",\"ambient_luma_code\":" +
        num(d.ambientLuma, 3) + ",\"startup_gain\":" + num(d.gain, 3) + ",\"color_mix\":" + num(d.mix, 3) +
        ",\"signal_good\":" + jsonBool(d.signalGood) + ",\"render_hz\":" + String(d.renderHz) + ",\"render_frames\":" +
        String(d.renderFrames) + ",\"render_writes\":" + String(d.renderWrites) + ",\"render_overruns\":" +
        String(d.renderOverruns) + ",\"render_max_jitter_us\":" + String(d.renderMaxJitterUs) + ",\"render_max_write_us\":" +
        String(d.renderMaxWriteUs) + ",\"render_failures\":" + String(d.renderFailures) + ",\"render_blocked_before_send\":" +
        String(d.renderBlocked) + ",\"render_late_dark\":" + String(d.renderLateDark) + ",\"render_consecutive_failures\":" +
        String(d.renderConsecutiveFailures) + ",\"transport\":\"rmtWrite timeout 4 ms, explicit GRB\"" +
        ",\"requested_level\":" + num(d.requestedLevel, 3) + ",\"level_top\":" + String(d.levelTop) +
        ",\"min_fraction\":" + num(d.minFraction, 3) + ",\"dither\":" + jsonBool(d.dither) +
        ",\"dark\":{\"intervals\":" + String(d.darkIntervals) + ",\"longest_ms\":" + String(d.darkLongestMs) +
        ",\"last_cause\":" + String(d.lastDarkCause) + ",\"last_at_ms\":" + ms(d.lastDarkAtMs) + ",\"frames\":[" +
        String(d.darkFrames[0]) + "," + String(d.darkFrames[1]) + "," + String(d.darkFrames[2]) + "," + String(d.darkFrames[3]) + "," +
        String(d.darkFrames[4]) + "," + String(d.darkFrames[5]) + "," + String(d.darkFrames[6]) + "," + String(d.darkFrames[7]) + "," +
        String(d.darkFrames[8]) + "]}}" +
        ",\"robust\":" + robustJson(rb) + ",\"timing\":" + timingJson() + ",\"cycle\":" + ledLevelsJson() +
        ",\"power\":{\"cpu_mhz\":" + String(d.cpuMhz) + ",\"chip_temp_c\":" + num(d.chipTempC, 1) +
        ",\"chip_temp_note\":\"internal die temperature, not enclosure, radar or touch temperature\"" +
        ",\"control_busy_avg_us\":" + String(d.controlBusyAvgUs) + ",\"control_busy_max_us\":" + String(d.controlBusyMaxUs) +
        ",\"render_busy_avg_us\":" + String(d.renderBusyAvgUs) + ",\"render_busy_max_us\":" + String(d.renderBusyMaxUs) +
        ",\"wakes\":{\"control\":" + String(d.wakesControl) + ",\"render\":" + String(d.wakesRender) + ",\"lux\":" + String(d.wakesLux) +
        ",\"usb\":" + String(d.wakesUsb) + ",\"web\":" + String(d.wakesWeb) + ",\"ble\":" + String(d.wakesBle) + "}" +
        ",\"heap_free\":" + String(d.heapFree) + ",\"heap_min_free\":" + String(d.heapMinFree) + ",\"memory\":" + memoryJson() + "}" +
        ",\"ambient\":{\"lux_raw\":" + num(d.luxRaw, 1) + ",\"lux_effective\":" + num(d.luxEffective, 1) +
        ",\"self_illumination_estimate\":" + num(d.luxSelf, 1) + "}" +
        ",\"acquisition\":{\"raw_good\":" + jsonBool(d.rawGood) + ",\"debounced_good\":" + jsonBool(d.signalGood) +
        ",\"candidate\":" + jsonBool(d.candidate) + ",\"blocker\":\"" + blockerNames[static_cast<int>(d.blocker)] +
        "\",\"dwell_ms\":" + String(d.dwellMs) + ",\"dwell_up_required_ms\":" + String(led::signalUpDwellMs) +
        ",\"dwell_down_required_ms\":" + String(led::signalDownDwellMs) + ",\"dwell_resets\":" + String(d.dwellResets) +
        ",\"interruptions\":" + String(d.interruptions) + ",\"last_interruption_blocker\":\"" +
        blockerNames[static_cast<int>(d.lastInterruption)] + "\",\"cycles\":" + String(d.radar.cycles) +
        ",\"period_spread\":" + num(d.radar.periodSpread, 3) + ",\"spread_limit\":0.25,\"presence_expiry_ms\":5000" +
        ",\"persistent\":{\"state\":\"" + acquisitionStateNames[static_cast<int>(d.acq.state)] + "\",\"established\":" + jsonBool(d.acq.established) +
        ",\"anomaly\":\"" + acquisitionAnomalyNames[static_cast<int>(d.acq.anomaly)] + "\",\"anomaly_ms\":" + String(d.acq.anomalyMs) +
        ",\"episode\":" + String(d.acq.episode) + ",\"initial_cycles\":" + String(d.acq.cyclesCounted) + ",\"initial_required\":" + String(d.acq.cyclesRequired) +
        ",\"established_count\":" + String(d.acq.establishedCount) + ",\"loss_count\":" + String(d.acq.lossCount) + ",\"departure_count\":" + String(d.acq.departureCount) +
        ",\"absent_confirm_ms\":" + String(bs::acquisition::absentConfirmMs) + ",\"loss_confirm_ms\":" + String(bs::acquisition::lossConfirmMs) +
        ",\"validated_synchronization\":false}}" +
        ",\"radar\":{\"signal\":\"" + signalNames[static_cast<int>(r.signal)] + "\",\"acquisition_good\":" + jsonBool(r.acquisitionGood) +
        ",\"waveform_age_ms\":" + ms(r.waveformAgeMs) + ",\"waveform_hz\":" + num(r.waveformHz, 2) + ",\"gap_ms\":" + String(r.gapMs) +
        ",\"presence_seen\":" + jsonBool(r.presenceSeen) + ",\"presence_fresh\":" + jsonBool(r.presenceFresh) +
        ",\"presence_age_ms\":" + ms(r.presenceAgeMs) + ",\"multi_target\":" + jsonBool(r.multiTarget) +
        ",\"frame_age_ms\":" + ms(r.frameAgeMs) +
        ",\"raw\":{\"total\":" + num(d.raw.total) + ",\"breath\":" + num(d.raw.breath) + ",\"cardiac\":" + num(d.raw.cardiac) +
        ",\"rx_ms\":" + ms(d.raw.rxMs) + ",\"rx_uncertainty_ms\":" + String(d.raw.uncertaintyMs) + ",\"sequence\":" + String(d.raw.sequence) +
        ",\"time_basis\":\"control_tick_receive_uncertainty_not_a_verified_bound\",\"drain_limited\":" + String(d.drainLimited) + "}" +
        ",\"estimate\":{\"rate\":" + metric(d.estimate.rate) + ",\"phase\":" + metric(d.estimate.phase) + ",\"filtered\":" +
        num(d.estimate.filtered) + ",\"cycles\":" + String(d.estimate.cycles) + ",\"cycle_s\":" + num(d.estimate.cycleSeconds, 2) +
        ",\"period_spread\":" + num(d.estimate.periodSpread, 3) + "}" +
        ",\"vendor_rate\":" + metric(d.vendorRate) + ",\"vendor_heart\":" + metric(d.vendorHeart) +
        ",\"counters\":{\"waveform_frames\":" + String(d.waveformFrames) + ",\"presence_frames\":" + String(d.presenceFrames) +
        ",\"same_tick_samples\":" + String(d.sameTick) + ",\"non_finite\":" + String(d.nonFinite) + ",\"estimator_resets\":" +
        String(d.estimatorResets) + ",\"periods_rejected_short\":" + String(d.periodsRejectedShort) + ",\"periods_rejected_long\":" + String(d.periodsRejectedLong) + ",\"scalar_no_estimate\":" + String(d.scalarNoEstimate) + ",\"scalar_out_of_range\":" +
        String(d.scalarOutOfRange) + ",\"malformed\":" + String(d.malformed) + ",\"gaps\":" + String(d.gaps) +
        ",\"duplicates\":" + String(d.duplicates) + ",\"presence_interval_min_ms\":" + ms(d.presenceIntervalMin) +
        ",\"presence_interval_max_ms\":" + ms(d.presenceIntervalMax) + "}" +
        ",\"firmware_report\":{\"raw\":" + String(d.revision) + ",\"candidate_decode\":" + String(rev) +
        ",\"source\":\"passive frame 0xFFFF; no documented read-only request found, nothing is transmitted to the radar\"}}}";
    return o;
}

bool append(const String& path, const String& line, size_t limit) {
    if (!mounted) return false;
    const auto free = LittleFS.totalBytes() - LittleFS.usedBytes();
    if (free < StoragePolicy::reserve) return false;
    File file = LittleFS.open(path, FILE_APPEND);
    if (!file || !StoragePolicy::append(file.size(), line.length() + 2, limit, free)) return false;
    return file.println(line) == line.length() + 2;
}
void drain() {
    Snapshot s;
    for (int i = 0; i < 12 && xQueueReceive(observations, &s, 0) == pdTRUE; ++i) {
        const auto path = fileName(s.session);
        if (!LittleFS.exists(path) && s.guide.reason != Reason::Started) continue;
        if (s.guide.reason == Reason::Started) {
            const String meta = "{\"schema_version\":1,\"session_id\":\"" + hexId(s.session) +
                "\",\"protocol_id\":\"" + (s.baseline ? "V0" : "manual") +
                "\",\"protocol_version\":1,\"build_id\":\"" BS_BUILD_ID
                "\",\"hardware_revision\":\"MR60BHA2-XIAO-ESP32C6-unverified\",\"radar_revision\":" +
                String(s.revision) + ",\"simulated\":false,\"consent_recording\":true,\"start_monotonic_ms\":" +
                ms(s.now) + ",\"time_quality\":\"receive_only\",\"profile\":{\"duration\":" +
                String(s.duration) + ",\"baseline\":" + String(s.baseline) + ",\"post\":" + String(s.post) +
                ",\"q\":" + num(s.q) + ",\"fallback\":" + num(s.authorizedPace) +
                ",\"target\":null,\"min\":6,\"max\":30,\"step\":0.5,\"dwell\":30000,\"guidance_white\":\"" + hexColour(led::guidanceWhite) +
                "\",\"guidance_green\":\"" + hexColour(led::guidanceGreen) + "\",\"comfort_ceiling_luma_code\":" + num(s.ceiling, 1) + "}}";
            if (!append(path, meta, StoragePolicy::samples)) { ++storageErrors; continue; }
        }
        if (!append(path, row(s), StoragePolicy::samples)) ++storageErrors;
        if (!s.guide.active) {
            const String end = "{\"end_ms\":" + ms(s.now) + ",\"termination_reason\":" +
                String(int(s.guide.reason)) + ",\"storage_errors\":" + String(storageErrors) +
                ",\"dropped\":" + String(s.dropped) + ",\"raw_dropped\":" + String(s.rawDropped) + "}";
            if (!append(path, end, StoragePolicy::samples + 512)) ++storageErrors;
        }
    }
    Raw raw;
    const char digits[] = "0123456789abcdef";
    for (int i = 0; i < 8 && xQueueReceive(rawFrames, &raw, 0) == pdTRUE; ++i) {
        if (!LittleFS.exists(fileName(raw.session))) continue;
        String line = "{\"rx_monotonic_ms\":" + ms(raw.now) + ",\"seq\":" + String(raw.sequence) +
                      ",\"rx_uncertainty_ms\":" + String(raw.uncertainty) + ",\"type\":" + String(raw.type) + ",\"frame_hex\":\"";
        line.reserve(line.length() + 2 * raw.size + 4);
        for (unsigned j = 0; j < raw.size; ++j) {
            line += digits[raw.bytes[j] >> 4];
            line += digits[raw.bytes[j] & 15];
        }
        if (!append(fileName(raw.session, ".raw"), line + "\"}", StoragePolicy::raw)) ++storageErrors;
    }
    BeatPacket beat;
    for (int i = 0; i < 8 && xQueueReceive(beats, &beat, 0) == pdTRUE; ++i) {
        if (!LittleFS.exists(fileName(beat.session))) continue;
        const auto& m = beat.measurement;
        String line = "{\"rx_monotonic_ms\":" + ms(beat.now) +
            ",\"source_id\":\"ble_hrs\",\"time_quality\":\"receive_only\",\"hr_protocol_value\":" +
            String(m.hr) + ",\"energy\":" + (m.hasEnergy ? String(m.energy) : String("null")) +
            ",\"contact_supported\":" + (m.contactSupported ? "true" : "false") +
            ",\"contact_detected\":" + (m.contactDetected ? "true" : "false") + ",\"rr_interval_ms\":[";
        for (unsigned j = 0; j < m.count; ++j) {
            if (j) line += ',';
            line += num(HrsMeasurement::rrMs(m.rr[j]));
        }
        if (!append(fileName(beat.session, ".hrs"), line + "]}", StoragePolicy::beats)) ++storageErrors;
    }
}

bool hexName(const String& id) {
    if (id.length() != 8) return false;
    for (unsigned i = 0; i < 8; ++i)
        if (!isxdigit(static_cast<unsigned char>(id[i]))) return false;
    return true;
}
unsigned history(String* result) {
    if (result) *result = "[";
    unsigned count = 0;
    auto dir = LittleFS.open(root);
    if (dir) {
        auto entry = dir.openNextFile();
        while (entry) {
            const String full = entry.name();
            const String name = full.substring(full.lastIndexOf('/') + 1);
            if (hexName(name)) {
                if (result) {
                    if (count) *result += ',';
                    *result += "\"" + name + "\"";
                }
                ++count;
            }
            entry.close();
            entry = dir.openNextFile();
        }
    }
    if (result) *result += ']';
    return count;
}
void reply(int status = 200, const String& data = "{}") {
    server.send(status, "application/json", data);
}
bool authenticate(bool write = false, bool urgent = false) {
    server.sendHeader("Cache-Control", "no-store");
    const auto authorization = server.header("Authorization");
    if (authorization.length() != token.length() + 7 || !authorization.startsWith("Bearer ")) {
        reply(401); return false;
    }
    unsigned difference = 0;
    for (unsigned i = 0; i < token.length(); ++i) difference |= token[i] ^ authorization[i + 7];
    if (difference) { reply(401); return false; }
    const auto origin = server.header("Origin");
    if (write && (origin != "http://192.168.4.1" || server.header("X-BreatheSense") != "1")) {
        reply(403); return false;
    }
    if (write && !urgent) {
        const auto now = clockMs();
        if (lastWrite && now - lastWrite < 300) { reply(429); return false; }
        lastWrite = now;
    }
    return true;
}
void stream(const String& path, const char* type) {
    auto file = LittleFS.open(path, FILE_READ);
    if (!file) { reply(404); return; }
    server.sendHeader("Cache-Control", "no-store");
    server.streamFile(file, type);
}
bool boolean(const char* key) { return server.arg(key) == "1"; }
double number(const char* key) {
    const auto field = server.arg(key);
    char* end = nullptr;
    const auto value = strtod(field.c_str(), &end);
    return field.length() && end && !*end ? value : NAN;
}
void routes() {
    const char* headers[] = {"Authorization", "Origin", "X-BreatheSense"};
    server.collectHeaders(headers, std::size(headers));
    server.on("/", HTTP_GET, [] { stream("/index.html", "text/html; charset=utf-8"); });
    server.on("/style.css", HTTP_GET, [] { stream("/style.css", "text/css"); });
    server.on("/app.mjs", HTTP_GET, [] { stream("/app.mjs", "text/javascript"); });
    server.on("/report.mjs", HTTP_GET, [] { stream("/report.mjs", "text/javascript"); });
    server.on("/device-view.mjs", HTTP_GET, [] { stream("/device-view.mjs", "text/javascript"); });
    server.on("/robust-view.mjs", HTTP_GET, [] { stream("/robust-view.mjs", "text/javascript"); });
    server.on("/api/v1/events", HTTP_GET, [] {
        if (!authenticate()) return;
        // Bounded single-event SSE response. Clients resume from snapshots without a backlog.
        const auto s = snapshot();
        server.send(200, "text/event-stream", "data: " + row(s) + "\n\n");
    });
    server.on("/api/v1/meta", HTTP_GET, [] {
        if (!authenticate()) return;
        reply(200, "{\"schema_version\":1,\"adaptive_enabled\":false,\"build_id\":\"" BS_BUILD_ID
                   "\",\"storage_errors\":" + String(storageErrors) + "}");
    });
    server.on("/api/v1/ledcurve", HTTP_GET, [] {
        if (!authenticate()) return;
        reply(200, ledCurveJson());
    });
    // Diagnostic bypass of the observational robust scalar pipeline: restores the previous behaviour without reflashing.
    // Not persistent; reboot returns to enabled. It cannot affect control, LED or guidance, which never read it.
    server.on("/api/v1/robust", HTTP_POST, [] {
        if (!authenticate(true)) return;
        const String mode = server.arg("mode");
        if (mode != "on" && mode != "off") { reply(400); return; }
        robustBypassRequest = mode == "off";
        reply(200, String("{\"robust_bypassed\":") + (robustBypassRequest ? "true" : "false") + "}");
    });
    server.on("/api/v1/diag", HTTP_GET, [] {
        if (!authenticate()) return;
        static RobustLive robust;   // static: keeps ~1.9 kB off the web task stack; only this handler (web task) uses it
        robustSnapshot(robust);     // on a timeout the previous copy is reported
        reply(200, diagJson(diagnostics(), robust, snapshot()));
    });
    server.on("/api/v1/start", HTTP_POST, [] {
        if (!authenticate(true)) return;
        if (!boolean("consent") || snapshot().guide.active || uxQueueMessagesWaiting(starts)) {
            reply(409); return;
        }
        Command command;
        command.record = boolean("record");
        command.raw = command.record && boolean("raw");
        if (command.record && (!mounted || !StoragePolicy::admit(history(nullptr),
                LittleFS.totalBytes() - LittleFS.usedBytes()))) {
            reply(507); return;
        }
        command.config.pace = number("pace");
        // One guidance palette (white / soft green, core/led.hpp). A `palette` argument sent by an older dashboard or a stored
        // configuration ("bench", "production", "bench_green_white", ...) is read and mapped to that single palette.
        // Brightness calibration (ADR-006 Amendment 5), bounded by Config::valid(): ceiling = peak at full ambient light,
        // dark = share of the ceiling available at 0 lux / missing sensor (0.2-1).
        if (server.arg("ceiling").length()) command.config.ceiling = number("ceiling");
        // Laboratory options, both OFF by default after the owner rejected always-lit guidance: an optional floor as a
        // percentage of the permitted peak (0 = natural zero endpoint, else 2-50) and renderer dithering (A/B).
        if (server.arg("minimum").length()) command.config.minimum = number("minimum") / 100.0;
        if (server.arg("dither").length()) command.config.dither = boolean("dither");
        if (boolean("longExhale")) {
            command.config.q = .4;
            command.config.exhaleOptIn = true;
        }
        if (boolean("evaluation")) {
            command.config.duration = 600000;
            command.config.baseline = command.config.post = 120000;
        }
        if (!command.config.valid()) { reply(400); return; }
        reply(xQueueSend(starts, &command, 0) == pdTRUE ? 202 : 409);
    });
    // Recurring standalone USB startup (ADR-007): a persistent owner policy, not a one-shot arm. The compiled-in bench
    // profile needs none of this; these endpoints only disable it, change its pace or restore the compiled-in default.
    server.on("/api/v1/standalone", HTTP_GET, [] { if (authenticate()) reply(200, standaloneStatus()); });
    server.on("/api/v1/standalone", HTTP_POST, [] {
        if (!authenticate(true)) return;
        if (snapshot().guide.active) { reply(409); return; }
        if (!boolean("consent") || !boolean("risk") || !server.arg("pace").length()) { reply(400); return; }
        reply(standaloneConfigure(true, number("pace"), true) ? 200 : 400, standaloneStatus());
    });
    server.on("/api/v1/standalone/disable", HTTP_POST, [] {
        if (!authenticate(true)) return;
        reply(standaloneConfigure(false, 12, false) ? 200 : 500, standaloneStatus());
    });
    server.on("/api/v1/standalone/default", HTTP_POST, [] {
        if (!authenticate(true)) return;
        reply(standaloneClear() ? 200 : 500, standaloneStatus());
    });
    server.on("/api/v1/stop", HTTP_POST, [] {
        if (!authenticate(true, true)) return;
        stopRequest = boolean("discomfort") ? 2 : 1;
        reply(202);
    });
    server.on("/api/v1/history", HTTP_GET, [] {
        if (!authenticate()) return;
        String list;
        history(&list);
        reply(200, list);
    });
    server.on("/api/v1/session", HTTP_GET, [] {
        if (!authenticate()) return;
        const auto id = server.arg("id");
        if (!hexName(id)) { reply(400); return; }
        const auto active = snapshot();
        if (active.guide.active && id == hexId(active.session)) { reply(409); return; }
        const auto kind = server.arg("kind");
        const String suffix = kind == "raw" ? ".raw" : kind == "hrs" ? ".hrs" : "";
        stream(root + id + suffix, "application/x-ndjson");
    });
    server.on("/api/v1/delete", HTTP_POST, [] {
        if (!authenticate(true)) return;
        const auto id = server.arg("id");
        const auto s = snapshot();
        if (!hexName(id) || (s.guide.active && id == hexId(s.session))) { reply(409); return; }
        bool ok = LittleFS.remove(root + id);
        for (const char* suffix : {".raw", ".hrs"}) {
            const auto sidecar = root + id + suffix;
            if (LittleFS.exists(sidecar)) ok = LittleFS.remove(sidecar) && ok;
        }
        reply(ok ? 200 : 404);
    });
    server.on("/api/v1/ble", HTTP_GET, [] { if (authenticate()) reply(200, bleStatus()); });
    server.on("/api/v1/ble", HTTP_POST, [] {
        if (!authenticate(true)) return;
        const auto command = server.arg("command");
        if (command == "scan") { reply(scanBle() ? 202 : 409); return; }
        if (command == "forget") { bleDeactivate(); reply(202); return; }
        if (command == "select" && boolean("subject"))
            reply(selectBle(server.arg("candidate").toInt()) ? 202 : 409);
        else reply(400);
    });
    server.onNotFound([] { reply(404); });
}

String secret(unsigned length) {
    constexpr char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789";
    String value;
    for (unsigned i = 0; i < length; ++i) value += alphabet[esp_random() % (sizeof(alphabet) - 1)];
    return value;
}
}

void usbService(void*) {
    char line[21]{};
    unsigned used = 0;
    for (;;) {
        for (unsigned i = 0; i < 64 && Serial.available(); ++i) {
            const char c = Serial.read();
            if (c == '\n' || c == '\r') {
                if (used < sizeof(line)) {
                    line[used] = 0;
                    if (used) usbActiveUntilMs = static_cast<uint32_t>(clockMs() + 500);
                    if (!strcmp(line, "enable")) { enableRequested = true; if (webTask) xTaskNotifyGive(webTask); }
                    if (!strcmp(line, "stop")) stopRequest = 1;
                    // USB-only standalone policy control, so it needs no Wi-Fi. Wi-Fi itself stays off until "enable" is
                    // typed; nothing in standalone start enables it. "standalone off" persists the disable and cancels a
                    // pending boot start of this boot; "standalone on [pace]" persists an enabled policy (owner consent is
                    // implied by typing it); "standalone default" restores the compiled-in profile.
                    if (!strcmp(line, "standalone")) Serial.println(standaloneStatus());
                    else if (!strcmp(line, "standalone off")) Serial.println(standaloneConfigure(false, 12, false) ? "standalone disabled (persistent)" : "standalone disable failed");
                    else if (!strncmp(line, "standalone on", 13)) {
                        const double pace = line[13] == ' ' ? atof(line + 14) : 6.0;
                        Serial.println(standaloneConfigure(true, pace, true) ? "standalone enabled (persistent)" : "standalone enable failed (pace 6..30)");
                    }
                    else if (!strcmp(line, "standalone default")) Serial.println(standaloneClear() ? "standalone policy cleared: compiled-in profile applies" : "clear failed");
                    if (!strcmp(line, "robust off") || !strcmp(line, "robust on")) {
                        robustBypassRequest = !strcmp(line, "robust off");
                        Serial.println(robustBypassRequest ? "robust scalar pipeline bypassed (not persistent)" : "robust scalar pipeline enabled");
                    }
                    if (!strcmp(line, "memory")) Serial.println(memoryJson());   // heap and per-task stack high-water marks
                    if (!strcmp(line, "power")) {
                        const auto d = diagnostics();
                        Serial.printf("power cpu_mhz=%lu chip_temp_c=%.1f control_busy_avg_us=%lu control_busy_max_us=%lu render_busy_avg_us=%lu render_busy_max_us=%lu wakes control=%lu render=%lu lux=%lu usb=%lu web=%lu ble=%lu heap_free=%lu uptime_ms=%llu\n",
                                      static_cast<unsigned long>(d.cpuMhz), double(d.chipTempC), static_cast<unsigned long>(d.controlBusyAvgUs),
                                      static_cast<unsigned long>(d.controlBusyMaxUs), static_cast<unsigned long>(d.renderBusyAvgUs),
                                      static_cast<unsigned long>(d.renderBusyMaxUs), static_cast<unsigned long>(d.wakesControl),
                                      static_cast<unsigned long>(d.wakesRender), static_cast<unsigned long>(d.wakesLux),
                                      static_cast<unsigned long>(d.wakesUsb), static_cast<unsigned long>(d.wakesWeb),
                                      static_cast<unsigned long>(d.wakesBle), static_cast<unsigned long>(d.heapFree),
                                      static_cast<unsigned long long>(d.now));
                    }
                    // Bench only: dark-frame LED transport benchmark and renderer cadence. Both refuse
                    // to act while a session is live.
                    if (!strcmp(line, "ledbench")) benchRequest = true;
                    if (!snapshot().guide.active) {
                        if (!strcmp(line, "led50")) renderRequest = 50;
                        if (!strcmp(line, "led100")) renderRequest = 100;
                        if (!strcmp(line, "led200")) renderRequest = 200;
                        // Laboratory CPU frequency comparison (not persisted, inactive only). 160 MHz is the default and
                        // is NOT changed by this firmware; 80 MHz is the supported lower step for measuring B vs C.
                        if (!strcmp(line, "cpu80")) { setCpuFrequencyMhz(80); Serial.println("cpu 80 MHz (lab, not persisted)"); }
                        if (!strcmp(line, "cpu160")) { setCpuFrequencyMhz(160); Serial.println("cpu 160 MHz"); }
                    }
                }
                used = 0;
            } else if (used < sizeof(line)) {
                line[used++] = c;
            }
        }
        // USB console polling: 50 ms while a session is live (so a USB `stop` stays prompt), 250 ms otherwise.
        ++wakesUsb;
        vTaskDelay(pdMS_TO_TICKS(snapshot().guide.active ? 50 : 250));
    }
}

void runWeb(void*) {
    mounted = LittleFS.begin(false);
    if (mounted) LittleFS.mkdir("/session");
    routes();
    for (;;) {
        if (enableRequested.exchange(false) && !enabled && mounted && LittleFS.exists("/index.html")) {
            WiFi.mode(WIFI_AP);
            const String password = secret(20);
            token = secret(32);
            const String ssid = "BreatheSense-" + hexId(esp_random()).substring(0, 4);
            if (WiFi.softAP(ssid.c_str(), password.c_str(), 1, false, 1)) {
                enabled = true;
                wifiStartedMs = static_cast<uint32_t>(clockMs());
                server.begin();
                Serial.printf("SSID %s\nWPA passphrase %s\nLocal access code %s\nhttp://192.168.4.1\n",
                              ssid.c_str(), password.c_str(), token.c_str());
            }
        }
        if (mounted) drain();
        if (enabled) {
            const uint64_t t0 = esp_timer_get_time();
            server.handleClient();
            if (esp_timer_get_time() - t0 > 1000) httpActiveUntilMs = static_cast<uint32_t>(clockMs() + 500);   // a request was served
        }
        // Event-driven idle: with the access point off and nothing being recorded the task sleeps on a notification
        // (sent by the USB `enable` command) with a 500 ms backstop instead of waking every 5 ms. It keeps the 5 ms
        // cadence only while the dashboard is served or a recording is being written.
        ++wakesWeb;
        const bool busy = enabled || recordingSession.load() != 0 || uxQueueMessagesWaiting(observations) != 0 ||
                          uxQueueMessagesWaiting(rawFrames) != 0 || uxQueueMessagesWaiting(beats) != 0;
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(busy ? 5 : 500));
    }
}
}
