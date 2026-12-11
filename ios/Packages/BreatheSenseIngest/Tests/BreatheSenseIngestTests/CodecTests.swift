import XCTest
@testable import BreatheSenseIngest

/// The vectors come from tests/ingest.cpp (the C++ core). Every byte the phone produces must equal the C++ encoder's output.
final class CodecTests: XCTestCase {
    static let t0: Int64 = 1_790_000_000_000
    struct Vectors: Decodable { struct Frame: Decodable { let name: String; let hex: String }; let frames: [Frame] }

    func vectors() throws -> [String: String] {
        let root = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
        let data = try Data(contentsOf: root.appendingPathComponent("fixtures/ingest_vectors.json"))
        return Dictionary(uniqueKeysWithValues: try JSONDecoder().decode(Vectors.self, from: data).frames.map { ($0.name, $0.hex) })
    }
    func hex(_ data: Data) -> String { data.map { String(format: "%02x", $0) }.joined() }
    func bytes(_ hex: String) -> Data {
        var out = Data(); var index = hex.startIndex
        while index < hex.endIndex { let next = hex.index(index, offsetBy: 2); out.append(UInt8(hex[index..<next], radix: 16)!); index = next }
        return out
    }
    func sample(_ seq: UInt32, _ metric: Metric, _ value: Float, _ cls: Liveness = .live) -> ObservationFrame {
        let start = Self.t0 + 1000 * Int64(seq)
        return ObservationFrame(seq: seq, metric: metric, liveness: cls, source: 0xA1B2C3D4, sourceKind: .watch, startMs: start,
                                durationMs: 0, value: value, recvMs: start + 800)
    }

    func testCrcCheckValue() { XCTAssertEqual(crc16(Array("123456789".utf8)), 0x29B1) }
    func testHelloMatchesCore() throws {
        XCTAssertEqual(hex(Hello(session: 7, sendMs: Self.t0).encode()), try vectors()["hello"])
    }
    func testObservationsMatchCore() throws {
        let v = try vectors()
        for (name, o) in [("obs_hr", sample(1, .heartRate, 72)), ("obs_sdnn", sample(2, .sdnn, 41.5)),
                          ("obs_spo2", sample(3, .spo2, 97, .intermittent)), ("obs_resp", sample(4, .respiration, 14))] {
            XCTAssertEqual(hex(o.encode(sendMs: o.startMs + 900)), v[name], name)
        }
    }
    func testChunkMatchesCore() throws {
        let c = ChunkFrame(seq: 5, liveness: .historical, source: 0xA1B2C3D4, sourceKind: .watch, seriesStartMs: Self.t0, recvMs: Self.t0 + 4000,
                           index: 0, total: 1, offsets: [0, 850, ChunkFrame.gapFlag | 2600])
        XCTAssertEqual(hex(c.encode(sendMs: Self.t0 + 4100)!), try vectors()["chunk_beats"])
    }
    func testSyncRequestMatchesCore() throws { XCTAssertEqual(hex(syncRequest(txn: 42, t1: Self.t0)), try vectors()["sync_req"]) }
    func testDeviceFramesDecode() throws {
        let v = try vectors()
        XCTAssertEqual(decodeIncoming(bytes(v["ack_ok"]!)), .ack(AckFrame(seq: 1, status: .ok, espMs: 2000)))
        XCTAssertEqual(decodeIncoming(bytes(v["hello_ack"]!)), .helloAck(HelloAck(status: 0, caps: 3, maxFrame: 128, window: 64, capacity: 32, boot: 0xB007, monoMs: 1000)))
        XCTAssertEqual(decodeIncoming(bytes(v["sync_resp"]!)), .syncResponse(SyncResponse(txn: 42, t1: Self.t0, t2: 3000, t3: 3001, status: .ok)))
    }
    func testCorruptAndTruncatedFramesAreIgnored() throws {
        var frame = bytes(try vectors()["ack_ok"]!)
        XCTAssertNil(decodeIncoming(frame.prefix(5)))
        XCTAssertNil(decodeIncoming(Data()))
        frame[3] ^= 0x40
        XCTAssertNil(decodeIncoming(frame))
        XCTAssertNil(decodeIncoming(Data(repeating: 0, count: 200)))
    }
    func testChunkSplitRespectsWireLimit() {
        let offsets = (0..<40).map { UInt32($0 * 800) }
        let chunks = ChunkFrame.split(offsets: offsets, firstSeq: 10, liveness: .historical, source: 1, sourceKind: .watch, seriesStartMs: Self.t0, recvMs: Self.t0)
        XCTAssertEqual(chunks.count, 3)
        XCTAssertEqual(chunks.map(\.seq), [10, 11, 12])
        XCTAssertEqual(chunks.flatMap(\.offsets), offsets)
        for c in chunks { XCTAssertLessThanOrEqual(c.encode(sendMs: Self.t0)!.count, Wire.maxFrame) }
        XCTAssertNil(ChunkFrame(seq: 1, liveness: .live, source: 0, sourceKind: .unknown, seriesStartMs: Self.t0, recvMs: Self.t0, index: 0, total: 1, offsets: []).encode(sendMs: Self.t0))
    }
    func testClockOffset() {
        // Device clock 5000 ms ahead of the phone, 40 ms each way, 2 ms turnaround.
        let exact = clockOffset(t1: 100_000, t2: 105_040, t3: 105_042, t4: 100_082)
        XCTAssertEqual(exact.offsetMs, 5000, accuracy: 0.001)
        XCTAssertEqual(exact.delayMs, 80, accuracy: 0.001)
    }
}
