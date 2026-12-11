#pragma once
// External physiological observation ingestion, wire contract v1 (BreatheSense <- phone companion over BLE GATT).
//
// Portable and allocation-free: the same header is compiled for the ESP32-C6 firmware, the native tests and the
// generated cross-language test vectors used by the iOS companion. It owns exactly three things:
//   1. the versioned, bounded frame codec (little-endian, CRC-16/CCITT-FALSE trailer, fixed maximum frame size);
//   2. strict validation, replay/duplicate rejection and a token-bucket rate limit;
//   3. a bounded ring of accepted observations plus diagnostic counters.
// It never touches radar, LED, guidance or STOP state. Observations are *evidence for display and later alignment*,
// not control input: nothing in this file is read by the adaptive-guidance path (docs/architecture/BLE_INGEST_V1.md).
//
// Time model. The phone is the only party that knows wall-clock (UTC) time, so every measurement carries the
// original HealthKit interval (start, duration) in phone UTC milliseconds. The firmware adds only its own monotonic
// receive time. Mapping the measurement onto the device timeline is receive-based and therefore *estimated*; the
// uncertainty is the BLE/queue latency, never hidden: the original UTC stamps are kept and exported unchanged.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>

namespace bs::ingest {
constexpr uint8_t version = 1;
constexpr size_t maxFrame = 128;           // largest frame either side may send (fits an ATT MTU of 131+)
constexpr size_t ringCapacity = 32;        // accepted observations kept for the dashboard
constexpr unsigned seqWindow = 64;         // sequence numbers remembered below the high-water mark
constexpr unsigned maxChunkBeats = 16;
constexpr unsigned maxSeriesChunks = 16;   // stored beats per series = 16 x 16 = 256; beyond that the loss is counted, never hidden
constexpr unsigned seriesSlots = 2;        // most recent heartbeat series kept at full resolution
constexpr unsigned maxSeriesBeats = maxSeriesChunks * maxChunkBeats;
constexpr uint32_t liveWindowMs = 30000;   // age (send - measurement end) above which "live" is never claimed
constexpr uint32_t recentWindowMs = 900000;
constexpr int64_t minEpochMs = 1577836800000LL;   // 2020-01-01
constexpr int64_t maxEpochMs = 4102444800000LL;   // 2100-01-01
constexpr uint32_t maxDurationMs = 86400000;
constexpr int64_t futureToleranceMs = 60000;
constexpr uint32_t bucketBurst = 40;
constexpr uint32_t bucketPerSecond = 20;
constexpr uint32_t syncMinIntervalMs = 5000;
constexpr uint16_t capChunks = 1, capSync = 2;

enum class Type : uint8_t { Hello = 1, HelloAck = 2, Obs = 3, Chunk = 4, Ack = 5, SyncReq = 6, SyncResp = 7 };
enum Metric : uint8_t { HeartRate = 1, Sdnn = 2, Spo2 = 3, Respiration = 4, EcgMeanHr = 5, EcgClass = 6, BeatSeries = 7 };
enum Unit : uint8_t { Bpm = 1, Ms = 2, Percent = 3, PerMin = 4, Code = 5 };
enum Class : uint8_t { Live = 0, Intermittent = 1, Historical = 2 };
enum Timing : uint8_t { TimingUnknown = 0, TimingSource = 1, TimingEstimated = 2 };
enum SourceKind : uint8_t { SourceUnknown = 0, SourceWatch = 1, SourcePhone = 2, SourceThirdParty = 3, SourceStrap = 4 };
enum Status : uint8_t {
    Ok = 0, Duplicate, BadCrc, BadVersion, BadLength, BadField, BadRange, BadTime, StaleSeq, NoHello, RateLimited,
    UnknownType, SyncRate, statusCount
};

inline const char* statusName(unsigned s) {
    static const char* const names[] = {"ok", "duplicate", "crc", "version", "length", "field", "range", "time", "stale",
                                        "no_hello", "rate", "type", "sync_rate"};
    return s < statusCount ? names[s] : "?";
}
inline const char* metricName(unsigned m) {
    static const char* const names[] = {"?", "hr", "sdnn", "spo2", "resp", "ecg_hr", "ecg_class", "beats"};
    return m < 8 ? names[m] : "?";
}
inline const char* unitName(unsigned u) {
    static const char* const names[] = {"?", "bpm", "ms", "percent", "per_min", "code"};
    return u < 6 ? names[u] : "?";
}
inline const char* className(unsigned c) {
    static const char* const names[] = {"live", "intermittent", "historical"};
    return c < 3 ? names[c] : "?";
}
inline const char* timingName(unsigned t) {
    static const char* const names[] = {"unknown", "source", "estimated"};
    return t < 3 ? names[t] : "?";
}
inline const char* sourceKindName(unsigned k) {
    static const char* const names[] = {"unknown", "watch", "phone", "third_party", "strap"};
    return k < 5 ? names[k] : "?";
}

inline uint16_t crc16(const uint8_t* data, size_t size) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < size; ++i) {
        crc ^= uint16_t(data[i]) << 8;
        for (int bit = 0; bit < 8; ++bit) crc = crc & 0x8000 ? uint16_t((crc << 1) ^ 0x1021) : uint16_t(crc << 1);
    }
    return crc;
}

