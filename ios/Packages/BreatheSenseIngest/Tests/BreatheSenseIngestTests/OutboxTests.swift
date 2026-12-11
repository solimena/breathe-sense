import XCTest
@testable import BreatheSenseIngest

final class OutboxTests: XCTestCase {
    let t0 = Date(timeIntervalSince1970: 1_790_000_000)
    func item(_ seq: UInt32) -> OutboxItem {
        .observation(ObservationFrame(seq: seq, metric: .heartRate, liveness: .live, source: 1, sourceKind: .watch, startMs: 1_790_000_000_000, durationMs: 0, value: 70, recvMs: 1_790_000_000_500))
    }
    func make(capacity: Int = 10, ttl: TimeInterval = 3600, url: URL? = nil) -> Outbox { Outbox(url: url, capacity: capacity, ttl: ttl, clock: { self.t0 }) }
    func tempURL() -> URL { FileManager.default.temporaryDirectory.appendingPathComponent("outbox-\(UUID().uuidString).json") }

    func testAckRemovesAndRetriesBackOff() {
        let box = make()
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
    /// Regression: four frames in flight whose acknowledgements are all lost must be retried, not stuck forever.
    func testFourLostAcknowledgementsAreRetransmittedAndRecover() {
        let box = make(capacity: 20)
        for i in 1...6 { box.enqueue(item(UInt32(i))) }
        for _ in 0..<4 { let n = box.next(now: t0)!; box.markSent(n.seq, now: t0) }
        XCTAssertNil(box.next(now: t0), "window full while the four frames are still within their retry time")
        XCTAssertNil(box.next(now: t0.addingTimeInterval(2.9)))
        var now = t0.addingTimeInterval(3)
        var resent: [UInt32] = []
        while let n = box.next(now: now), resent.count < 4 { resent.append(n.seq); box.markSent(n.seq, now: now) }
        XCTAssertEqual(resent, [1, 2, 3, 4], "expired in-flight frames retry oldest first, before the queued frames behind them")
        XCTAssertEqual(box.stats.retransmitted, 4)
        // Acknowledgements are still missing: the delay doubles, then caps at 60 s, and delivery never stops.
        now = t0.addingTimeInterval(3 + 5.9); XCTAssertNil(box.next(now: now))
        now = t0.addingTimeInterval(3 + 6); XCTAssertEqual(box.next(now: now)?.seq, 1)
        now = t0.addingTimeInterval(100_000)
        XCTAssertEqual(box.next(now: now)?.seq, 1, "after any number of losses a retry is still offered")
        // Recovery: acknowledgements arrive for the retransmissions, the window opens for the frames queued behind.
        for seq in 1...4 as ClosedRange<UInt32> { box.handle(AckFrame(seq: seq, status: seq == 2 ? .duplicate : .ok, espMs: 1)) }
        XCTAssertEqual(box.pendingSeqs, [5, 6])
        XCTAssertEqual(box.next(now: now)?.seq, 5)
        XCTAssertEqual(box.stats.accepted, 3); XCTAssertEqual(box.stats.duplicates, 1)
    }
    func testWindowStillLimitsNewFramesWhileTheyAreWaiting() {
        let box = make(capacity: 20)
        for i in 1...6 { box.enqueue(item(UInt32(i))) }
        for _ in 0..<4 { let n = box.next(now: t0)!; box.markSent(n.seq, now: t0) }
        XCTAssertNil(box.next(now: t0), "at most four frames are waiting for an acknowledgement")
        box.handle(AckFrame(seq: 1, status: .ok, espMs: 1))
        XCTAssertEqual(box.next(now: t0)?.seq, 5, "one acknowledgement opens one slot")
    }
    func testNoHelloAndRateLimitKeepTheItemQueued() {
        let box = make()
        box.enqueue(item(1))
        box.handle(AckFrame(seq: 1, status: .noHello, espMs: 0)); box.handle(AckFrame(seq: 1, status: .rateLimited, espMs: 0))
        XCTAssertEqual(box.count, 1)
        box.handle(AckFrame(seq: 1, status: .badRange, espMs: 0))
        XCTAssertEqual(box.count, 0)
        XCTAssertEqual(box.stats.rejected, 1)
        XCTAssertEqual(box.stats.rejectedByStatus["badRange"], 1)
    }
    func testDisconnectMakesEverythingEligibleAgain() {
        let box = make()
        box.enqueue(item(1)); box.markSent(1, now: t0)
        XCTAssertNil(box.next(now: t0))
        box.connectionLost()
        XCTAssertEqual(box.next(now: t0)?.seq, 1)
    }
    func testBoundedQueueCountsOverflow() {
        let box = make(capacity: 3)
        for i in 1...5 { box.enqueue(item(UInt32(i))) }
        XCTAssertEqual(box.pendingSeqs, [3, 4, 5]); XCTAssertEqual(box.stats.overflowDropped, 2)
    }
    // MARK: consent and privacy
    func testBindingADifferentDeviceDiscardsPendingObservations() {
        let box = make()
        XCTAssertTrue(box.bind(peer: "device-A"))
        box.enqueue(item(1)); box.enqueue(item(2))
        XCTAssertFalse(box.bind(peer: "device-A"), "rebinding the same device keeps the queue")
        XCTAssertEqual(box.count, 2)
        XCTAssertTrue(box.bind(peer: "device-B"))
        XCTAssertEqual(box.count, 0, "nothing collected for device A may reach device B")
        XCTAssertEqual(box.stats.purged, 2)
        XCTAssertNil(box.next(now: t0))
    }
    func testPurgeWithdrawsEverythingIncludingInFlight() {
        let box = make()
        box.enqueue(item(1)); box.markSent(1, now: t0)
        box.purge()
        XCTAssertEqual(box.count, 0); XCTAssertEqual(box.inFlightCount, 0); XCTAssertEqual(box.stats.purged, 1)
    }
    func testRetentionLimitExpiresOldObservations() {
        let box = make(ttl: 600)
        box.enqueue(item(1))
        box.expire(now: t0.addingTimeInterval(599)); XCTAssertEqual(box.count, 1)
        box.expire(now: t0.addingTimeInterval(601)); XCTAssertEqual(box.count, 0); XCTAssertEqual(box.stats.expired, 1)
    }
    // MARK: persistence
    func testPersistenceKeepsQueueBindingAndNeverReusesSequenceNumbers() throws {
        let url = tempURL(); defer { try? FileManager.default.removeItem(at: url) }
        var next: UInt32 = 0
        do {
            let box = make(url: url)
            box.bind(peer: "device-A")
            let first = box.reserve(3)
            next = first + 3
            box.enqueue(item(first)); box.enqueue(item(first + 1))
        }
        let reopened = make(url: url)
        XCTAssertEqual(reopened.pendingSeqs.count, 2)
        XCTAssertEqual(reopened.peer, "device-A")
        XCTAssertEqual(reopened.reserve(), next)
        XCTAssertEqual(reopened.inFlightCount, 0)
        XCTAssertEqual(reopened.stats.loadErrors, 0)
    }
    func testFileIsExcludedFromBackup() throws {
        let url = tempURL(); defer { try? FileManager.default.removeItem(at: url) }
        let box = make(url: url); box.enqueue(item(1))
        let values = try url.resourceValues(forKeys: [.isExcludedFromBackupKey])
        XCTAssertEqual(values.isExcludedFromBackup, true)
        XCTAssertNil(box.lastPersistError)
    }
    func testWriteFailureIsCountedAndReported() {
        let url = FileManager.default.temporaryDirectory.appendingPathComponent("missing-\(UUID().uuidString)/outbox.json")
        let box = make(url: url)
        box.enqueue(item(1))
        XCTAssertGreaterThan(box.stats.persistFailures, 0)
        XCTAssertNotNil(box.lastPersistError)
        XCTAssertEqual(box.count, 1, "the in-memory queue keeps working so nothing is silently dropped")
    }
    func testCorruptFileIsQuarantinedAndSequenceNumbersStayAboveThePast() throws {
        let url = tempURL()
        defer { try? FileManager.default.removeItem(at: url); try? FileManager.default.removeItem(at: url.appendingPathExtension("corrupt")) }
        try Data("not json".utf8).write(to: url)
        let box = make(url: url)
        XCTAssertEqual(box.stats.loadErrors, 1)
        XCTAssertTrue(FileManager.default.fileExists(atPath: url.appendingPathExtension("corrupt").path))
        XCTAssertEqual(box.count, 0)
        XCTAssertGreaterThanOrEqual(box.reserve(), Outbox.timeBase(t0), "a restarted phone never reuses sequence numbers the device has seen")
        XCTAssertGreaterThan(Outbox.timeBase(t0.addingTimeInterval(1)), Outbox.timeBase(t0))
    }
    func testFrameIsRebuiltWithCurrentSendTime() throws {
        let frame = item(7).frame(sendMs: 1_790_000_000_900)!
        let later = item(7).frame(sendMs: 1_790_000_060_000)!
        XCTAssertNotEqual(frame, later, "a retransmission reports its true, larger age")
        XCTAssertEqual(frame.count, 49)
    }
}

/// Consent is two independent switches; this pure policy decides every transmission so it can be tested without a phone.
final class ConsentPolicyTests: XCTestCase {
    func testTransmissionNeedsExplicitConsentSeparateFromCollection() {
        var p = ConsentPolicy()
        XCTAssertFalse(p.mayCollect); XCTAssertFalse(p.maySend(deviceReady: true))
        p.setCollecting(true)
        XCTAssertTrue(p.mayCollect); XCTAssertFalse(p.maySend(deviceReady: true), "collecting alone never transmits")
        p.setTransmitting(true)
        XCTAssertTrue(p.maySend(deviceReady: true)); XCTAssertFalse(p.maySend(deviceReady: false))
    }
    func testStoppingCollectionStopsTransmissionAndDiscardsUnlessDrainIsAuthorized() {
        var p = ConsentPolicy(); p.setCollecting(true); p.setTransmitting(true)
        XCTAssertEqual(p.stopCollecting(pending: 5, drain: false), .discardPending)
        XCTAssertFalse(p.mayCollect); XCTAssertFalse(p.maySend(deviceReady: true))
        p.setCollecting(true); p.setTransmitting(true)
        XCTAssertEqual(p.stopCollecting(pending: 5, drain: true), .keepForDrain)
        XCTAssertTrue(p.maySend(deviceReady: true), "explicitly authorized: queued items may still be delivered")
        XCTAssertFalse(p.mayCollect)
        p.drained(pending: 0)
        XCTAssertFalse(p.maySend(deviceReady: true), "the authorization ends with the last queued item")
        p.setCollecting(true); p.setTransmitting(true)
        XCTAssertEqual(p.stopCollecting(pending: 0, drain: true), .nothingPending)
    }
    func testChangingTheDeviceRevokesTransmissionConsent() {
        var p = ConsentPolicy(); p.setCollecting(true); p.setTransmitting(true)
        p.deviceChanged()
        XCTAssertTrue(p.mayCollect, "collection is a separate decision")
        XCTAssertFalse(p.maySend(deviceReady: true), "a newly enrolled device must be authorized again")
    }
    func testPersistedFlagsRoundTrip() throws {
        var p = ConsentPolicy(); p.setCollecting(true); p.setTransmitting(true)
        let q = try JSONDecoder().decode(ConsentPolicy.self, from: JSONEncoder().encode(p))
        XCTAssertEqual(p, q)
    }
}
