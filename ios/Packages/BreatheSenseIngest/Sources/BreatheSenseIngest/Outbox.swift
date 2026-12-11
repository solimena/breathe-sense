import Foundation

public enum OutboxItem: Codable, Equatable {
    case observation(ObservationFrame)
    case chunk(ChunkFrame)
    public var seq: UInt32 {
        switch self { case .observation(let o): return o.seq; case .chunk(let c): return c.seq }
    }
    /// Serialises the item for the wire; `sendMs` is the moment of this transmission.
    public func frame(sendMs: Int64) -> Data? {
        switch self { case .observation(let o): return o.encode(sendMs: sendMs); case .chunk(let c): return c.encode(sendMs: sendMs) }
    }
}

public struct OutboxStats: Codable, Equatable {
    public var enqueued = 0, accepted = 0, duplicates = 0, rejected = 0, overflowDropped = 0, retransmitted = 0
    public var expired = 0, purged = 0, persistFailures = 0, loadErrors = 0
    public var rejectedByStatus: [String: Int] = [:]
    public init() {}
}

/// Bounded, persistent send queue. An item leaves the queue only when the device acknowledges it (accepted, duplicate, or a
/// final rejection), so a disconnect, a crash or a relaunch never loses an observation silently: either it is acknowledged, or
/// it is still queued, or it is counted (`overflowDropped`, `expired`, `purged`). Time is injected for deterministic tests.
///
/// Privacy properties (health observations are sensitive):
///  - the queue is bound to one device (`bind`); binding a different device, or `purge`, discards everything pending, so
///    observations collected for one device can never be delivered to another;
///  - items older than `ttl` are discarded instead of lingering on disk;
///  - the file is excluded from backups and protected until first unlock; write and load failures are counted and surfaced,
///    never ignored; a corrupt file is quarantined and sequence numbers restart from a time-based base so the device never
///    mistakes new observations for duplicates.
public final class Outbox {
    struct State: Codable {
        var nextSeq: UInt32 = 1
        var items: [OutboxItem] = []
        var stats = OutboxStats()
        var peer: String?
        var queuedAt: [UInt32: Double] = [:]
    }
    public let capacity: Int
    public let ttl: TimeInterval
    private var state = State()
    private var inFlight: [UInt32: (at: Date, attempts: Int)] = [:]
    private let url: URL?
    private let clock: () -> Date
    public static let retryBase: TimeInterval = 3

    public init(url: URL? = nil, capacity: Int = 1000, ttl: TimeInterval = 6 * 3600, clock: @escaping () -> Date = Date.init) {
        self.url = url
        self.capacity = capacity
        self.ttl = ttl
        self.clock = clock
        var loaded = false
        if let url, FileManager.default.fileExists(atPath: url.path) {
            if let data = try? Data(contentsOf: url), let decoded = try? JSONDecoder().decode(State.self, from: data) {
                state = decoded; loaded = true
            } else {
                state.stats.loadErrors += 1
                let quarantine = url.appendingPathExtension("corrupt")
                try? FileManager.default.removeItem(at: quarantine)
                try? FileManager.default.moveItem(at: url, to: quarantine)   // kept for diagnosis; never reloaded
            }
        }
        if !loaded { state.nextSeq = Outbox.timeBase(clock()) }
        persist()
    }
    /// Sequence base used when no state survives (first launch, reinstall, corruption). Monotonic in wall-clock time, so a
    /// restarted phone stays above anything the device has already seen; about 8 numbers per second are available per second.
    public static func timeBase(_ date: Date) -> UInt32 {
        let seconds = max(0, date.timeIntervalSince1970 - 1_767_225_600)   // 2026-01-01
        return UInt32(truncatingIfNeeded: Int64(seconds * 8) + 1)
    }
    public var stats: OutboxStats { state.stats }
    public var count: Int { state.items.count }
    public var peer: String? { state.peer }
    public var pendingSeqs: [UInt32] { state.items.map(\.seq) }
    public var inFlightCount: Int { inFlight.count }

    /// Binds the queue to the device it may be delivered to. A different device starts with an empty queue.
    @discardableResult
    public func bind(peer: String?) -> Bool {
        guard state.peer != peer else { return false }
        purge()
        state.peer = peer
        persist()
        return true
    }
    /// Discards everything pending (consent withdrawn, device forgotten or replaced). Counted, never silent.
    public func purge() {
        state.stats.purged += state.items.count
        state.items.removeAll(); state.queuedAt.removeAll(); inFlight.removeAll()
        persist()
    }

