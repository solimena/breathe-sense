import XCTest
@testable import BreatheSenseIngest

final class OutboxTests: XCTestCase {
    let t0 = Date(timeIntervalSince1970: 1_790_000_000)
    func item(_ seq: UInt32) -> OutboxItem {
        .observation(ObservationFrame(seq: seq, metric: .heartRate, liveness: .live, source: 1, sourceKind: .watch, startMs: 1_790_000_000_000, durationMs: 0, value: 70, recvMs: 1_790_000_000_500))
    }
    func testAckRemovesAndRetriesBackOff() {
        let box = Outbox(capacity: 10)
        box.enqueue(item(1)); box.enqueue(item(2))
        XCTAssertEqual(box.next(now: t0)?.seq, 1)
        box.markSent(1, now: t0)
        XCTAssertEqual(box.next(now: t0)?.seq, 2, "an unacknowledged item is not sent again immediately")
        box.markSent(2, now: t0)
        XCTAssertNil(box.next(now: t0.addingTimeInterval(1)))
        XCTAssertEqual(box.next(now: t0.addingTimeInterval(3))?.seq, 1, "first retry after 3 s")
        box.markSent(1, now: t0.addingTimeInterval(3))
        XCTAssertEqual(box.next(now: t0.addingTimeInterval(4))?.seq, 2)
        box.handle(AckFrame(seq: 1, status: .ok, espMs: 1))
        box.handle(AckFrame(seq: 2, status: .duplicate, espMs: 1))
        XCTAssertEqual(box.count, 0)
        XCTAssertEqual(box.stats.accepted, 1); XCTAssertEqual(box.stats.duplicates, 1); XCTAssertEqual(box.stats.retransmitted, 1)
    }
    func testNoHelloAndRateLimitKeepTheItemQueued() {
        let box = Outbox(capacity: 10)
        box.enqueue(item(1))
        box.handle(AckFrame(seq: 1, status: .noHello, espMs: 0)); box.handle(AckFrame(seq: 1, status: .rateLimited, espMs: 0))
        XCTAssertEqual(box.count, 1)
        box.handle(AckFrame(seq: 1, status: .badRange, espMs: 0))
        XCTAssertEqual(box.count, 0)
        XCTAssertEqual(box.stats.rejected, 1)
        XCTAssertEqual(box.stats.rejectedByStatus["badRange"], 1)
    }
    func testDisconnectMakesEverythingEligibleAgain() {
        let box = Outbox(capacity: 10)
        box.enqueue(item(1)); box.markSent(1, now: t0)
        XCTAssertNil(box.next(now: t0))
        box.connectionLost()
        XCTAssertEqual(box.next(now: t0)?.seq, 1)
    }
    func testInFlightWindow() {
        let box = Outbox(capacity: 20)
        for i in 1...6 { box.enqueue(item(UInt32(i))) }
        for _ in 0..<4 { let n = box.next(now: t0)!; box.markSent(n.seq, now: t0) }
        XCTAssertNil(box.next(now: t0), "at most four frames are in flight")
    }
    func testBoundedQueueCountsOverflow() {
        let box = Outbox(capacity: 3)
        for i in 1...5 { box.enqueue(item(UInt32(i))) }
        XCTAssertEqual(box.pendingSeqs, [3, 4, 5]); XCTAssertEqual(box.stats.overflowDropped, 2)
    }
    func testPersistenceKeepsQueueAndNeverReusesSequenceNumbers() throws {
        let url = FileManager.default.temporaryDirectory.appendingPathComponent("outbox-\(UUID().uuidString).json")
        defer { try? FileManager.default.removeItem(at: url) }
        do {
            let box = Outbox(url: url, capacity: 10)
            let first = box.reserve(3)
            XCTAssertEqual(first, 1)
            box.enqueue(item(1)); box.enqueue(item(2))
        }
        let reopened = Outbox(url: url, capacity: 10)
        XCTAssertEqual(reopened.pendingSeqs, [1, 2])
        XCTAssertEqual(reopened.reserve(), 4)
        XCTAssertEqual(reopened.inFlightCount, 0)
    }
    func testFrameIsRebuiltWithCurrentSendTime() throws {
        let frame = item(7).frame(sendMs: 1_790_000_000_900)!
        let later = item(7).frame(sendMs: 1_790_000_060_000)!
        XCTAssertNotEqual(frame, later, "a retransmission reports its true, larger age")
        XCTAssertEqual(frame.count, 49)
    }
}
