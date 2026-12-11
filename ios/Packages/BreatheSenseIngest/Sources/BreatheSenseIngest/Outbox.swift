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
    public var rejectedByStatus: [String: Int] = [:]
    public init() {}
}

/// Bounded, persistent send queue. An item leaves the queue only when the device acknowledges it (accepted, duplicate, or a
/// final rejection), so a disconnect, a crash or a relaunch never loses an observation silently: either it is acknowledged, or
/// it is still queued, or it is counted in `overflowDropped`. Time is injected for deterministic tests.
public final class Outbox {
    struct State: Codable { var nextSeq: UInt32 = 1; var items: [OutboxItem] = []; var stats = OutboxStats() }
    public let capacity: Int
    private var state = State()
    private var inFlight: [UInt32: (at: Date, attempts: Int)] = [:]
    private var attempts: [UInt32: Int] = [:]
    private let url: URL?

    public init(url: URL? = nil, capacity: Int = 1000) {
        self.url = url
        self.capacity = capacity
        if let url, let data = try? Data(contentsOf: url), let loaded = try? JSONDecoder().decode(State.self, from: data) { state = loaded }
    }
    public var stats: OutboxStats { state.stats }
    public var count: Int { state.items.count }
    public var pendingSeqs: [UInt32] { state.items.map(\.seq) }
    public var inFlightCount: Int { inFlight.count }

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
        state.stats.enqueued += 1
        while state.items.count > capacity {   // bounded: the oldest is dropped and counted, never hidden
            let dropped = state.items.removeFirst()
            inFlight[dropped.seq] = nil
            state.stats.overflowDropped += 1
        }
        persist()
    }
    /// Oldest item that is not currently waiting for an acknowledgement. Retries back off 3, 6, 12 ... 60 s.
    public func next(now: Date, maxInFlight: Int = 4) -> OutboxItem? {
        guard inFlight.count < maxInFlight else { return nil }
        return state.items.first { item in
            guard let sent = inFlight[item.seq] else { return true }
            return now.timeIntervalSince(sent.at) >= min(60, 3 * pow(2, Double(sent.attempts - 1)))
        }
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
        inFlight[ack.seq] = nil
        persist()
    }
    private func persist() {
        guard let url, let data = try? JSONEncoder().encode(state) else { return }
        try? data.write(to: url, options: .atomic)
    }
}