    /// Reserves `count` consecutive sequence numbers. Sequence numbers are never reused, across launches too.
    public func reserve(_ count: Int = 1) -> UInt32 {
        let first = state.nextSeq
        state.nextSeq &+= UInt32(count)
        if state.nextSeq == 0 { state.nextSeq = 1 }
        persist()
        return first
    }
    public func enqueue(_ item: OutboxItem) {
        state.items.append(item)
        state.queuedAt[item.seq] = clock().timeIntervalSince1970
        state.stats.enqueued += 1
        while state.items.count > capacity {   // bounded: the oldest is dropped and counted, never hidden
            let dropped = state.items.removeFirst()
            inFlight[dropped.seq] = nil; state.queuedAt[dropped.seq] = nil
            state.stats.overflowDropped += 1
        }
        persist()
    }
    /// Removes items older than the retention limit.
    public func expire(now: Date) {
        let cutoff = now.timeIntervalSince1970 - ttl
        let stale = state.items.filter { (state.queuedAt[$0.seq] ?? 0) < cutoff }
        guard !stale.isEmpty else { return }
        let gone = Set(stale.map(\.seq))
        state.items.removeAll { gone.contains($0.seq) }
        for seq in gone { inFlight[seq] = nil; state.queuedAt[seq] = nil }
        state.stats.expired += gone.count
        persist()
    }
    private func retryDelay(attempts: Int) -> TimeInterval { min(60, Outbox.retryBase * pow(2, Double(max(0, attempts - 1)))) }
    private func waiting(_ seq: UInt32, now: Date) -> Bool {
        guard let sent = inFlight[seq] else { return false }
        return now.timeIntervalSince(sent.at) < retryDelay(attempts: sent.attempts)
    }
    /// Oldest item that may be transmitted now. The window limits frames *still waiting for an acknowledgement*; an
    /// unacknowledged frame whose retry time has passed no longer occupies the window, so lost acknowledgements can never
    /// starve delivery. Retries back off 3, 6, 12 ... 60 s.
    public func next(now: Date, maxInFlight: Int = 4) -> OutboxItem? {
        let active = state.items.reduce(0) { $0 + (waiting($1.seq, now: now) ? 1 : 0) }
        guard active < maxInFlight else { return nil }
        return state.items.first { !waiting($0.seq, now: now) }
    }
    public func markSent(_ seq: UInt32, now: Date) {
        let attempts = (inFlight[seq]?.attempts ?? 0) + 1
        if attempts > 1 { state.stats.retransmitted += 1 }
        inFlight[seq] = (now, attempts)
    }
    /// Link lost: everything unacknowledged becomes eligible again immediately after the next handshake.
    public func connectionLost() { inFlight.removeAll() }

    public func handle(_ ack: AckFrame) {
        guard let index = state.items.firstIndex(where: { $0.seq == ack.seq }) else { return }
        switch ack.status {
        case .ok: state.stats.accepted += 1
        case .duplicate: state.stats.duplicates += 1
        case let s where s.isFinal:
            state.stats.rejected += 1
            state.stats.rejectedByStatus["\(s)", default: 0] += 1
        default: return   // noHello / rateLimited: keep it queued and retry after the handshake or back-off
        }
        state.items.remove(at: index)
        state.queuedAt[ack.seq] = nil
        inFlight[ack.seq] = nil
        persist()
    }
    /// Last persistence problem, for the UI. Nil when the last write succeeded.
    public private(set) var lastPersistError: String?
    private func persist() {
        guard let url else { return }
        do {
            let data = try JSONEncoder().encode(state)
            var options: Data.WritingOptions = [.atomic]
            #if os(iOS)
            options.insert(.completeFileProtectionUntilFirstUserAuthentication)   // readable for background work after the first unlock
            #endif
            try data.write(to: url, options: options)
            var values = URLResourceValues()
            values.isExcludedFromBackup = true
            var target = url
            try target.setResourceValues(values)
            lastPersistError = nil
        } catch {
            state.stats.persistFailures += 1
            lastPersistError = error.localizedDescription
        }
    }
}
