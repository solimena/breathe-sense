import SwiftUI
import BreatheSenseIngest

struct ContentView: View {
    @EnvironmentObject var model: AppModel
    var body: some View {
        NavigationView {
            List {
                Section("Health (read-only)") {
                    Text(model.healthStatus).font(.footnote)
                    Button("Authorize Health access") { model.authorize() }
                    Toggle("Send observations to BreatheSense", isOn: Binding(get: { model.collecting }, set: { model.setCollecting($0) }))
                    Text("Only the last 10 minutes are read when sending starts; there is no bulk history upload.").font(.caption).foregroundColor(.secondary)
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
        }
    }
}