struct Writer {
    uint8_t* out;
    size_t cap, size = 0;
    bool ok = true;
    void u8(uint8_t v) { if (size < cap) out[size++] = v; else ok = false; }
    void u16(uint16_t v) { u8(uint8_t(v)); u8(uint8_t(v >> 8)); }
    void u32(uint32_t v) { u16(uint16_t(v)); u16(uint16_t(v >> 16)); }
    void u64(uint64_t v) { u32(uint32_t(v)); u32(uint32_t(v >> 32)); }
    void i64(int64_t v) { u64(uint64_t(v)); }
    void f32(float v) { uint32_t bits; std::memcpy(&bits, &v, 4); u32(bits); }
    size_t finish() { const uint16_t crc = crc16(out, size); u16(crc); return ok ? size : 0; }
};
struct Reader {
    const uint8_t* in;
    size_t size, at = 0;
    bool ok = true;
    uint8_t u8() { if (at < size) return in[at++]; ok = false; return 0; }
    uint16_t u16() { const uint16_t lo = u8(); return uint16_t(lo | uint16_t(u8()) << 8); }
    uint32_t u32() { const uint32_t lo = u16(); return lo | uint32_t(u16()) << 16; }
    uint64_t u64() { const uint64_t lo = u32(); return lo | uint64_t(u32()) << 32; }
    int64_t i64() { return int64_t(u64()); }
    float f32() { const uint32_t bits = u32(); float v; std::memcpy(&v, &bits, 4); return v; }
};

struct Hello { uint16_t caps = 0, maxFrame = 0; uint32_t session = 0; int64_t sendMs = 0; };
struct HelloAck { uint8_t status = Ok; uint16_t caps = 0, maxFrame = 0, window = 0, capacity = 0; uint32_t boot = 0, monoMs = 0; };
struct Observation {
    uint32_t seq = 0;
    uint8_t metric = 0, unit = 0, cls = Live, timing = TimingUnknown, sourceKind = SourceUnknown;
    uint32_t source = 0;      // pseudonym: first 32 bits of a salted hash, never a name or identifier
    int64_t startMs = 0;      // original measurement start, UTC ms (HealthKit startDate)
    uint32_t durationMs = 0;  // end - start (0 for instantaneous samples)
    float value = 0;
    int64_t recvMs = 0;       // phone clock: sample delivered to the companion app
    int64_t sendMs = 0;       // phone clock: frame composed
};
struct Chunk {
    uint32_t seq = 0, source = 0;
    uint8_t metric = BeatSeries, cls = Live, timing = TimingUnknown, sourceKind = SourceUnknown;
    int64_t seriesStartMs = 0, recvMs = 0, sendMs = 0;
    uint16_t index = 0, total = 0;
    uint8_t count = 0;
    uint32_t offsets[maxChunkBeats]{};   // ms since series start; bit 31 = "preceded by a gap"
};
struct AckFrame { uint32_t seq = 0; uint8_t status = Ok; uint32_t espMs = 0; };
struct SyncRequest { uint32_t txn = 0; int64_t t1 = 0; };
struct SyncResponse { uint32_t txn = 0, t2 = 0, t3 = 0; int64_t t1 = 0; uint8_t status = Ok; };

