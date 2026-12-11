import Foundation

/// Collection (reading HealthKit into the local queue) and transmission (sending to the enrolled BreatheSense) are separate
/// consents. Withdrawing collection also withdraws transmission, except for an explicitly authorized drain of what is already
/// queued. Replacing or forgetting the device revokes transmission consent: it must be given again for the new device.
public struct ConsentPolicy: Codable, Equatable {
    public enum StopOutcome: Equatable { case nothingPending, discardPending, keepForDrain }
    public private(set) var collecting = false
    public private(set) var transmitting = false
    public private(set) var draining = false
    public init() {}

    public var mayCollect: Bool { collecting }
    public func maySend(deviceReady: Bool) -> Bool { deviceReady && (transmitting && (collecting || draining)) }

    public mutating func setCollecting(_ on: Bool) { collecting = on; if on { draining = false } }
    public mutating func setTransmitting(_ on: Bool) { transmitting = on; if !on { draining = false } }
    /// Withdraws collection. With `drain`, the user explicitly authorizes delivery of what is already queued; the caller shows
    /// that choice. Without it everything pending must be discarded.
    @discardableResult
    public mutating func stopCollecting(pending: Int, drain: Bool) -> StopOutcome {
        collecting = false
        guard pending > 0 else { transmitting = false; draining = false; return .nothingPending }
        if drain && transmitting { draining = true; return .keepForDrain }
        transmitting = false; draining = false
        return .discardPending
    }
    public mutating func drained(pending: Int) { if draining && pending == 0 { draining = false; transmitting = false } }
    public mutating func deviceChanged() { transmitting = false; draining = false }
}
