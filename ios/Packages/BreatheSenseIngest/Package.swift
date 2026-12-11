// swift-tools-version:5.9
import PackageDescription

// Pure Swift (Foundation only): the wire codec and the persistent outbox. No HealthKit, no CoreBluetooth, no UI, so the
// package is unit-tested with `swift test` against the same fixtures as the C++ core (fixtures/ingest_vectors.json).
let package = Package(
    name: "BreatheSenseIngest",
    platforms: [.iOS(.v16), .macOS(.v13)],
    products: [.library(name: "BreatheSenseIngest", targets: ["BreatheSenseIngest"])],
    targets: [
        .target(name: "BreatheSenseIngest"),
        .testTarget(name: "BreatheSenseIngestTests", dependencies: ["BreatheSenseIngest"])
    ]
)
