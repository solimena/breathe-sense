import Foundation
import SwiftUI
import BreatheSenseIngest

struct MetricRow: Identifiable {
    let id: Metric
    var received = 0
    var lastMeasured: Date?
    var lastValue: String?
}
struct RecentRow: Identifiable { let id = UUID(); let text: String }

/// Glue between HealthKit, the persistent outbox and the BLE link. Everything runs on the main queue.
///
/// Consent model (two independent switches, see ConsentPolicy):
///  - Collect from Health: HealthKit observers run and observations are queued locally for the enrolled device only.
///  - Send to BreatheSense: queued observations may be written to the enrolled device.
/// Stopping collection stops sending and discards what is queued unless the owner explicitly authorizes delivering it.
/// Forgetting or replacing the device discards the queue and revokes sending consent; it must be granted again.
final class AppModel: ObservableObject {
    static let shared = AppModel()   // created at launch, also for background launches without a visible scene

    @Published var healthStatus = "Not requested"
    @Published var backgroundStatus = "Not requested"
    @Published var bleStatus = "Starting"
    @Published private(set) var policy = ConsentPolicy()
    @Published var discovered: [Discovered] = []
    @Published var enrolledName: String?
    @Published var rows = Metric.allCases.map { MetricRow(id: $0) }
    @Published var recent: [RecentRow] = []
    @Published var queued = 0
    @Published var stats = OutboxStats()
    @Published var lastError: String?
    @Published var storageError: String?
    @Published var syncText = "—"
    /// Set while the owner must choose what happens to the queue when collection is stopped.
    @Published var stopPrompt: Int?

    let backlogSeconds: TimeInterval = 600     // collection starts with the last 10 minutes only: no bulk history
    private let defaults = UserDefaults.standard
    private let outbox: Outbox
    private let health = HealthCollector()
    private let ble = BleBridge()
    private var timer: Timer?
    private var lastSync = Date.distantPast
    private var syncTxn: UInt32 = 0, syncT1: Int64 = 0

    var collecting: Bool { policy.mayCollect }
    var transmitting: Bool { policy.transmitting }
    var enrolled: Bool { ble.enrolledID != nil }

    init() {
        let directory = (try? FileManager.default.url(for: .applicationSupportDirectory, in: .userDomainMask, appropriateFor: nil, create: true)) ?? FileManager.default.temporaryDirectory
        outbox = Outbox(url: directory.appendingPathComponent("outbox-v2.json"))
        if let data = defaults.data(forKey: "consent.v1"), let saved = try? JSONDecoder().decode(ConsentPolicy.self, from: data) { policy = saved }
        // A queue that belongs to another (or no) device is never delivered to the enrolled one.
        if outbox.bind(peer: ble.enrolledID?.uuidString) { policy.deviceChanged() }
        health.deliver = { [weak self] in self?.accept($0) }
        health.onIssue = { [weak self] in self?.lastError = $0 }
        health.onBackground = { [weak self] in self?.backgroundStatus = $0 }
        health.onRevoked = { [weak self] in self?.healthRevoked($0) }
        ble.onStatus = { [weak self] in self?.refresh() }
        ble.onDiscovered = { [weak self] in self?.discovered = $0 }
        ble.onIncoming = { [weak self] in self?.incoming($0) }
        ble.onReady = { [weak self] _ in self?.sync() }
        ble.onLost = { [weak self] in self?.outbox.connectionLost(); self?.refresh() }
        timer = Timer.scheduledTimer(withTimeInterval: 1, repeats: true) { [weak self] _ in self?.tick() }
        if policy.mayCollect { health.start(backlog: backlogSeconds); healthStatus = "Collecting" }
        refresh()
    }

    // MARK: Consent
    private func save() {
        if let data = try? JSONEncoder().encode(policy) { defaults.set(data, forKey: "consent.v1") }
    }
    func authorize() {
        Task { @MainActor in
            do { try await health.requestAuthorization(); healthStatus = "Authorization requested. iOS never reveals denied types; types without samples stay at 'no data'." }
            catch { healthStatus = "Authorization failed: \(error.localizedDescription)" }
        }
    }
    func setCollecting(_ on: Bool) {
        if on {
            policy.setCollecting(true); save()
            health.start(backlog: backlogSeconds); healthStatus = "Collecting"
        } else if outbox.count > 0 && policy.transmitting {
            stopPrompt = outbox.count          // the owner decides: discard, or deliver once more
        } else {
            stopCollecting(drain: false)
        }
        refresh()
    }
    /// Withdraws collection consent. Without `drain` every queued observation is discarded and no further frame is written.
    func stopCollecting(drain: Bool) {
        stopPrompt = nil
        health.stop()
        backgroundStatus = "Background delivery removed"
        let outcome = policy.stopCollecting(pending: outbox.count, drain: drain)
        if outcome == .discardPending { outbox.purge(); ble.clearPending() }
        healthStatus = outcome == .keepForDrain ? "Stopped. Queued observations will be delivered once, then sending stops." : "Stopped"
        save(); refresh()
    }
    func setTransmitting(_ on: Bool) {
        guard !on || (policy.mayCollect && enrolled) else { return }
        policy.setTransmitting(on)
        if !on { ble.clearPending() }
        save(); refresh()
    }
    private func healthRevoked(_ message: String) {
        healthStatus = message
        policy.stopCollecting(pending: outbox.count, drain: false)
        outbox.purge(); ble.clearPending()
        save(); refresh()
    }

