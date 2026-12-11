import Foundation
import HealthKit
import CryptoKit
import BreatheSenseIngest

/// One HealthKit observation as delivered, before it is given a sequence number and queued.
enum Collected {
    case scalar(metric: Metric, start: Date, end: Date, value: Double, source: UInt32, kind: SourceKind, received: Date)
    case beats(start: Date, offsets: [UInt32], source: UInt32, kind: SourceKind, received: Date)
}

/// Read-only HealthKit access with anchored queries. Only the allowlisted types below are ever requested; nothing is written back.
/// First start looks back `backlog` seconds only (no bulk history); later starts resume from the persisted anchor inside the same window.
final class HealthCollector {
    static let scalarTypes: [(HKQuantityTypeIdentifier, Metric)] = [
        (.heartRate, .heartRate), (.heartRateVariabilitySDNN, .sdnn), (.oxygenSaturation, .spo2), (.respiratoryRate, .respiration)
    ]
    static var sampleTypes: [HKSampleType] {
        var types: [HKSampleType] = scalarTypes.map { HKQuantityType($0.0) }
        types.append(HKSeriesType.heartbeat())
        types.append(HKObjectType.electrocardiogramType())
        return types
    }
    static var available: Bool { HKHealthStore.isHealthDataAvailable() }

    private let store = HKHealthStore()
    private let defaults: UserDefaults
    private var queries: [HKQuery] = []
    /// Called on the main queue and returns only after the batch is durably queued, so the anchor can safely advance.
    var deliver: (([Collected]) -> Void)?
    var onError: ((String) -> Void)?

    init(defaults: UserDefaults = .standard) { self.defaults = defaults }

    func requestAuthorization() async throws {
        guard Self.available else { throw NSError(domain: "BreatheSense", code: 1, userInfo: [NSLocalizedDescriptionKey: "Health data is not available on this device."]) }
        try await store.requestAuthorization(toShare: [], read: Set(Self.sampleTypes))
    }

    func start(backlog: TimeInterval) {
        stop()
        guard Self.available else { return }
        let predicate = HKQuery.predicateForSamples(withStart: Date().addingTimeInterval(-backlog), end: nil, options: .strictEndDate)
        for type in Self.sampleTypes {
            let handler: (HKAnchoredObjectQuery, [HKSample]?, [HKDeletedObject]?, HKQueryAnchor?, Error?) -> Void = { [weak self] _, samples, _, anchor, error in
                self?.handle(type: type, samples: samples ?? [], anchor: anchor, error: error)
            }
            let query = HKAnchoredObjectQuery(type: type, predicate: predicate, anchor: loadAnchor(type), limit: HKObjectQueryNoLimit, resultsHandler: handler)
            query.updateHandler = handler
            store.execute(query)
            queries.append(query)
            // Background delivery needs the optional entitlement (see docs); without it this reports an error and foreground queries still work.
            store.enableBackgroundDelivery(for: type, frequency: .immediate) { _, _ in }
        }
    }
    func stop() {
        queries.forEach { store.stop($0) }
        queries.removeAll()
    }

