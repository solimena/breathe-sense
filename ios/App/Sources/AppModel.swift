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
final class AppModel: ObservableObject {
    @Published var healthStatus = "Not requested"
    @Published var bleStatus = "Starting"
    @Published var collecting: Bool
    @Published var discovered: [Discovered] = []
    @Published var enrolledName: String?
    @Published var rows = Metric.allCases.map { MetricRow(id: $0) }
    @Published var recent: [RecentRow] = []
    @Published var queued = 0
    @Published var stats = OutboxStats()
    @Published var lastError: String?
    @Published var syncText = "—"

    let backlogSeconds: TimeInterval = 600     // first start looks back 10 minutes only: no bulk history
    private let defaults = UserDefaults.standard
    private let outbox: Outbox
    private let health = HealthCollector()
    private let ble = BleBridge()
    private var timer: Timer?
    private var lastSync = Date.distantPast
    private var syncTxn: UInt32 = 0, syncT1: Int64 = 0

    init() {
        let dir = (try? FileManager.default.url(for: .applicationSupportDirectory, in: .userDomainMask, appropriateFor: nil, create: true)) ?? FileManager.default.temporaryDirectory
        outbox = Outbox(url: dir.appendingPathComponent("outbox-v1.json"))
        collecting = defaults.bool(forKey: "collecting")
        enrolledName = ble.enrolledName
        health.deliver = { [weak self] in self?.accept($0) }
        health.onError = { [weak self] in self?.lastError = $0 }
        ble.onStatus = { [weak self] in self?.refresh() }
        ble.onDiscovered = { [weak self] in self?.discovered = $0 }
        ble.onIncoming = { [weak self] in self?.incoming($0) }
        ble.onReady = { [weak self] _ in self?.sync() }
        ble.onLost = { [weak self] in self?.outbox.connectionLost(); self?.refresh() }
        timer = Timer.scheduledTimer(withTimeInterval: 1, repeats: true) { [weak self] _ in self?.tick() }
        if collecting { health.start(backlog: backlogSeconds); healthStatus = "Collecting (authorization is checked by iOS per type)" }
        refresh()
    }

    // MARK: User actions
    func authorize() {
        Task { @MainActor in
            do { try await health.requestAuthorization(); healthStatus = "Authorization requested. iOS never reveals denied types; types without samples stay at 'no data'." }
            catch { healthStatus = "Authorization failed: \(error.localizedDescription)" }
        }
    }
    func setCollecting(_ on: Bool) {
        collecting = on
        defaults.set(on, forKey: "collecting")
        if on { health.start(backlog: backlogSeconds); healthStatus = "Collecting" } else { health.stop(); healthStatus = "Stopped" }
    }
    func scan() { ble.startScan() }
    func enroll(_ device: Discovered) { ble.enroll(device.id) }
    func forgetDevice() { ble.forget(); enrolledName = nil; refresh() }

    // MARK: HealthKit -> outbox
    private func ms(_ date: Date) -> Int64 { Int64((date.timeIntervalSince1970 * 1000).rounded()) }
    private func liveness(age: TimeInterval) -> Liveness { age <= 30 ? .live : age <= 900 ? .intermittent : .historical }

    private func accept(_ batch: [Collected]) {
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
        if ble.isReady {
            let now = Date()
            while let next = outbox.next(now: now), let frame = next.frame(sendMs: ms(now)) {
                outbox.markSent(next.seq, now: now)
                ble.send(frame)
            }
            if now.timeIntervalSince(lastSync) > 60 { sync() }
        } else if ble.enrolledID != nil && ble.phase == .idle { ble.reconnect() }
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
    }
}
