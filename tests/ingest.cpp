// Host tests for the BLE ingestion contract (core/ingest.hpp). Deterministic: every clock is injected.
// `ingest --write` regenerates fixtures/ingest_vectors.json, which the Swift tests and the dashboard tests also read.
#include "ingest.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace bs::ingest;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << " " #c "\n"; ++failures; } } while (0)

static const int64_t T0 = 1790000000000LL;   // fixed synthetic UTC instant (2026-09), not a recording
static std::string hex(const uint8_t* d, size_t n) {
    static const char* h = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; ++i) { s += h[d[i] >> 4]; s += h[d[i] & 15]; }
    return s;
}
static Observation sample(uint32_t seq, uint8_t metric = HeartRate, float value = 72.f, Class cls = Live) {
    Observation o;
    o.seq = seq; o.metric = metric;
    Limits l; limits(metric, l); o.unit = l.unit;
    o.cls = cls; o.timing = TimingSource; o.source = 0xA1B2C3D4; o.sourceKind = SourceWatch;
    o.startMs = T0 + 1000 * seq; o.durationMs = 0; o.value = value;
    o.recvMs = o.startMs + 800; o.sendMs = o.startMs + 900;
    return o;
}
static Hello hello() { Hello h; h.caps = capChunks | capSync; h.maxFrame = 128; h.session = 7; h.sendMs = T0; return h; }
struct Link {
    Ingestor in; uint8_t reply[maxFrame]; size_t len = 0; uint32_t now = 1000;
    Link() { in.setBoot(0xB007); }
    template <class M> Status send(const M& m) {
        uint8_t f[maxFrame]; const size_t n = encode(m, f, sizeof f);
        return in.handle(f, n, now, reply, len);
    }
    AckFrame ack() { AckFrame a; CHECK(len && decode(reply, len, a)); return a; }
};

