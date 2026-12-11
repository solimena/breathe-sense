import Foundation
import CoreBluetooth
import BreatheSenseIngest

struct Discovered: Identifiable, Equatable { let id: UUID; var name: String; var rssi: Int }

/// Core Bluetooth central for the BreatheSense ingestion service. All delegate callbacks run on the main queue.
///  - First use: scan for the service UUID, the owner picks a device, the first protected read makes iOS ask for the passkey
///    shown on the BreatheSense dashboard or USB console (LE Secure Connections, bonded).
///  - Afterwards: the peripheral identifier is remembered and `connect` is left pending, which iOS keeps alive in the background
///    and uses to relaunch the app (state restoration). Best effort: iOS may delay or skip relaunches.
final class BleBridge: NSObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    enum Phase: String { case idle, scanning, connecting, discovering, pairing, handshaking, ready }
    private let restoreID = "org.breathesense.companion.central"
    private let defaults: UserDefaults
    private var central: CBCentralManager!
    private var peripheral: CBPeripheral?
    private var info, write, ack: CBCharacteristic?
    private var queue: [Data] = []
    private var writing = false
    private var wantConnection = false
    private var pairingAttempts = 0
    private(set) var phase: Phase = .idle { didSet { report() } }
    private(set) var detail = "Bluetooth starting"

    var onStatus: (() -> Void)?
    var onDiscovered: (([Discovered]) -> Void)?
    var onIncoming: ((Incoming) -> Void)?
    var onReady: ((UInt32) -> Void)?          // handshake complete; the session id used in HELLO
    var onLost: (() -> Void)?
    private(set) var found: [Discovered] = []
    private let session = UInt32.random(in: 1...UInt32.max)

    var enrolledID: UUID? {
        get { defaults.string(forKey: "ble.peripheral").flatMap(UUID.init(uuidString:)) }
        set { defaults.set(newValue?.uuidString, forKey: "ble.peripheral") }
    }
    var enrolledName: String? { get { defaults.string(forKey: "ble.name") } set { defaults.set(newValue, forKey: "ble.name") } }
    var isReady: Bool { phase == .ready }
    var writeLimit: Int { peripheral?.maximumWriteValueLength(for: .withResponse) ?? 20 }

    init(defaults: UserDefaults = .standard) {
        self.defaults = defaults
        super.init()
        central = CBCentralManager(delegate: self, queue: .main, options: [CBCentralManagerOptionRestoreIdentifierKey: restoreID])
    }

    // MARK: Commands
    func startScan() {
        guard central.state == .poweredOn else { detail = "Bluetooth is not available"; report(); return }
        found = []; onDiscovered?(found)
        phase = .scanning; detail = "Scanning for BreatheSense (it must be in enrollment mode)"
        central.scanForPeripherals(withServices: [CBUUID(string: Wire.serviceUUID)], options: nil)
    }
    func stopScan() { central.stopScan(); if phase == .scanning { phase = .idle; detail = "Scan stopped" } }
    func enroll(_ id: UUID) {
        guard let target = central.retrievePeripherals(withIdentifiers: [id]).first ?? knownPeripheral(id) else { return }
        central.stopScan()
        enrolledID = id; enrolledName = target.name
        pairingAttempts = 0
        adopt(target)
    }
    func reconnect() {
        guard central.state == .poweredOn, let id = enrolledID, peripheral == nil || peripheral?.state == .disconnected else { return }
        guard let target = central.retrievePeripherals(withIdentifiers: [id]).first else { detail = "Enrolled device not known to iOS; enroll again"; report(); return }
        adopt(target)
    }
    func forget() {
        wantConnection = false
        if let p = peripheral { central.cancelPeripheralConnection(p) }
        peripheral = nil; enrolledID = nil; enrolledName = nil; queue.removeAll(); writing = false
        phase = .idle; detail = "Forgotten. Also remove it in iOS Settings > Bluetooth so the bond is deleted on the phone."
    }
    /// Drops frames that were queued but not yet written (consent withdrawn). A write already handed to iOS cannot be recalled.
    func clearPending() { if writing, !queue.isEmpty { queue = [queue[0]] } else { queue.removeAll() } }
    func send(_ frame: Data) {
        guard phase == .ready || phase == .handshaking else { return }
        queue.append(frame)
        pump()
    }

    // MARK: Internals
    private var discoveredPeripherals: [UUID: CBPeripheral] = [:]
    private func knownPeripheral(_ id: UUID) -> CBPeripheral? { discoveredPeripherals[id] }
    private func report() { onStatus?() }
    private func adopt(_ target: CBPeripheral) {
        peripheral = target
        target.delegate = self
        wantConnection = true
        phase = .connecting; detail = "Connecting to \(target.name ?? "BreatheSense") (waits until it is in range)"
        central.connect(target, options: nil)   // no timeout: iOS keeps this request alive, including in the background
    }
    private func pump() {
        guard !writing, let write, let peripheral, let next = queue.first else { return }
        writing = true
        peripheral.writeValue(next, for: write, type: .withResponse)
    }

    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        switch central.state {
        case .poweredOn: detail = "Bluetooth on"; report(); if enrolledID != nil { reconnect() }
        case .unauthorized: detail = "Bluetooth permission denied (Settings > BreatheSense)"; phase = .idle
        case .poweredOff: detail = "Bluetooth is off"; phase = .idle
        default: detail = "Bluetooth unavailable"; phase = .idle
        }
        report()
    }
    func centralManager(_ central: CBCentralManager, willRestoreState state: [String: Any]) {
        // Relaunched by iOS for this central: adopt the pending connection and carry on without user action.
        if let restored = (state[CBCentralManagerRestoredStatePeripheralsKey] as? [CBPeripheral])?.first {
            peripheral = restored; restored.delegate = self; wantConnection = true
            detail = "Restored by iOS"
            if restored.state == .connected { phase = .discovering; restored.discoverServices([CBUUID(string: Wire.serviceUUID)]) }
        }
    }
    func centralManager(_ central: CBCentralManager, didDiscover peripheral: CBPeripheral, advertisementData: [String: Any], rssi RSSI: NSNumber) {
        discoveredPeripherals[peripheral.identifier] = peripheral
        let name = peripheral.name ?? (advertisementData[CBAdvertisementDataLocalNameKey] as? String) ?? "BreatheSense"
        if let i = found.firstIndex(where: { $0.id == peripheral.identifier }) { found[i].rssi = RSSI.intValue } else { found.append(Discovered(id: peripheral.identifier, name: name, rssi: RSSI.intValue)) }
        onDiscovered?(found)
    }
    func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        phase = .discovering; detail = "Connected, discovering service"
        peripheral.discoverServices([CBUUID(string: Wire.serviceUUID)])
    }
    func centralManager(_ central: CBCentralManager, didFailToConnect peripheral: CBPeripheral, error: Error?) {
        detail = "Connection failed: \(error?.localizedDescription ?? "unknown"). Retrying."
        if wantConnection { central.connect(peripheral, options: nil) }
        phase = .connecting
    }
    func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral, error: Error?) {
        info = nil; write = nil; ack = nil; queue.removeAll(); writing = false
        onLost?()
        phase = wantConnection ? .connecting : .idle
        detail = wantConnection ? "Disconnected, reconnecting when in range" : "Disconnected"
        if wantConnection { central.connect(peripheral, options: nil) }
    }

    func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        guard let service = peripheral.services?.first(where: { $0.uuid == CBUUID(string: Wire.serviceUUID) }) else { detail = "BreatheSense service not found"; return }
        peripheral.discoverCharacteristics([CBUUID(string: Wire.infoUUID), CBUUID(string: Wire.writeUUID), CBUUID(string: Wire.ackUUID)], for: service)
    }
    func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
        for c in service.characteristics ?? [] {
            switch c.uuid.uuidString.uppercased() {
            case Wire.infoUUID: info = c
            case Wire.writeUUID: write = c
            case Wire.ackUUID: ack = c
            default: break
            }
        }
        guard let info, write != nil, ack != nil else { detail = "Characteristics missing"; return }
        phase = .pairing; detail = "Pairing: enter the code shown on the BreatheSense dashboard when iOS asks"
        peripheral.readValue(for: info)   // a protected read: iOS starts pairing and shows the passkey prompt
    }
    func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic, error: Error?) {
        if characteristic.uuid == CBUUID(string: Wire.infoUUID) {
            if let error {
                pairingAttempts += 1
                detail = "Pairing failed (\(error.localizedDescription)). Is enrollment open on BreatheSense? Attempt \(pairingAttempts)/3"
                if pairingAttempts < 3 { DispatchQueue.main.asyncAfter(deadline: .now() + 2) { [weak self] in if let self, let info = self.info { peripheral.readValue(for: info) } } }
                else { central.cancelPeripheralConnection(peripheral); wantConnection = false; phase = .idle }
                return
            }
            guard let ack else { return }
            peripheral.setNotifyValue(true, for: ack)
        } else if characteristic.uuid == CBUUID(string: Wire.ackUUID), let data = characteristic.value, let incoming = decodeIncoming(data) {
            if case .helloAck(let reply) = incoming {
                guard reply.status == 0 else { detail = "Device refused the handshake (status \(reply.status))"; return }
                phase = .ready; detail = "Connected and authenticated"
                onReady?(session)
            }
            onIncoming?(incoming)
        }
    }
    func peripheral(_ peripheral: CBPeripheral, didUpdateNotificationStateFor characteristic: CBCharacteristic, error: Error?) {
        guard characteristic.uuid == CBUUID(string: Wire.ackUUID) else { return }
        if let error { detail = "Subscribe failed: \(error.localizedDescription)"; return }
        phase = .handshaking; detail = "Handshake"
        send(Hello(session: session, sendMs: Int64(Date().timeIntervalSince1970 * 1000)).encode())
    }
    func peripheral(_ peripheral: CBPeripheral, didWriteValueFor characteristic: CBCharacteristic, error: Error?) {
        writing = false
        if !queue.isEmpty { queue.removeFirst() }
        if let error { detail = "Write failed: \(error.localizedDescription)" }
        pump()
    }
}
