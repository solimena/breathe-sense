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
    private var predicate: NSPredicate?
    /// Called on the main queue and returns only after the batch is durably queued, so the anchor can safely advance.
    var deliver: (([Collected]) -> Void)?
    /// Problems worth showing: query errors, background delivery availability, locked database.
    var onIssue: ((String) -> Void)?
    /// Health access was withdrawn or denied while collecting: collection has been stopped here, the owner must react.
    var onRevoked: ((String) -> Void)?
    /// Background delivery registration result per type; iOS decides if and when it wakes the app, nothing is guaranteed.
    var onBackground: ((String) -> Void)?

    init(defaults: UserDefaults = .standard) { self.defaults = defaults }

    func requestAuthorization() async throws {
        guard Self.available else { throw NSError(domain: "BreatheSense", code: 1, userInfo: [NSLocalizedDescriptionKey: "Health data is not available on this device."]) }
        try await store.requestAuthorization(toShare: [], read: Set(Self.sampleTypes))
    }

    /// One observer query per type. Each wake-up (foreground, or a background delivery iOS decides to make) runs one anchored
    /// fetch and then calls the observer's completion handler, as HealthKit requires, so iOS can schedule the next delivery.
    /// Observers must be created again at every launch; the app model does that when collection consent is on.
    func start(backlog: TimeInterval) {
        stop(disableBackground: false)
        guard Self.available else { return }
        predicate = HKQuery.predicateForSamples(withStart: Date().addingTimeInterval(-backlog), end: nil, options: .strictEndDate)
        for type in Self.sampleTypes {
            let observer = HKObserverQuery(sampleType: type, predicate: nil) { [weak self] _, completion, error in
                guard let self else { completion(); return }
                if let error { self.fail(type, error); completion(); return }
                self.fetch(type) { completion() }
            }
            store.execute(observer)
            queries.append(observer)
            store.enableBackgroundDelivery(for: type, frequency: .immediate) { [weak self] ok, error in
                DispatchQueue.main.async {
                    if let error { self?.onBackground?("\(type.identifier): background delivery unavailable (\(error.localizedDescription)); foreground only") }
                    else if ok { self?.onBackground?("Background delivery requested; iOS decides when to wake the app, not guaranteed") }
                }
            }
        }
    }
    /// Stops all queries. With `disableBackground` the background delivery registrations are removed too (consent withdrawn).
    func stop(disableBackground: Bool = true) {
        queries.forEach { store.stop($0) }
        queries.removeAll()
        guard disableBackground else { return }
        for type in Self.sampleTypes {
            store.disableBackgroundDelivery(for: type) { [weak self] _, error in
                if let error { DispatchQueue.main.async { self?.onIssue?("\(type.identifier): could not disable background delivery (\(error.localizedDescription))") } }
            }
        }
    }

    private func fail(_ type: HKSampleType, _ error: Error) {
        let code = (error as? HKError)?.code
        DispatchQueue.main.async {
            switch code {
            case .errorAuthorizationDenied?, .errorAuthorizationNotDetermined?:
                self.stop()
                self.onRevoked?("Health access for \(type.identifier) is no longer authorized. Collection stopped.")
            case .errorDatabaseInaccessible?:
                self.onIssue?("Health data is unavailable while the phone is locked; delivery resumes after unlock.")
            default:
                self.onIssue?("\(type.identifier): \(error.localizedDescription)")
            }
        }
    }

    private func fetch(_ type: HKSampleType, completion: @escaping () -> Void) {
        let query = HKAnchoredObjectQuery(type: type, predicate: predicate, anchor: loadAnchor(type), limit: HKObjectQueryNoLimit) { [weak self] _, samples, _, anchor, error in
            guard let self else { completion(); return }
            if let error { self.fail(type, error); completion(); return }
            self.handle(type: type, samples: samples ?? [], anchor: anchor, completion: completion)
        }
        store.execute(query)
    }

    private func handle(type: HKSampleType, samples: [HKSample], anchor: HKQueryAnchor?, completion: @escaping () -> Void) {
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
        if series.isEmpty { saveAnchor(anchor, for: type); completion(); return }
        let group = DispatchGroup()
        var failed = false
        for sample in series {
            group.enter()
            let box = BeatBox()
            let query = HKHeartbeatSeriesQuery(heartbeatSeries: sample) { [weak self] _, since, gap, done, error in
                if error != nil { failed = true; if done { group.leave() }; return }
                // Exact beat time since the series start, in ms, with the "preceded by a gap" flag kept in bit 31.
                let milliseconds = UInt32(max(0, min(since * 1000, 2_000_000_000)))
                box.offsets.append(milliseconds | (gap ? ChunkFrame.gapFlag : 0))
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
        group.notify(queue: .global()) { [weak self] in
            // The anchor only advances when every series was read completely; otherwise the series is fetched again next time.
            if !failed { self?.saveAnchor(anchor, for: type) }
            else { DispatchQueue.main.async { self?.onIssue?("A heartbeat series could not be read completely; it will be retried.") } }
            completion()
        }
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