    // MARK: BLE device
    func scan() { ble.startScan() }
    func enroll(_ device: Discovered) {
        // A different device starts with an empty queue and without sending consent.
        outbox.bind(peer: device.id.uuidString)
        policy.deviceChanged(); save()
        ble.clearPending()
        ble.enroll(device.id)
    }
    func forgetDevice() {
        ble.forget(); ble.clearPending()
        outbox.bind(peer: nil)
        policy.deviceChanged(); save()
        enrolledName = nil; refresh()
    }

    // MARK: HealthKit -> outbox
    private func ms(_ date: Date) -> Int64 { Int64((date.timeIntervalSince1970 * 1000).rounded()) }
    private func liveness(age: TimeInterval) -> Liveness { age <= 30 ? .live : age <= 900 ? .intermittent : .historical }

    private func accept(_ batch: [Collected]) {
        guard policy.mayCollect, enrolled else { return }   // nothing is queued without collection consent and a destination
        let now = Date()
        for item in batch {
            switch item {
            case let .scalar(metric, start, end, value, source, kind, received):
                let seq = outbox.reserve()
                let frame = ObservationFrame(seq: seq, metric: metric, liveness: liveness(age: now.timeIntervalSince(end)), source: source, sourceKind: kind,
                                             startMs: ms(start), durationMs: UInt32(max(0, min(end.timeIntervalSince(start) * 1000, 86_400_000))),
                                             value: Float(value), recvMs: ms(received))
                outbox.enqueue(.observation(frame))
                note(metric, start: start, text: String(format: "%.1f", value))
            case let .beats(start, offsets, source, kind, received):
                let total = max(1, (offsets.count + Wire.maxChunkBeats - 1) / Wire.maxChunkBeats)
                let first = outbox.reserve(total)
                let last = start.addingTimeInterval(Double(offsets.last.map { $0 & 0x7FFF_FFFF } ?? 0) / 1000)
                for chunk in ChunkFrame.split(offsets: offsets, firstSeq: first, liveness: liveness(age: now.timeIntervalSince(last)), source: source,
                                              sourceKind: kind, seriesStartMs: ms(start), recvMs: ms(received)) { outbox.enqueue(.chunk(chunk)) }
                note(.beatSeries, start: start, text: "\(offsets.count) beats")
            }
        }
        refresh()
    }
    private func note(_ metric: Metric, start: Date, text: String) {
        if let i = rows.firstIndex(where: { $0.id == metric }) { rows[i].received += 1; rows[i].lastMeasured = start; rows[i].lastValue = text }
        recent.insert(RecentRow(text: "\(metric.title) \(text) · measured \(ISO8601DateFormatter().string(from: start))"), at: 0)
        recent = Array(recent.prefix(20))
    }

    // MARK: Outbox -> BLE
    private func tick() {
        let now = Date()
        outbox.expire(now: now)
        let deviceReady = ble.isReady && outbox.peer == ble.enrolledID?.uuidString
        if policy.maySend(deviceReady: deviceReady) {
            while let next = outbox.next(now: now), let frame = next.frame(sendMs: ms(now)) {
                outbox.markSent(next.seq, now: now)
                ble.send(frame)
            }
            if now.timeIntervalSince(lastSync) > 60 { sync() }
        }
        let before = policy
        policy.drained(pending: outbox.count)
        if policy != before { save() }
        if ble.enrolledID != nil && ble.phase == .idle { ble.reconnect() }
        refresh()
    }
    private func sync() {
        guard ble.isReady else { return }
        lastSync = Date()
        syncTxn &+= 1
        syncT1 = ms(Date())
        ble.send(syncRequest(txn: syncTxn, t1: syncT1))
    }
    private func incoming(_ frame: Incoming) {
        switch frame {
        case .ack(let ack): outbox.handle(ack)
        case .syncResponse(let r):
            guard r.status == .ok, r.txn == syncTxn else { return }
            let o = clockOffset(t1: r.t1, t2: r.t2, t3: r.t3, t4: ms(Date()))
            syncText = String(format: "device clock offset %.0f ms, round trip %.0f ms (informational)", o.offsetMs, o.delayMs)
        case .helloAck: enrolledName = ble.enrolledName
        }
        refresh()
    }
    private func refresh() {
        bleStatus = "\(ble.phase.rawValue): \(ble.detail)"
        enrolledName = ble.enrolledName
        queued = outbox.count
        stats = outbox.stats
        storageError = outbox.lastPersistError
        objectWillChange.send()
    }
}