inline size_t encode(const Hello& m, uint8_t* out, size_t cap) {
    Writer w{out, cap}; w.u8(version); w.u8(uint8_t(Type::Hello)); w.u16(m.caps); w.u16(m.maxFrame); w.u32(m.session); w.i64(m.sendMs);
    return w.finish();
}
inline size_t encode(const HelloAck& m, uint8_t* out, size_t cap) {
    Writer w{out, cap}; w.u8(version); w.u8(uint8_t(Type::HelloAck)); w.u8(m.status); w.u16(m.caps); w.u16(m.maxFrame);
    w.u16(m.window); w.u16(m.capacity); w.u32(m.boot); w.u32(m.monoMs);
    return w.finish();
}
inline size_t encode(const Observation& m, uint8_t* out, size_t cap) {
    Writer w{out, cap}; w.u8(version); w.u8(uint8_t(Type::Obs)); w.u32(m.seq); w.u8(m.metric); w.u8(m.unit); w.u8(m.cls);
    w.u8(m.timing); w.u32(m.source); w.u8(m.sourceKind); w.i64(m.startMs); w.u32(m.durationMs); w.f32(m.value);
    w.i64(m.recvMs); w.i64(m.sendMs);
    return w.finish();
}
inline size_t encode(const Chunk& m, uint8_t* out, size_t cap) {
    if (m.count > maxChunkBeats) return 0;
    Writer w{out, cap}; w.u8(version); w.u8(uint8_t(Type::Chunk)); w.u32(m.seq); w.u8(m.metric); w.u8(m.cls); w.u8(m.timing);
    w.u32(m.source); w.u8(m.sourceKind); w.i64(m.seriesStartMs); w.i64(m.recvMs); w.i64(m.sendMs); w.u16(m.index);
    w.u16(m.total); w.u8(m.count);
    for (unsigned i = 0; i < m.count; ++i) w.u32(m.offsets[i]);
    return w.finish();
}
inline size_t encode(const AckFrame& m, uint8_t* out, size_t cap) {
    Writer w{out, cap}; w.u8(version); w.u8(uint8_t(Type::Ack)); w.u32(m.seq); w.u8(m.status); w.u32(m.espMs);
    return w.finish();
}
inline size_t encode(const SyncRequest& m, uint8_t* out, size_t cap) {
    Writer w{out, cap}; w.u8(version); w.u8(uint8_t(Type::SyncReq)); w.u32(m.txn); w.i64(m.t1);
    return w.finish();
}
inline size_t encode(const SyncResponse& m, uint8_t* out, size_t cap) {
    Writer w{out, cap}; w.u8(version); w.u8(uint8_t(Type::SyncResp)); w.u32(m.txn); w.i64(m.t1); w.u32(m.t2); w.u32(m.t3); w.u8(m.status);
    return w.finish();
}

// Frame envelope check shared by every decoder: length bounds, trailing CRC, version.
inline Status envelope(const uint8_t* data, size_t size, uint8_t& type) {
    if (!data || size < 4 || size > maxFrame) return BadLength;
    const uint16_t crc = uint16_t(data[size - 2] | data[size - 1] << 8);
    if (crc != crc16(data, size - 2)) return BadCrc;
    if (data[0] != version) return BadVersion;
    type = data[1];
    return Ok;
}
inline bool decode(const uint8_t* d, size_t n, Hello& m) {
    Reader r{d, n - 2, 2}; m.caps = r.u16(); m.maxFrame = r.u16(); m.session = r.u32(); m.sendMs = r.i64();
    return r.ok && r.at == r.size;
}
inline bool decode(const uint8_t* d, size_t n, HelloAck& m) {
    Reader r{d, n - 2, 2}; m.status = r.u8(); m.caps = r.u16(); m.maxFrame = r.u16(); m.window = r.u16(); m.capacity = r.u16();
    m.boot = r.u32(); m.monoMs = r.u32();
    return r.ok && r.at == r.size;
}
inline bool decode(const uint8_t* d, size_t n, Observation& m) {
    Reader r{d, n - 2, 2}; m.seq = r.u32(); m.metric = r.u8(); m.unit = r.u8(); m.cls = r.u8(); m.timing = r.u8();
    m.source = r.u32(); m.sourceKind = r.u8(); m.startMs = r.i64(); m.durationMs = r.u32(); m.value = r.f32();
    m.recvMs = r.i64(); m.sendMs = r.i64();
    return r.ok && r.at == r.size;
}
inline bool decode(const uint8_t* d, size_t n, Chunk& m) {
    Reader r{d, n - 2, 2}; m.seq = r.u32(); m.metric = r.u8(); m.cls = r.u8(); m.timing = r.u8(); m.source = r.u32();
    m.sourceKind = r.u8(); m.seriesStartMs = r.i64(); m.recvMs = r.i64(); m.sendMs = r.i64(); m.index = r.u16();
    m.total = r.u16(); m.count = r.u8();
    if (!r.ok || m.count > maxChunkBeats) return false;
    for (unsigned i = 0; i < m.count; ++i) m.offsets[i] = r.u32();
    return r.ok && r.at == r.size;
}
inline bool decode(const uint8_t* d, size_t n, AckFrame& m) {
    Reader r{d, n - 2, 2}; m.seq = r.u32(); m.status = r.u8(); m.espMs = r.u32();
    return r.ok && r.at == r.size;
}
inline bool decode(const uint8_t* d, size_t n, SyncRequest& m) {
    Reader r{d, n - 2, 2}; m.txn = r.u32(); m.t1 = r.i64();
    return r.ok && r.at == r.size;
}
inline bool decode(const uint8_t* d, size_t n, SyncResponse& m) {
    Reader r{d, n - 2, 2}; m.txn = r.u32(); m.t1 = r.i64(); m.t2 = r.u32(); m.t3 = r.u32(); m.status = r.u8();
    return r.ok && r.at == r.size;
}

