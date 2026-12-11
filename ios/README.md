# BreatheSense companion for iPhone (HealthKit to BLE)

Minimal native SwiftUI app: reads authorized Apple Health observations (read-only) and sends them to a BreatheSense device over Bluetooth Low Energy. No watchOS app, no workouts, no cloud. Contract: [BLE_INGEST_V1](../docs/architecture/BLE_INGEST_V1.md).

Layout: `Packages/BreatheSenseIngest` (pure Swift codec and persistent outbox, `swift test`), `App/` (HealthKit, Core Bluetooth, UI, XcodeGen `project.yml`). The Xcode project is generated, not committed.

## Build and install (needs a Mac with Xcode 16 or newer)

1. `brew install xcodegen`
2. Create `ios/App/Config/Local.xcconfig` (git-ignored):

       DEVELOPMENT_TEAM = YOURTEAMID
       PRODUCT_BUNDLE_IDENTIFIER = com.yourname.breathesense.companion

   The bundle identifier must be unique to your team.
3. `cd ios/App && xcodegen generate && open BreatheSenseCompanion.xcodeproj`
4. Select your iPhone, enable Developer Mode on it (Settings, Privacy and Security), press Run. Trust the developer profile if iOS asks (Settings, General, VPN and Device Management).

Signing prerequisites (verify before relying on them): the app needs the HealthKit capability (`com.apple.developer.healthkit`). Xcode adds it to the provisioning profile automatically for a paid Apple Developer Program team. Whether a free Personal Team can sign a HealthKit app has **not** been verified here; if Xcode reports that the capability is unavailable, a paid membership is required. A free profile also expires after 7 days. The default entitlements (`App/Entitlements/Companion.entitlements`) also request HealthKit background delivery. If your team cannot provision it, add `CODE_SIGN_ENTITLEMENTS = Entitlements/CompanionForeground.entitlements` to `Config/Local.xcconfig`; the app then runs foreground-only (Bluetooth state restoration still applies). iOS decides if and when background delivery wakes the app; it is best effort.

## Test steps with the owner's iPhone and ESP32-C6

1. Flash the firmware artifact `breathesense-xiao-esp32c6` from the PR's CI run (existing flash procedure in `docs/C1_HARDWARE.md`). Wi-Fi is not needed afterwards for ingestion.
2. Open the USB console (115200 baud) and type `ingest enroll`. It prints `passkey NNNNNN` and BreatheSense advertises as `BreatheSense-XXXX` for 2 minutes. (Alternatively type `enable`, join the BreatheSense Wi-Fi, open the dashboard, unlock it and press **Enroll a phone**; the code is shown in the panel.)
3. On the iPhone open the app, tap **Authorize Health access** and grant the types you want to share. iOS never reveals which were denied; a type with no samples stays "no data".
4. Tap **Scan for BreatheSense**, choose the device, and type the passkey into the iOS pairing prompt. The status becomes "Connected and authenticated". USB `ingest status` shows `connected=1 encrypted=1 pairings=1`.
5. Switch on **1. Collect from Health** (only the last 10 minutes are read), then **2. Send to BreatheSense**. The two are separate consents: switching collection off stops sending and deletes anything still queued unless you choose to deliver it once; forgetting or replacing the device deletes the queue and switches sending off.
6. Produce a real observation: wear the Apple Watch, or in the Health app open Browse, Heart, Heart Rate, Add Data and enter a value (a user-entered sample still comes from HealthKit, with its own timestamp, but it is not wearable evidence).
7. In the dashboard, the **Phone observations** table shows the value with its original measurement time (UTC) and the heart-rate chart shows an **External HR** point. Compare the table time with the time you entered or the watch recorded.
8. Acceptance for this slice: step 7 works with Wi-Fi off during ingestion (run `ingest status` on USB to watch `writes` rise and `accepted` in the dashboard once Wi-Fi is enabled afterwards).
9. Reconnection: move the phone out of range or toggle Bluetooth, return, and confirm the status goes back to "Connected and authenticated" without re-pairing. Optional: force-quit the app and check whether iOS relaunches it (best effort, not guaranteed).
10. Revocation: `ingest forget` on USB (or the dashboard button), then in iOS Settings, Bluetooth, forget the device; the phone must be unable to write.

Unavailable data: only what Health holds is sent. ECG voltage waveforms are not transferred in this version (mean heart rate and the classification code are); heartbeat series are sent in chunks of up to 16 beats. The app reports `no data` per type and never invents a value.
