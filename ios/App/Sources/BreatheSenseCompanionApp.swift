import SwiftUI

@main
struct BreatheSenseCompanionApp: App {
    @StateObject private var model = AppModel.shared
    init() { _ = AppModel.shared }   // observers and Bluetooth restoration start with the process, with or without a window
    var body: some Scene { WindowGroup { ContentView().environmentObject(model) } }
}