// Metric/unit/range table. A metric that HealthKit did not produce is never invented: the contract has no default.
struct Limits { uint8_t unit; float lo, hi; };
inline bool limits(uint8_t metric, Limits& out) {
    switch (metric) {
        case HeartRate: out = {Bpm, 20.f, 300.f}; return true;
        case Sdnn: out = {Ms, 0.f, 1000.f}; return true;
        case Spo2: out = {Percent, 50.f, 100.f}; return true;
        case Respiration: out = {PerMin, 2.f, 80.f}; return true;
        case EcgMeanHr: out = {Bpm, 20.f, 300.f}; return true;
        case EcgClass: out = {Code, 0.f, 255.f}; return true;
        default: return false;
    }
}

struct Stored {
    uint32_t n = 0;           // monotonically increasing acceptance counter (clients de-duplicate on it)
    uint32_t seq = 0, source = 0, espMs = 0, durationMs = 0;
    int64_t startMs = 0, recvMs = 0, sendMs = 0;
    float value = 0;
    uint8_t metric = 0, unit = 0, cls = Live, declared = Live, timing = 0, sourceKind = 0;
};
struct Counters {
    uint32_t frames = 0, accepted = 0, duplicates = 0, reclassified = 0, hellos = 0, syncs = 0, chunks = 0, beats = 0;
    uint32_t peerResets = 0, seriesEvicted = 0, beatsNotStored = 0, chunkDuplicates = 0;
    uint32_t rejected[statusCount]{};
    uint32_t perMetric[8]{};
};

// One heartbeat series at full resolution: every received beat offset (ms since the series start, bit 31 = preceded by a gap)
// in its original chunk position. Missing chunks stay missing (mask) and over-long series are flagged truncated.
struct Series {
    bool used = false, truncated = false;
    uint8_t cls = Live, declared = Live, timing = 0, sourceKind = 0;
    uint16_t total = 0, mask = 0;
    uint32_t source = 0, espMs = 0, order = 0, notStored = 0;
    int64_t startMs = 0, recvMs = 0, sendMs = 0;
    uint8_t counts[maxSeriesChunks]{};
    uint32_t offsets[maxSeriesBeats]{};
    bool complete() const { return !truncated && total && total <= maxSeriesChunks && mask == uint16_t((1u << total) - 1); }
    unsigned stored() const { unsigned n = 0; for (unsigned i = 0; i < maxSeriesChunks; ++i) if (mask >> i & 1) n += counts[i]; return n; }
};

class Ingestor {
public:
    // Fresh connection: the handshake must be repeated; sequence memory deliberately survives so replay across a
    // reconnect is still refused.
    void disconnected() { hello_ = false; }
    void setBoot(uint32_t boot) { boot_ = boot; }
    bool helloDone() const { return hello_; }
    uint32_t session() const { return session_; }
    uint32_t boot() const { return boot_; }
    const Counters& counters() const { return c_; }
    uint32_t highWater() const { return high_; }
    unsigned size() const { return stored_ < ringCapacity ? stored_ : unsigned(ringCapacity); }
    // i = 0 is the oldest retained observation.
    const Stored& at(unsigned i) const {
        const unsigned count = size();
        return ring_[(stored_ - count + i) % ringCapacity];
    }
    uint32_t lastAcceptedEspMs() const { return lastEsp_; }
    const Series& series(unsigned i) const { return series_[i]; }
    // Explicit peer replacement or revocation: the new phone starts its own sequence space, so nothing of the previous
    // peer's replay window, observations or series may remain. Counters survive for diagnostics.
    void resetPeer() {
        hello_ = false; seqInit_ = false; seen_ = 0; high_ = 0; session_ = 0; stored_ = 0; syncInit_ = false;
        for (auto& s : series_) s = Series{};
        ++c_.peerResets;
    }
    bool anyAccepted() const { return c_.accepted > 0; }

