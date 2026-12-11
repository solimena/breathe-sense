import SwiftUI
import BreatheSenseIngest

struct ContentView: View {
    @EnvironmentObject var model: AppModel
    var body: some View {
        NavigationView {
            List {
                Section("Health (read-only)") {
                    Text(model.healthStatus).font(.footnote)
                    Text(model.backgroundStatus).font(.caption).foregroundColor(.secondary)
                    Button("Authorize Health access") { model.authorize() }
                    Toggle("1. Collect from Health", isOn: Binding(get: { model.collecting }, set: { model.setCollecting($0) }))
                    Toggle("2. Send to BreatheSense", isOn: Binding(get: { model.transmitting }, set: { model.setTransmitting($0) }))
                        .disabled(!model.collecting || !model.enrolled)
                    Text("Collection and sending are separate consents. Turning collection off stops sending and deletes anything still queued, unless you choose to deliver it once. Only the last 10 minutes are read when collection starts; there is no bulk history upload. iOS decides when it wakes the app in the background; that is not guaranteed.").font(.caption).foregroundColor(.secondary)
                }
                Section("BreatheSense (Bluetooth)") {
                    Text(model.bleStatus).font(.footnote)
                    if let name = model.enrolledName {
                        Text("Enrolled: \(name)")
                        Button("Forget BreatheSense", role: .destructive) { model.forgetDevice() }
                    } else {
                        Text("1. On the BreatheSense dashboard press 'Enroll a phone'.\n2. Tap Scan, choose the device, then type the code that iOS asks for.").font(.footnote)
                        Button("Scan for BreatheSense") { model.scan() }
                        ForEach(model.discovered) { device in
                            Button("\(device.name)  (\(device.rssi) dBm)") { model.enroll(device) }
                        }
                    }
                    Text(model.syncText).font(.caption).foregroundColor(.secondary)
                }
                Section("Queue and delivery") {
                    Text("Queued \(model.queued) · accepted \(model.stats.accepted) · duplicates \(model.stats.duplicates) · rejected by device \(model.stats.rejected) · retransmitted \(model.stats.retransmitted) · overflow dropped \(model.stats.overflowDropped)").font(.footnote)
                    if let error = model.lastError { Text(error).font(.footnote).foregroundColor(.red) }
                    if let error = model.storageError { Text("Local queue could not be saved: \(error)").font(.footnote).foregroundColor(.red) }
                    Text("Expired \(model.stats.expired) · purged \(model.stats.purged) · save failures \(model.stats.persistFailures)").font(.caption).foregroundColor(.secondary)
                }
                Section("Metrics received from Health") {
                    ForEach(model.rows) { row in
                        VStack(alignment: .leading) {
                            Text(row.id.title)
                            Text(row.received == 0 ? "no data" : "\(row.received) received · last \(row.lastValue ?? "") measured \(row.lastMeasured.map { ISO8601DateFormatter().string(from: $0) } ?? "")")
                                .font(.caption).foregroundColor(.secondary)
                        }
                    }
                    Text("Health only provides what the Apple Watch or other apps recorded. Missing metrics stay missing; ECG voltage waveforms are not transferred in this version.").font(.caption).foregroundColor(.secondary)
                }
                Section("Recent") { ForEach(model.recent) { Text($0.text).font(.caption) } }
            }
            .navigationTitle("BreatheSense")
            .confirmationDialog("Stop collecting?", isPresented: Binding(get: { model.stopPrompt != nil }, set: { if !$0 { model.stopPrompt = nil } }), titleVisibility: .visible) {
                Button("Discard \(model.stopPrompt ?? 0) queued observations", role: .destructive) { model.stopCollecting(drain: false) }
                Button("Deliver them once, then stop sending") { model.stopCollecting(drain: true) }
                Button("Keep collecting", role: .cancel) { model.stopPrompt = nil }
            } message: { Text("Queued observations have not reached BreatheSense yet.") }
        }
    }
}