    private func handle(type: HKSampleType, samples: [HKSample], anchor: HKQueryAnchor?, error: Error?) {
        if let error { DispatchQueue.main.async { self.onError?("\(type.identifier): \(error.localizedDescription)") }; return }
        let received = Date()
        var immediate: [Collected] = []
        var series: [HKHeartbeatSeriesSample] = []
        for sample in samples {
            if let q = sample as? HKQuantitySample, let metric = Self.scalarTypes.first(where: { $0.0.rawValue == q.quantityType.identifier })?.1 {
                guard let value = Self.value(q, metric), value.isFinite else { continue }
                let (source, kind) = identity(q)
                immediate.append(.scalar(metric: metric, start: q.startDate, end: q.endDate, value: value, source: source, kind: kind, received: received))
            } else if let ecg = sample as? HKElectrocardiogram {
                let (source, kind) = identity(ecg)
                if let hr = ecg.averageHeartRate?.doubleValue(for: HKUnit.count().unitDivided(by: .minute())) {
                    immediate.append(.scalar(metric: .ecgMeanHR, start: ecg.startDate, end: ecg.endDate, value: hr, source: source, kind: kind, received: received))
                }
                // The classification is the on-watch result, relayed as a code; it is not a diagnosis and the app never interprets it.
                immediate.append(.scalar(metric: .ecgClass, start: ecg.startDate, end: ecg.endDate, value: Double(ecg.classification.rawValue), source: source, kind: kind, received: received))
            } else if let beats = sample as? HKHeartbeatSeriesSample { series.append(beats) }
        }
        if !immediate.isEmpty { DispatchQueue.main.sync { self.deliver?(immediate) } }
        if series.isEmpty { saveAnchor(anchor, for: type); return }
        let group = DispatchGroup()
        for sample in series {
            group.enter()
            let box = BeatBox()
            let query = HKHeartbeatSeriesQuery(heartbeatSeries: sample) { [weak self] _, since, gap, done, error in
                if error != nil { if done { group.leave() }; return }
                box.offsets.append(UInt32(max(0, min(since * 1000, 2_000_000_000))) | (gap ? ChunkFrame.gapFlag : 0))
                if done {
                    if let self, !box.offsets.isEmpty {
                        let (source, kind) = self.identity(sample)
                        DispatchQueue.main.sync { self.deliver?([.beats(start: sample.startDate, offsets: box.offsets, source: source, kind: kind, received: received)]) }
                    }
                    group.leave()
                }
            }
            store.execute(query)
        }
        group.notify(queue: .global()) { [weak self] in self?.saveAnchor(anchor, for: type) }
    }
    private final class BeatBox { var offsets: [UInt32] = [] }

    static func value(_ sample: HKQuantitySample, _ metric: Metric) -> Double? {
        switch metric {
        case .heartRate, .respiration: return sample.quantity.doubleValue(for: HKUnit.count().unitDivided(by: .minute()))
        case .sdnn: return sample.quantity.doubleValue(for: HKUnit.secondUnit(with: .milli))
        case .spo2: return sample.quantity.doubleValue(for: .percent()) * 100   // HealthKit stores a 0...1 fraction
        default: return nil
        }
    }

    /// Source pseudonym: a salted hash of the source bundle and device name, never the name itself. The salt stays on the phone.
    func identity(_ sample: HKSample) -> (UInt32, SourceKind) {
        let revision = sample.sourceRevision
        let device = sample.device?.name ?? revision.productType ?? ""
        let digest = SHA256.hash(data: Data(salt() + Array("\(revision.source.bundleIdentifier)|\(device)".utf8)))
        let value = digest.prefix(4).reduce(UInt32(0)) { $0 << 8 | UInt32($1) }
        let product = revision.productType ?? ""
        let kind: SourceKind = product.hasPrefix("Watch") ? .watch : product.hasPrefix("iPhone") ? .phone
            : revision.source.bundleIdentifier.hasPrefix("com.apple.") ? .unknown : .thirdParty
        return (value, kind)
    }
    private func salt() -> [UInt8] {
        if let data = defaults.data(forKey: "source.salt") { return [UInt8](data) }
        let fresh = (0..<16).map { _ in UInt8.random(in: 0...255) }
        defaults.set(Data(fresh), forKey: "source.salt")
        return fresh
    }
    private func loadAnchor(_ type: HKSampleType) -> HKQueryAnchor? {
        guard let data = defaults.data(forKey: "anchor.\(type.identifier)") else { return nil }
        return try? NSKeyedUnarchiver.unarchivedObject(ofClass: HKQueryAnchor.self, from: data)
    }
    private func saveAnchor(_ anchor: HKQueryAnchor?, for type: HKSampleType) {
        guard let anchor, let data = try? NSKeyedArchiver.archivedData(withRootObject: anchor, requiringSecureCoding: true) else { return }
        defaults.set(data, forKey: "anchor.\(type.identifier)")
    }
    func resetAnchors() { for type in Self.sampleTypes { defaults.removeObject(forKey: "anchor.\(type.identifier)") } }
}