    // Processes one received write. Always bounded and non-blocking. `reply` receives at most one frame; replyLen == 0
    // means "nothing to send" (an unauthenticated-looking or unparsable frame is dropped silently and only counted).
    Status handle(const uint8_t* data, size_t size, uint32_t nowMs, uint8_t* reply, size_t& replyLen) {
        replyLen = 0;
        ++c_.frames;
        uint8_t type = 0;
        Status status = envelope(data, size, type);
        if (status != Ok) return reject(status);
        if (!take(nowMs)) {
            ++c_.rejected[RateLimited];
            return RateLimited;   // dropped without ack: the phone retries after its own back-off
        }
        switch (type) {
            case uint8_t(Type::Hello): return onHello(data, size, nowMs, reply, replyLen);
            case uint8_t(Type::Obs): return onObservation(data, size, nowMs, reply, replyLen);
            case uint8_t(Type::Chunk): return onChunk(data, size, nowMs, reply, replyLen);
            case uint8_t(Type::SyncReq): return onSync(data, size, nowMs, reply, replyLen);
            default: return reject(UnknownType);
        }
    }

    // Full-resolution heartbeat intervals: every stored chunk with its original index, offsets in ms since the series start,
    // and the indices (within the series) of beats that follow a gap. Missing chunks are simply absent: loss is explicit.
    size_t beatsJson(char* out, size_t cap) const {
        size_t n = 0;
        auto add = [&](const char* fmt, auto... args) {
            if (n >= cap) return;
            const int w = std::snprintf(out + n, cap - n, fmt, args...);
            if (w < 0 || size_t(w) >= cap - n) n = cap; else n += size_t(w);
        };
        add("%s", "{\"v\":1,\"series\":[");
        bool firstSeries = true;
        for (unsigned i = 0; i < seriesSlots; ++i) {
            const Series& r = series_[i];
            if (!r.used) continue;
            add("%s{\"src\":\"%08x\",\"t0\":%lld,\"total\":%u,\"complete\":%s,\"truncated\":%s,\"not_stored\":%u,\"cls\":\"%s\",\"chunks\":[",
                firstSeries ? "" : ",", r.source, static_cast<long long>(r.startMs), r.total, r.complete() ? "true" : "false",
                r.truncated ? "true" : "false", r.notStored, className(r.cls));
            firstSeries = false;
            bool firstChunk = true;
            for (unsigned c = 0; c < maxSeriesChunks; ++c) {
                if (!(r.mask >> c & 1)) continue;
                add("%s{\"i\":%u,\"off\":[", firstChunk ? "" : ",", c);
                firstChunk = false;
                for (unsigned b = 0; b < r.counts[c]; ++b) add("%s%u", b ? "," : "", r.offsets[c * maxChunkBeats + b] & 0x7FFFFFFFu);
                add("%s", "],\"gap\":[");
                bool firstGap = true;
                for (unsigned b = 0; b < r.counts[c]; ++b)
                    if (r.offsets[c * maxChunkBeats + b] & 0x80000000u) { add("%s%u", firstGap ? "" : ",", c * maxChunkBeats + b); firstGap = false; }
                add("%s", "]}");
            }
            add("%s", "]}");
        }
        add("%s", "]}");
        return n >= cap ? 0 : n;
    }