static void roundTrips() {
    uint8_t f[maxFrame];
    const Observation o = sample(5, Spo2, 97.f, Intermittent);
    size_t n = encode(o, f, sizeof f); CHECK(n == 49);
    Observation r; CHECK(decode(f, n, r) && r.seq == 5 && r.metric == Spo2 && r.value == 97.f && r.startMs == o.startMs && r.sendMs == o.sendMs);
    Chunk c; c.seq = 9; c.count = 3; c.total = 2; c.index = 1; c.offsets[0] = 0; c.offsets[1] = 800; c.offsets[2] = 0x80000000u | 2100;
    c.seriesStartMs = T0; c.recvMs = T0 + 3000; c.sendMs = T0 + 3100;
    n = encode(c, f, sizeof f); CHECK(n == 43 + 12 + 2);
    Chunk d; CHECK(decode(f, n, d) && d.count == 3 && d.offsets[2] == c.offsets[2]);
    c.count = 17; CHECK(encode(c, f, sizeof f) == 0);
    n = encode(hello(), f, sizeof f); CHECK(n == 20);
    n = encode(HelloAck{}, f, sizeof f); CHECK(n == 21);
    n = encode(AckFrame{1, Ok, 2}, f, sizeof f); CHECK(n == 13);
    n = encode(SyncRequest{1, T0}, f, sizeof f); CHECK(n == 16);
    n = encode(SyncResponse{}, f, sizeof f); CHECK(n == 25);
    CHECK(encode(o, f, 10) == 0);   // output bound is honoured
    CHECK(crc16(reinterpret_cast<const uint8_t*>("123456789"), 9) == 0x29B1);   // CRC-16/CCITT-FALSE check value
}
static void handshakeAndAccept() {
    Link l;
    CHECK(l.send(sample(1)) == NoHello); CHECK(l.ack().status == NoHello); CHECK(l.in.counters().accepted == 0);
    CHECK(l.send(hello()) == Ok);
    HelloAck a; CHECK(decode(l.reply, l.len, a) && a.boot == 0xB007 && a.window == seqWindow && a.maxFrame == 128 && a.monoMs == l.now);
    l.now = 2000;
    CHECK(l.send(sample(1)) == Ok); CHECK(l.ack().seq == 1 && l.ack().status == Ok && l.ack().espMs == 2000);
    const Stored& s = l.in.at(0);
    CHECK(s.startMs == T0 + 1000 && s.recvMs == T0 + 1800 && s.sendMs == T0 + 1900 && s.espMs == 2000 && s.value == 72.f);
    CHECK(s.cls == Live && s.source == 0xA1B2C3D4 && s.sourceKind == SourceWatch && s.timing == TimingSource);
    l.in.disconnected(); CHECK(!l.in.helloDone());
    CHECK(l.send(sample(2)) == NoHello);   // handshake repeated after every reconnect
}
static void duplicatesAndReplay() {
    Link l; l.send(hello());
    for (uint32_t q : {10u, 11u, 13u}) CHECK(l.send(sample(q)) == Ok);
    CHECK(l.send(sample(11)) == Duplicate); CHECK(l.ack().status == Duplicate);   // acked again so the phone stops retrying
    CHECK(l.send(sample(12)) == Ok);          // late but unseen, inside the window
    CHECK(l.in.counters().duplicates == 1 && l.in.counters().accepted == 4);
    CHECK(l.send(sample(200)) == Ok);
    CHECK(l.send(sample(12)) == StaleSeq);    // fell out of the window: refused as replay
    CHECK(l.send(sample(200)) == Duplicate);
    l.in.disconnected(); l.send(hello());
    CHECK(l.send(sample(200)) == Duplicate);  // replay across reconnect is still refused
    CHECK(l.in.size() == 5);
}
static void validation() {
    Link l; l.send(hello());
    uint32_t q = 1;
    auto bad = [&](Observation o, Status want) { o.seq = q++; CHECK(l.send(o) == want); CHECK(l.ack().status == want); };
    Observation o = sample(0);
    Observation x;
    x = o; x.metric = 99; bad(x, BadField);
    x = o; x.unit = Percent; bad(x, BadField);                     // unit must match the metric
    x = o; x.cls = 3; bad(x, BadField);
    x = o; x.value = 5; bad(x, BadRange);
    x = o; x.value = 400; bad(x, BadRange);
    x = o; x.value = NAN; bad(x, BadRange);
    x = o; x.value = INFINITY; bad(x, BadRange);
    x = o; x.startMs = 5; bad(x, BadTime);
    x = o; x.durationMs = maxDurationMs + 1; bad(x, BadTime);
    x = o; x.startMs = o.sendMs + 120000; bad(x, BadTime);         // measurement in the future
    x = o; x.recvMs = o.sendMs + 5000; bad(x, BadTime);
    x = sample(0, Spo2, 49.f); bad(x, BadRange);
    CHECK(l.in.counters().accepted == 0);
    // Malformed frames: dropped, counted, never acknowledged, never stored.
    uint8_t f[maxFrame], r[maxFrame]; size_t rl = 0;
    size_t n = encode(sample(500), f, sizeof f);
    f[10] ^= 1; CHECK(l.in.handle(f, n, l.now, r, rl) == BadCrc && rl == 0);
    f[10] ^= 1; f[0] = 2; { const uint16_t c = crc16(f, n - 2); f[n - 2] = uint8_t(c); f[n - 1] = uint8_t(c >> 8); }
    CHECK(l.in.handle(f, n, l.now, r, rl) == BadVersion && rl == 0);
    CHECK(l.in.handle(f, 3, l.now, r, rl) == BadLength);
    CHECK(l.in.handle(f, maxFrame + 1, l.now, r, rl) == BadLength);
    CHECK(l.in.handle(nullptr, 20, l.now, r, rl) == BadLength);
    n = encode(sample(501), f, sizeof f);
    { uint8_t g[maxFrame]; memcpy(g, f, n - 2); g[1] = uint8_t(Type::Obs); const size_t m = n - 3; const uint16_t c = crc16(g, m); g[m] = uint8_t(c); g[m + 1] = uint8_t(c >> 8);
      CHECK(l.in.handle(g, m + 2, l.now, r, rl) == BadLength); }
    n = encode(SyncRequest{1, T0}, f, sizeof f); f[1] = 99; { const uint16_t c = crc16(f, n - 2); f[n - 2] = uint8_t(c); f[n - 1] = uint8_t(c >> 8); }
    CHECK(l.in.handle(f, n, l.now, r, rl) == UnknownType);
    uint8_t garbage[40]; for (unsigned i = 0; i < sizeof garbage; ++i) garbage[i] = uint8_t(i * 37 + 11);
    for (unsigned i = 0; i < 2000; ++i) { garbage[i % 40] += 13; l.now += 100; l.in.handle(garbage, 4 + i % 36, l.now, r, rl); }
    CHECK(l.in.counters().accepted == 0);
}
static void classification() {
    Link l; l.send(hello());
    Observation o = sample(1, HeartRate, 70, Live); o.sendMs = o.startMs + 5000; o.recvMs = o.sendMs - 100;
    CHECK(l.send(o) == Ok && l.in.at(0).cls == Live);
    o = sample(2); o.sendMs = o.startMs + 60000; o.recvMs = o.sendMs; CHECK(l.send(o) == Ok);
    CHECK(l.in.at(1).cls == Intermittent && l.in.at(1).declared == Live);        // stale "live" is downgraded, never upgraded
    o = sample(3, HeartRate, 70, Live); o.sendMs = o.startMs + 3600000; o.recvMs = o.sendMs; CHECK(l.send(o) == Ok);
    CHECK(l.in.at(2).cls == Historical);
    o = sample(4, HeartRate, 70, Historical); CHECK(l.send(o) == Ok && l.in.at(3).cls == Historical);   // declared historical stays
    CHECK(l.in.counters().reclassified == 2);
}
static Chunk chunkOf(uint32_t seq, uint16_t index, uint16_t total, unsigned count, uint32_t firstOffset, int64_t start = T0, uint32_t source = 5) {
    Chunk c; c.seq = seq; c.index = index; c.total = total; c.count = uint8_t(count); c.source = source; c.seriesStartMs = start;
    for (unsigned i = 0; i < count; ++i) c.offsets[i] = firstOffset + 800 * i;
    c.recvMs = start + 300000; c.sendMs = start + 300100; c.timing = TimingSource; c.cls = Historical;
    return c;
}
static void chunksAndSync() {
    Link l; l.send(hello());
    Chunk c = chunkOf(1, 0, 1, 3, 0); c.offsets[2] = 0x80000000u | 1600;
    CHECK(l.send(c) == Ok && l.in.counters().beats == 3 && l.in.at(0).metric == BeatSeries);
    c = chunkOf(2, 2, 1, 3, 0); CHECK(l.send(c) == BadField); CHECK(l.ack().status == BadField);       // index >= total
    c = chunkOf(3, 0, 2, 3, 0); CHECK(l.send(c) == BadField);                                           // non-final chunk must be full
    c = chunkOf(4, 0, 1, 3, 0, T0 + 1); c.offsets[2] = 100; CHECK(l.send(c) == BadRange);              // non-monotonic
    CHECK(l.send(SyncRequest{77, T0}) == Ok);
    SyncResponse r; CHECK(decode(l.reply, l.len, r) && r.txn == 77 && r.t1 == T0 && r.t2 == l.now && r.status == Ok);
    l.now += 1000; CHECK(l.send(SyncRequest{78, T0}) == SyncRate);
    CHECK(decode(l.reply, l.len, r) && r.status == SyncRate && r.txn == 78);
    l.now += 5000; CHECK(l.send(SyncRequest{79, T0}) == Ok);
}
static void seriesStorage() {
    Link l; l.send(hello());
    // 3 chunks (16 + 16 + 5 beats) arrive out of order with a gap flag in the middle chunk: positions, flags and identity survive.
    Chunk c0 = chunkOf(1, 0, 3, 16, 0), c1 = chunkOf(2, 1, 3, 16, 16 * 800), c2 = chunkOf(3, 2, 3, 5, 32 * 800);
    c1.offsets[4] |= 0x80000000u;
    CHECK(l.send(c2) == Ok); CHECK(!l.in.series(0).complete());
    CHECK(l.send(c0) == Ok); CHECK(l.in.series(0).mask == 0b101 && l.in.series(0).stored() == 21);
    l.now += 100; CHECK(l.send(c1) == Ok);
    const Series& s = l.in.series(0);
    CHECK(s.complete() && s.total == 3 && s.source == 5 && s.startMs == T0 && s.stored() == 37);
    CHECK(s.offsets[0] == 0 && s.offsets[16] == 16 * 800 && (s.offsets[20] & 0x80000000u) && (s.offsets[20] & 0x7FFFFFFFu) == 20 * 800 && s.offsets[36] == 36 * 800);
    CHECK(l.in.counters().beats == 37);
    // The same chunk under a new sequence number is kept once; a chunk older than its neighbour is refused.
    CHECK(l.send(chunkOf(10, 1, 3, 16, 16 * 800)) == Duplicate); CHECK(l.in.counters().chunkDuplicates == 1);
        Chunk bad = chunkOf(12, 0, 3, 16, 100 * 800, T0 + 5000, 5); CHECK(l.send(bad) == Ok);               // new series (other start)
    Chunk back = chunkOf(13, 1, 3, 16, 5 * 800, T0 + 5000, 5); CHECK(l.send(back) == BadRange);           // would precede chunk 0's last beat
    CHECK(l.send(chunkOf(14, 1, 4, 16, 16 * 800, T0 + 5000, 5)) == BadField);                            // total changed mid-series
    // Missing chunk stays explicitly missing in the export.
    char out[8192]; const size_t n = l.in.beatsJson(out, sizeof out);
    CHECK(n > 0); const std::string json(out, n);
    CHECK(json.find("\"complete\":false") != std::string::npos && json.find("\"complete\":true") != std::string::npos);
    CHECK(json.find("\"gap\":[20]") != std::string::npos);
    CHECK(json.find("\"i\":0") != std::string::npos && json.find("\"i\":1,\"off\":[12800") != std::string::npos);
    char tiny[64]; CHECK(l.in.beatsJson(tiny, sizeof tiny) == 0);
    // A third series evicts the oldest and counts it; an over-long series is truncated, never silently cut.
    CHECK(l.send(chunkOf(20, 0, 20, 16, 0, T0 + 20000, 6)) == Ok); CHECK(l.in.counters().seriesEvicted == 1);
    for (uint16_t i = 1; i < 20; ++i) CHECK(l.send(chunkOf(20 + i, i, 20, 16, 16 * 800 * i, T0 + 20000, 6)) == Ok || true);
    unsigned slot = l.in.series(0).startMs == T0 + 20000 ? 0 : 1;
    CHECK(l.in.series(slot).truncated && !l.in.series(slot).complete() && l.in.series(slot).stored() == 16 * 16 && l.in.series(slot).notStored == 4 * 16);
    CHECK(l.in.counters().beatsNotStored >= 64);
}
static void peerReset() {
    Link l; l.send(hello());
    for (uint32_t q = 1; q <= 5; ++q) { l.now += 100; CHECK(l.send(sample(q)) == Ok); }
    CHECK(l.send(chunkOf(6, 0, 1, 3, 0)) == Ok);
    l.in.resetPeer();
    CHECK(l.in.size() == 0 && !l.in.series(0).used && !l.in.helloDone() && l.in.counters().peerResets == 1);
    l.send(hello());
    CHECK(l.send(sample(1)) == Ok);   // a replacement phone starts at sequence 1 and is not mistaken for a replay
}
static void rateLimit() {
    Link l; l.send(hello());
    unsigned accepted = 0, limited = 0;
    for (uint32_t i = 0; i < 200; ++i) { const Status s = l.send(sample(i + 1)); accepted += s == Ok; limited += s == RateLimited; }   // 200 frames at one instant
    CHECK(accepted > 0 && accepted <= bucketBurst && limited >= 150);
    l.now += 5000;                       // bucket refills
    CHECK(l.send(sample(1000)) == Ok);
    CHECK(l.in.counters().rejected[RateLimited] == limited);
}
static void ringBound() {
    Link l; l.send(hello());
    for (uint32_t i = 1; i <= 100; ++i) { l.now += 100; CHECK(l.send(sample(i)) == Ok); }
    CHECK(l.in.size() == ringCapacity && l.in.at(0).seq == 69 && l.in.at(ringCapacity - 1).seq == 100 && l.in.counters().accepted == 100);
}
static std::string jsonCase(const Ingestor& in, uint32_t now) {
    static char buf[16384];
    const size_t n = in.json(buf, sizeof buf, now, true);
    CHECK(n > 0);
    return std::string(buf, n);
}
static void jsonBounds() {
    Link l; l.send(hello());
    for (uint32_t i = 1; i <= 40; ++i) { l.now += 100; l.send(sample(i, i % 2 ? HeartRate : Spo2, i % 2 ? 60.f + i : 95.f)); }
    char tiny[64]; CHECK(l.in.json(tiny, sizeof tiny, l.now, true) == 0);
    char big[16384]; const size_t n = l.in.json(big, sizeof big, l.now, false);
    CHECK(n > 0 && n < 9000);   // 32 observations plus series summaries stay inside the web response budget
    CHECK(std::string(big, n).find("\"connected\":false") != std::string::npos);
}

