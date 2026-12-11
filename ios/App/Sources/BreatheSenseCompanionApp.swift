import SwiftUI

@main
struct BreatheSenseCompanionApp: App {
    @StateObject private var model = AppModel()
    var body: some Scene { WindowGroup { ContentView().environmentObject(model) } }
}