    // JSON for the dashboard. Bounded by `cap`; returns the length written (0 on overflow).
    size_t json(char* out, size_t cap, uint32_t nowMs, bool bleConnected) const {
        size_t n = 0;
        auto add = [&](const char* fmt, auto... args) {
            if (n >= cap) return;
            const int w = std::snprintf(out + n, cap - n, fmt, args...);
            if (w < 0 || size_t(w) >= cap - n) n = cap; else n += size_t(w);
        };
        add("{\"v\":%u,\"boot\":%u,\"now\":%u,\"connected\":%s,\"hello\":%s,\"session\":%u,\"high\":%u,\"counters\":{"
            "\"frames\":%u,\"accepted\":%u,\"duplicates\":%u,\"reclassified\":%u,\"hellos\":%u,\"syncs\":%u,\"chunks\":%u,"
            "\"beats\":%u,\"rejected\":{",
            unsigned(version), boot_, nowMs, bleConnected ? "true" : "false", hello_ ? "true" : "false", session_, high_,
            c_.frames, c_.accepted, c_.duplicates, c_.reclassified, c_.hellos, c_.syncs, c_.chunks, c_.beats);
        for (unsigned s = 1; s < statusCount; ++s) add("%s\"%s\":%u", s > 1 ? "," : "", statusName(s), c_.rejected[s]);
        add("%s", "},\"metrics\":{");
        for (unsigned m = 1; m <= 7; ++m) add("%s\"%s\":%u", m > 1 ? "," : "", metricName(m), c_.perMetric[m]);
        add("%s", "}},\"series\":[");
        for (unsigned i = 0, first = 1; i < seriesSlots; ++i) {
            const Series& r = series_[i];
            if (!r.used) continue;
            add("%s{\"src\":\"%08x\",\"t0\":%lld,\"total\":%u,\"mask\":%u,\"stored\":%u,\"not_stored\":%u,\"complete\":%s,\"truncated\":%s,"
                "\"cls\":\"%s\",\"esp\":%u}", first ? "" : ",", r.source, static_cast<long long>(r.startMs), r.total, r.mask, r.stored(), r.notStored,
                r.complete() ? "true" : "false", r.truncated ? "true" : "false", className(r.cls), r.espMs);
            first = 0;
        }
        add("%s", "],\"obs\":[");
        for (unsigned i = 0; i < size(); ++i) {
            const Stored& o = at(i);
            add("%s{\"n\":%u,\"seq\":%u,\"m\":\"%s\",\"u\":\"%s\",\"v\":%.3f,\"t0\":%lld,\"d\":%u,\"cls\":\"%s\","
                "\"decl\":\"%s\",\"tq\":\"%s\",\"src\":\"%08x\",\"sk\":\"%s\",\"rx\":%lld,\"tx\":%lld,\"esp\":%u}",
                i ? "," : "", o.n, o.seq, metricName(o.metric), unitName(o.unit), double(o.value),
                static_cast<long long>(o.startMs), o.durationMs, className(o.cls), className(o.declared), timingName(o.timing),
                o.source, sourceKindName(o.sourceKind), static_cast<long long>(o.recvMs), static_cast<long long>(o.sendMs), o.espMs);
        }
        add("%s", "]}");
        return n >= cap ? 0 : n;
    }

private:
    Counters c_;
    Stored ring_[ringCapacity];
    Series series_[seriesSlots];
    uint32_t seriesOrder_ = 0;
    unsigned stored_ = 0;
    uint32_t boot_ = 0, session_ = 0, high_ = 0, lastEsp_ = 0, acceptedN_ = 0;
    uint64_t seen_ = 0;           // bit i set: sequence (high_ - i) was accepted
    bool hello_ = false, seqInit_ = false;
    uint32_t tokens_ = bucketBurst * 1000, lastRefill_ = 0, lastSync_ = 0;
    bool refillInit_ = false, syncInit_ = false;