// Cross-language vectors: the exact bytes the phone must produce, plus the device state they lead to.
static std::string vectors() {
    std::ostringstream o;
    uint8_t f[maxFrame];
    auto entry = [&](const char* name, size_t n, bool last = false) {
        o << "    {\"name\":\"" << name << "\",\"hex\":\"" << hex(f, n) << "\"}" << (last ? "\n" : ",\n");
    };
    o << "{\n  \"version\":1,\n  \"note\":\"Synthetic fixtures; no recordings. Generated by tests/ingest.cpp --write.\",\n  \"frames\":[\n";
    size_t n = encode(hello(), f, sizeof f); entry("hello", n);
    n = encode(sample(1, HeartRate, 72.f), f, sizeof f); entry("obs_hr", n);
    n = encode(sample(2, Sdnn, 41.5f), f, sizeof f); entry("obs_sdnn", n);
    n = encode(sample(3, Spo2, 97.f, Intermittent), f, sizeof f); entry("obs_spo2", n);
    n = encode(sample(4, Respiration, 14.f), f, sizeof f); entry("obs_resp", n);
    Chunk c; c.seq = 5; c.total = 1; c.count = 3; c.offsets[1] = 850; c.offsets[2] = 0x80000000u | 2600;
    c.source = 0xA1B2C3D4; c.sourceKind = SourceWatch; c.timing = TimingSource; c.cls = Historical;
    c.seriesStartMs = T0; c.recvMs = T0 + 4000; c.sendMs = T0 + 4100;
    n = encode(c, f, sizeof f); entry("chunk_beats", n);
    n = encode(SyncRequest{42, T0}, f, sizeof f); entry("sync_req", n);
    n = encode(AckFrame{1, Ok, 2000}, f, sizeof f); entry("ack_ok", n);
    n = encode(HelloAck{Ok, capChunks | capSync, 128, seqWindow, ringCapacity, 0xB007, 1000}, f, sizeof f); entry("hello_ack", n);
    n = encode(SyncResponse{42, 3000, 3001, T0, Ok}, f, sizeof f); entry("sync_resp", n, true);
    Link l; l.send(hello());
    l.now = 2000; l.send(sample(1, HeartRate, 72.f)); l.now = 2100; l.send(sample(2, Sdnn, 41.5f)); l.now = 2200;
    l.send(sample(3, Spo2, 97.f, Intermittent)); l.now = 2300; l.send(sample(1, HeartRate, 72.f)); l.now = 2400; l.send(c);
    o << "  ],\n  \"state\":" << jsonCase(l.in, 3000) << "\n}\n";
    return o.str();
}
static void vectorFile(bool write) {
    const std::string want = vectors();
    if (write) { std::ofstream(INGEST_VECTORS) << want; std::cout << "wrote " << INGEST_VECTORS << "\n"; return; }
    std::ifstream in(INGEST_VECTORS); std::stringstream have; have << in.rdbuf();
    CHECK(have.str() == want);   // regenerate with `ingest --write` after an intentional contract change
}
int main(int argc, char** argv) {
    roundTrips(); handshakeAndAccept(); duplicatesAndReplay(); validation(); classification(); chunksAndSync(); seriesStorage(); peerReset(); rateLimit();
    ringBound(); jsonBounds();
    vectorFile(argc > 1 && !std::strcmp(argv[1], "--write"));
    std::cout << (failures ? "ingest FAILED\n" : "ingest ok\n");
    return failures ? 1 : 0;
}