    Status reject(Status s) {
        ++c_.rejected[s];
        return s;
    }
    bool take(uint32_t nowMs) {   // token bucket in milli-tokens
        if (!refillInit_) { refillInit_ = true; lastRefill_ = nowMs; }
        const uint32_t elapsed = nowMs - lastRefill_;
        lastRefill_ = nowMs;
        const uint64_t refilled = uint64_t(tokens_) + uint64_t(elapsed) * bucketPerSecond;
        tokens_ = refilled > bucketBurst * 1000ull ? bucketBurst * 1000u : uint32_t(refilled);
        if (tokens_ < 1000) return false;
        tokens_ -= 1000;
        return true;
    }
    Status ack(uint32_t seq, Status s, uint32_t nowMs, uint8_t* reply, size_t& replyLen) {
        replyLen = encode(AckFrame{seq, s, nowMs}, reply, maxFrame);
        if (s != Ok) ++c_.rejected[s];
        return s;
    }
    // Replay window: a sequence is "new" only if above the high-water mark or inside the window and unseen.
    Status checkSeq(uint32_t seq) const {
        if (!seqInit_ || int32_t(seq - high_) > 0) return Ok;
        const uint32_t back = high_ - seq;
        if (back >= seqWindow) return StaleSeq;
        return (seen_ >> back) & 1 ? Duplicate : Ok;
    }
    void markSeq(uint32_t seq) {
        if (!seqInit_) { seqInit_ = true; high_ = seq; seen_ = 1; return; }
        if (int32_t(seq - high_) > 0) {
            const uint32_t shift = seq - high_;
            seen_ = shift >= 64 ? 0 : seen_ << shift;
            seen_ |= 1;
            high_ = seq;
        } else seen_ |= uint64_t(1) << (high_ - seq);
    }
    static Class derive(uint8_t declared, int64_t ageMs) {
        Class c = Class(declared);
        if (ageMs > int64_t(recentWindowMs)) return Historical;
        if (c == Live && ageMs > int64_t(liveWindowMs)) return Intermittent;
        return c;
    }
    void store(const Stored& s) {
        ring_[stored_ % ringCapacity] = s;
        ring_[stored_ % ringCapacity].n = ++acceptedN_;
        ++stored_;
        ++c_.accepted;
        lastEsp_ = s.espMs;
    }
    static bool timesOk(int64_t startMs, uint32_t durationMs, int64_t recvMs, int64_t sendMs) {
        const int64_t end = startMs + int64_t(durationMs);
        return startMs >= minEpochMs && end <= maxEpochMs && sendMs >= minEpochMs && sendMs <= maxEpochMs &&
               recvMs >= minEpochMs && recvMs <= sendMs + 1000 && durationMs <= maxDurationMs &&
               end <= sendMs + futureToleranceMs;
    }
    Status onHello(const uint8_t* d, size_t n, uint32_t nowMs, uint8_t* reply, size_t& replyLen) {
        Hello h;
        if (!decode(d, n, h)) return reject(BadLength);
        HelloAck a;
        if (h.maxFrame < 64) { a.status = BadField; }
        a.caps = capChunks | capSync;
        a.maxFrame = uint16_t(h.maxFrame < maxFrame ? h.maxFrame : maxFrame);
        a.window = seqWindow;
        a.capacity = ringCapacity;
        a.boot = boot_;
        a.monoMs = nowMs;
        replyLen = encode(a, reply, maxFrame);
        if (a.status != Ok) return reject(Status(a.status));
        hello_ = true;
        session_ = h.session;
        ++c_.hellos;
        return Ok;
    }
    Status onObservation(const uint8_t* d, size_t n, uint32_t nowMs, uint8_t* reply, size_t& replyLen) {
        Observation o;
        if (!decode(d, n, o)) return reject(BadLength);
        if (!hello_) return ack(o.seq, NoHello, nowMs, reply, replyLen);
        Limits lim;
        if (!limits(o.metric, lim) || o.unit != lim.unit || o.cls > Historical || o.timing > TimingEstimated ||
            o.sourceKind > SourceStrap)
            return ack(o.seq, BadField, nowMs, reply, replyLen);
        if (!std::isfinite(o.value) || o.value < lim.lo || o.value > lim.hi) return ack(o.seq, BadRange, nowMs, reply, replyLen);
        if (!timesOk(o.startMs, o.durationMs, o.recvMs, o.sendMs)) return ack(o.seq, BadTime, nowMs, reply, replyLen);
        const Status seq = checkSeq(o.seq);
        if (seq == Duplicate) { ++c_.duplicates; replyLen = encode(AckFrame{o.seq, Duplicate, nowMs}, reply, maxFrame); return Duplicate; }
        if (seq != Ok) return ack(o.seq, seq, nowMs, reply, replyLen);
        const int64_t age = o.sendMs - (o.startMs + int64_t(o.durationMs));
        Stored s;
        s.seq = o.seq; s.source = o.source; s.espMs = nowMs; s.durationMs = o.durationMs;
        s.startMs = o.startMs; s.recvMs = o.recvMs; s.sendMs = o.sendMs; s.value = o.value;
        s.metric = o.metric; s.unit = o.unit; s.declared = o.cls; s.timing = o.timing; s.sourceKind = o.sourceKind;
        s.cls = derive(o.cls, age);
        if (s.cls != o.cls) ++c_.reclassified;
        markSeq(o.seq);
        store(s);
        ++c_.perMetric[o.metric];
        replyLen = encode(AckFrame{o.seq, Ok, nowMs}, reply, maxFrame);
        return Ok;
    }
    Status onChunk(const uint8_t* d, size_t n, uint32_t nowMs, uint8_t* reply, size_t& replyLen) {
        Chunk k;
        if (!decode(d, n, k)) return reject(BadLength);
        if (!hello_) return ack(k.seq, NoHello, nowMs, reply, replyLen);
        if (k.metric != BeatSeries || k.cls > Historical || k.timing > TimingEstimated || k.sourceKind > SourceStrap ||
            k.total == 0 || k.index >= k.total || k.count == 0 || (k.index + 1 < k.total && k.count != maxChunkBeats))
            return ack(k.seq, BadField, nowMs, reply, replyLen);   // every chunk but the last is full, so a beat's position is index*16 + i
        uint32_t last = 0;
        for (unsigned i = 0; i < k.count; ++i) {
            const uint32_t off = k.offsets[i] & 0x7FFFFFFFu;
            if (off > maxDurationMs || (i && off < last)) return ack(k.seq, BadRange, nowMs, reply, replyLen);
            last = off;
        }
        if (!timesOk(k.seriesStartMs, last, k.recvMs, k.sendMs)) return ack(k.seq, BadTime, nowMs, reply, replyLen);
        const Status seq = checkSeq(k.seq);
        if (seq == Duplicate) { ++c_.duplicates; replyLen = encode(AckFrame{k.seq, Duplicate, nowMs}, reply, maxFrame); return Duplicate; }
        if (seq != Ok) return ack(k.seq, seq, nowMs, reply, replyLen);

        // Series identity is (source pseudonym, series start). Find it, or take a free / the oldest slot.
        Series* slot = nullptr;
        for (auto& s : series_) if (s.used && s.source == k.source && s.startMs == k.seriesStartMs) slot = &s;
        if (slot && slot->total != k.total) return ack(k.seq, BadField, nowMs, reply, replyLen);   // inconsistent series
        const bool stored = k.index < maxSeriesChunks;
        if (slot && stored && (slot->mask >> k.index & 1)) {   // same chunk again under a new sequence number: keep the first, ack it
            markSeq(k.seq);
            ++c_.duplicates; ++c_.chunkDuplicates;
            replyLen = encode(AckFrame{k.seq, Duplicate, nowMs}, reply, maxFrame);
            return Duplicate;
        }
        if (slot && stored) {   // beat times must stay ordered across neighbouring chunks that are already present
            if (k.index > 0 && slot->mask >> (k.index - 1) & 1 &&
                (slot->offsets[(k.index - 1) * maxChunkBeats + maxChunkBeats - 1] & 0x7FFFFFFFu) > (k.offsets[0] & 0x7FFFFFFFu))
                return ack(k.seq, BadRange, nowMs, reply, replyLen);
            if (unsigned(k.index) + 1 < maxSeriesChunks && slot->mask >> (k.index + 1) & 1 &&
                last > (slot->offsets[(k.index + 1) * maxChunkBeats] & 0x7FFFFFFFu))
                return ack(k.seq, BadRange, nowMs, reply, replyLen);
        }
        if (!slot) {
            for (auto& s : series_) if (!s.used) { slot = &s; break; }
            if (!slot) {
                slot = &series_[0];
                for (auto& s : series_) if (s.order < slot->order) slot = &s;
                ++c_.seriesEvicted;
            }
            *slot = Series{};
            slot->used = true; slot->source = k.source; slot->startMs = k.seriesStartMs; slot->total = k.total;
            slot->order = ++seriesOrder_;
        }
        slot->espMs = nowMs; slot->recvMs = k.recvMs; slot->sendMs = k.sendMs; slot->timing = k.timing; slot->sourceKind = k.sourceKind;
        const uint8_t cls = derive(k.cls, k.sendMs - (k.seriesStartMs + int64_t(last)));
        if (cls > slot->cls || !slot->mask) slot->cls = cls;   // a series is only as live as its oldest chunk
        slot->declared = k.cls;
        if (stored) {
            slot->mask = uint16_t(slot->mask | (1u << k.index));
            slot->counts[k.index] = k.count;
            std::memcpy(&slot->offsets[k.index * maxChunkBeats], k.offsets, k.count * sizeof(uint32_t));
        } else {
            slot->truncated = true;
            slot->notStored += k.count;
            c_.beatsNotStored += k.count;
        }
        Stored s;
        s.seq = k.seq; s.source = k.source; s.espMs = nowMs; s.durationMs = last; s.startMs = k.seriesStartMs;
        s.recvMs = k.recvMs; s.sendMs = k.sendMs; s.value = float(k.count);
        s.metric = BeatSeries; s.unit = Code; s.declared = k.cls; s.timing = k.timing; s.sourceKind = k.sourceKind;
        s.cls = derive(k.cls, k.sendMs - (k.seriesStartMs + int64_t(last)));
        if (s.cls != k.cls) ++c_.reclassified;
        markSeq(k.seq);
        store(s);
        ++c_.chunks;
        c_.beats += k.count;
        ++c_.perMetric[BeatSeries];
        replyLen = encode(AckFrame{k.seq, Ok, nowMs}, reply, maxFrame);
        return Ok;
    }
    Status onSync(const uint8_t* d, size_t n, uint32_t nowMs, uint8_t* reply, size_t& replyLen) {
        SyncRequest q;
        if (!decode(d, n, q)) return reject(BadLength);
        SyncResponse r;
        r.txn = q.txn; r.t1 = q.t1; r.t2 = nowMs; r.t3 = nowMs;
        if (!hello_) r.status = NoHello;
        else if (syncInit_ && nowMs - lastSync_ < syncMinIntervalMs) r.status = SyncRate;
        else if (q.t1 < minEpochMs || q.t1 > maxEpochMs) r.status = BadTime;
        if (r.status == Ok) { syncInit_ = true; lastSync_ = nowMs; ++c_.syncs; }
        else ++c_.rejected[r.status];
        replyLen = encode(r, reply, maxFrame);
        return Status(r.status);
    }
};

static_assert(sizeof(Stored) <= 64, "observation ring entry must stay small");
static_assert(sizeof(Ingestor) <= 6144, "ingestor static footprint budget (docs/architecture/BLE_INGEST_V1.md)");
}  // namespace bs::ingest
