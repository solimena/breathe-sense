// BLE peripheral ingestion service (docs/architecture/BLE_INGEST_V1.md). The phone companion is the GATT client.
//
// Isolation: nothing here reads or writes session, radar, LED, guidance or STOP state. The NimBLE host callback only
// validates one frame and stores it (core/ingest.hpp, a few microseconds); the small "ing" task owns the enrollment
// window, persistence and advertising. The service is entirely off until the owner opts in (USB or authenticated
// dashboard); with no opt-in the stack is never initialised and the standalone resource profile is unchanged.
#include "device.hpp"
#include "ingest.hpp"
#include <NimBLEDevice.h>
#include <esp_mac.h>
#include <nvs.h>
#include <nvs_flash.h>

namespace device {
TaskHandle_t ingestTask = nullptr;
namespace {
constexpr const char* serviceUuid = "b5e50001-6c0a-4f52-9a7e-4d1e5b0a0001";
constexpr const char* infoUuid = "b5e50002-6c0a-4f52-9a7e-4d1e5b0a0001";    // read: version, max frame, capabilities
constexpr const char* writeUuid = "b5e50003-6c0a-4f52-9a7e-4d1e5b0a0001";   // write (with response): phone -> device frames
constexpr const char* ackUuid = "b5e50004-6c0a-4f52-9a7e-4d1e5b0a0001";     // notify: device -> phone replies
constexpr uint32_t enrollWindowMs = 120000;
constexpr uint32_t authDeadlineMs = 10000;
constexpr unsigned failureLimit = 5;
constexpr uint32_t lockoutMs = 60000;
constexpr const char* space = "bs_ing";

SemaphoreHandle_t mutex = nullptr;
StaticSemaphore_t mutexStorage;
bs::ingest::Ingestor ingestor;
NimBLEServer* server = nullptr;
NimBLECharacteristic* ackCharacteristic = nullptr;
std::atomic<bool> started{false}, enrolling{false}, enabled{false}, connected{false}, encrypted{false}, notifySubscribed{false};
std::atomic<uint32_t> enrollEndsMs{0}, connectedAtMs{0}, lockoutUntilMs{0}, authFailures{0}, notifyFailures{0};
std::atomic<uint32_t> passkey{0}, pairings{0}, rejectedPeers{0}, mtu{0}, writes{0};
std::atomic<uint16_t> connHandle{0xFFFF};
std::atomic<int> pendingCommand{0};
std::atomic<uint64_t> peerKey{0};   // identity address of the one enrolled phone (0 = none); every write is checked against it
enum Command { None = 0, Enroll = 1, Cancel = 2, Forget = 3, Enable = 4, Disable = 5 };
char name[20] = "BreatheSense";

uint32_t newPasskey() {
    uint32_t value;
    do value = 100000 + esp_random() % 900000; while (value == 123456);   // 123456 is NimBLE's built-in default
    return value;
}
bool saveEnabled(bool value) {
    nvs_handle_t handle;
    if (nvs_open(space, NVS_READWRITE, &handle) != ESP_OK) return false;
    const bool ok = nvs_set_u8(handle, "enabled", value ? 1 : 0) == ESP_OK && nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    return ok;
}
uint64_t keyOf(const NimBLEAddress& address) {
    uint64_t key = uint64_t(address.getType()) << 48 | 1ull << 56;   // bit 56 keeps a valid key non-zero
    const uint8_t* value = address.getVal();
    for (int i = 0; i < 6; ++i) key |= uint64_t(value[i]) << (8 * i);
    return key;
}
NimBLEAddress addressOf(uint64_t key) {
    uint8_t value[6];
    for (int i = 0; i < 6; ++i) value[i] = uint8_t(key >> (8 * i));
    return NimBLEAddress(value, uint8_t(key >> 48));
}
bool savePeer(uint64_t key) {
    nvs_handle_t handle;
    if (nvs_open(space, NVS_READWRITE, &handle) != ESP_OK) return false;
    const esp_err_t result = key ? nvs_set_u64(handle, "peer", key) : nvs_erase_key(handle, "peer");
    const bool ok = (result == ESP_OK || result == ESP_ERR_NVS_NOT_FOUND) && nvs_commit(handle) == ESP_OK;
    nvs_close(handle);
    return ok;
}
uint64_t loadPeer() {
    nvs_handle_t handle;
    uint64_t key = 0;
    if (nvs_open(space, NVS_READONLY, &handle) != ESP_OK) return 0;
    if (nvs_get_u64(handle, "peer", &key) != ESP_OK) key = 0;
    nvs_close(handle);
    return key;
}
// Terminates the current ingestion link, if any. Safe to call from any task.
void dropLink() {
    if (server && connected.load()) server->disconnect(connHandle.load());
}
// Removes only the enrolled phone's bond and replay state. Bonds of unrelated peers (heart-rate wearables) are never touched.
void revokePeer() {
    const uint64_t key = peerKey.exchange(0);
    if (key && started.load()) NimBLEDevice::deleteBond(addressOf(key));
    savePeer(0);
    if (xSemaphoreTake(mutex, portMAX_DELAY) == pdTRUE) { ingestor.resetPeer(); xSemaphoreGive(mutex); }
}
bool loadEnabled() {
    nvs_handle_t handle;
    uint8_t value = 0;
    if (nvs_open(space, NVS_READONLY, &handle) != ESP_OK) return false;
    const bool ok = nvs_get_u8(handle, "enabled", &value) == ESP_OK && value == 1;
    nvs_close(handle);
    return ok;
}
void advertise() {
    auto* adv = NimBLEDevice::getAdvertising();
    if (!adv || lockoutUntilMs.load() > static_cast<uint32_t>(clockMs())) return;
    adv->stop();
    const uint16_t fast = 160, slow = 1600;   // 100 ms while enrolling, 1 s steady (0.625 ms units)
    adv->setMinInterval(enrolling.load() ? fast : slow);
    adv->setMaxInterval(enrolling.load() ? fast + 32 : slow + 160);
    adv->start();
}

class Server : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer*, NimBLEConnInfo& info) override {
        connected = true;
        encrypted = false;
        notifySubscribed = false;
        connHandle = info.getConnHandle();
        connectedAtMs = static_cast<uint32_t>(clockMs());
        mtu = info.getMTU();
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
        connected = false;
        encrypted = false;
        notifySubscribed = false;
        connHandle = 0xFFFF;
        if (xSemaphoreTake(mutex, portMAX_DELAY) == pdTRUE) { ingestor.disconnected(); xSemaphoreGive(mutex); }
        if (ingestTask) xTaskNotifyGive(ingestTask);   // restart advertising from the task, never in the host callback
    }
    void onMTUChange(uint16_t value, NimBLEConnInfo&) override { mtu = value; }
    uint32_t onPassKeyDisplay() override { return passkey.load(); }
    void onAuthenticationComplete(NimBLEConnInfo& info) override {
        const bool secure = info.isEncrypted() && info.isAuthenticated() && info.isBonded();
        const uint64_t id = keyOf(info.getIdAddress());
        if (secure && enrolling.exchange(false)) {                       // first phone to complete pairing inside the window wins
            peerKey = id;
            savePeer(id);
            saveEnabled(true);
            enabled = true;
            ++pairings;
            passkey = newPasskey();                                       // the displayed code is single-use
            NimBLEDevice::setSecurityPasskey(passkey.load());
            encrypted = true;
        } else if (secure && enabled.load() && id == peerKey.load()) {
            encrypted = true;                                             // re-encryption of the enrolled phone
        } else {
            ++rejectedPeers;
            if (authFailures.fetch_add(1) + 1 >= failureLimit) lockoutUntilMs = static_cast<uint32_t>(clockMs()) + lockoutMs;
            // Remove only the stranger's own bond (never the enrolled phone's, never an HRS peer's), then drop the link.
            if (info.isBonded() && id != peerKey.load()) NimBLEDevice::deleteBond(info.getIdAddress());
            if (server) server->disconnect(info.getConnHandle());
        }
    }
} serverCallbacks;

class Write : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* characteristic, NimBLEConnInfo& info) override {
        // Checked on every write, on top of the ATT permissions: ingestion enabled, and exactly the enrolled phone over a bonded link.
        const uint64_t peer = peerKey.load();
        if (!enabled.load() || !peer || keyOf(info.getIdAddress()) != peer || !info.isEncrypted() || !info.isAuthenticated() || !info.isBonded()) {
            ++rejectedPeers;
            if (server) server->disconnect(info.getConnHandle());
            return;
        }
        const auto& value = characteristic->getValue();
        uint8_t reply[bs::ingest::maxFrame];
        size_t replyLen = 0;
        ++writes;
        if (xSemaphoreTake(mutex, pdMS_TO_TICKS(20)) != pdTRUE) return;   // never stall the host task; the phone retries
        ingestor.handle(value.data(), value.size(), static_cast<uint32_t>(clockMs()), reply, replyLen);
        xSemaphoreGive(mutex);
        if (replyLen && ackCharacteristic && notifySubscribed.load() && !ackCharacteristic->notify(reply, replyLen, info.getConnHandle()))
            ++notifyFailures;
    }
    void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo& info, uint16_t value) override {
        notifySubscribed = (value & 1) && info.isEncrypted();
    }
} writeCallbacks;

bool startService() {
    if (started.load()) return true;
    if (!NimBLEDevice::init("")) return false;
    uint8_t mac[6] = {};
    esp_read_mac(mac, ESP_MAC_BT);
    snprintf(name, sizeof name, "BreatheSense-%02X%02X", mac[4], mac[5]);
    NimBLEDevice::setDeviceName(name);
    NimBLEDevice::setSecurityAuth(true, true, true);                 // bonding + MITM + LE Secure Connections
    NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);          // the passkey is shown on USB / the authenticated dashboard
    passkey = newPasskey();
    NimBLEDevice::setSecurityPasskey(passkey.load());
    server = NimBLEDevice::createServer();
    if (!server) return false;
    server->setCallbacks(&serverCallbacks, false);
    server->advertiseOnDisconnect(false);
    auto* service = server->createService(serviceUuid);
    auto* info = service->createCharacteristic(infoUuid, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::READ_AUTHEN);
    auto* write = service->createCharacteristic(writeUuid, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN,
                                                bs::ingest::maxFrame);
    ackCharacteristic = service->createCharacteristic(ackUuid, NIMBLE_PROPERTY::NOTIFY | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::READ_AUTHEN,
                                                      bs::ingest::maxFrame);
    const uint8_t description[6] = {bs::ingest::version, bs::ingest::maxFrame, 0, uint8_t(bs::ingest::capChunks | bs::ingest::capSync),
                                    uint8_t(bs::ingest::ringCapacity), uint8_t(bs::ingest::seqWindow)};
    info->setValue(description, sizeof description);
    write->setCallbacks(&writeCallbacks);
    ackCharacteristic->setCallbacks(&writeCallbacks);
    service->start();
    auto* adv = NimBLEDevice::getAdvertising();
    adv->setName(name);
    adv->addServiceUUID(serviceUuid);
    if (xSemaphoreTake(mutex, portMAX_DELAY) == pdTRUE) { ingestor.setBoot(esp_random()); xSemaphoreGive(mutex); }
    started = true;
    return true;
}
void handle(int command) {
    switch (command) {
        case Enroll:
            if (!startService()) return;
            enabled = false;
            revokePeer();                                    // replaces the previous phone only: its bond and replay state, nothing else
            saveEnabled(false);
            dropLink();
            authFailures = 0;
            lockoutUntilMs = 0;
            passkey = newPasskey();
            NimBLEDevice::setSecurityPasskey(passkey.load());
            enrollEndsMs = static_cast<uint32_t>(clockMs()) + enrollWindowMs;
            enrolling = true;
            Serial.printf("ingest enrollment open for %lu s; passkey %06lu\n", enrollWindowMs / 1000, static_cast<unsigned long>(passkey.load()));
            break;
        case Cancel:
            passkey = newPasskey();
            if (started.load()) NimBLEDevice::setSecurityPasskey(passkey.load());
            break;
        case Forget:
            saveEnabled(false);
            revokePeer();
            dropLink();
            if (started.load()) NimBLEDevice::getAdvertising()->stop();
            break;
        case Enable: {
            const uint64_t peer = peerKey.load();
            if (!peer || !(started.load() || startService()) || !NimBLEDevice::isBonded(addressOf(peer))) return;   // only an enrolled phone can be re-enabled
            enabled = true;
            saveEnabled(true);
            break;
        }
        case Disable:
            saveEnabled(false);
            dropLink();
            if (started.load()) NimBLEDevice::getAdvertising()->stop();
            break;
    }
}
}   // anonymous namespace

void runIngest(void*) {
    mutex = xSemaphoreCreateMutexStatic(&mutexStorage);
    if (loadEnabled() && startService()) {
        const uint64_t peer = loadPeer();
        if (peer && NimBLEDevice::isBonded(addressOf(peer))) { peerKey = peer; enabled = true; }
        else saveEnabled(false);   // opt-in without a matching bond is void: enrollment is the only way back in
    }
    for (;;) {
        const int command = pendingCommand.exchange(None);
        if (command) handle(command);
        const uint32_t now = static_cast<uint32_t>(clockMs());
        if (enrolling.load() && static_cast<int32_t>(now - enrollEndsMs.load()) >= 0) {
            enrolling = false;
            passkey = newPasskey();
            NimBLEDevice::setSecurityPasskey(passkey.load());
        }
        if (connected.load() && !enabled.load() && !enrolling.load()) dropLink();   // belt and braces for a disable/forget raced by a connect
        if (connected.load() && !encrypted.load() && now - connectedAtMs.load() > authDeadlineMs && server) {
            ++rejectedPeers;
            if (authFailures.fetch_add(1) + 1 >= failureLimit) lockoutUntilMs = now + lockoutMs;
            server->disconnect(connHandle.load());   // nobody authenticated in time: drop the link
        }
        if (started.load() && !connected.load() && (enrolling.load() || enabled.load()) && lockoutUntilMs.load() <= now) {
            auto* adv = NimBLEDevice::getAdvertising();
            if (adv && !adv->isAdvertising()) advertise();
        } else if (started.load() && !enrolling.load() && !enabled.load()) {
            auto* adv = NimBLEDevice::getAdvertising();
            if (adv && adv->isAdvertising()) adv->stop();
        }
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(started.load() ? 500 : 5000));
    }
}

bool ingestCommand(const char* text) {
    int command = None;
    if (!strcmp(text, "enroll")) command = Enroll;
    else if (!strcmp(text, "cancel")) command = Cancel;
    else if (!strcmp(text, "forget")) command = Forget;
    else if (!strcmp(text, "enable")) command = Enable;
    else if (!strcmp(text, "disable")) command = Disable;
    if (!command || !ingestTask) return false;
    // Withdrawals take effect at once, before the task runs: the write callback sees the cleared flags immediately.
    if (command == Forget || command == Disable) { enabled = false; enrolling = false; }
    if (command == Cancel) enrolling = false;
    pendingCommand = command;
    xTaskNotifyGive(ingestTask);
    return true;
}

// Authenticated JSON for GET /api/v1/ingest. Heap-allocated for the duration of the request only; null when memory is short.
String ingestStatus() {
    constexpr size_t capacity = 10240;
    char* buffer = static_cast<char*>(malloc(capacity));
    if (!buffer) return String();
    const uint32_t now = static_cast<uint32_t>(clockMs());
    const bool open = enrolling.load();
    int n = snprintf(buffer, capacity,
                     "{\"service\":{\"started\":%s,\"enabled\":%s,\"enrolled\":%s,\"enrolling\":%s,\"enroll_left_ms\":%lu,\"passkey\":%s,\"bonds\":%d,"
                     "\"connected\":%s,\"encrypted\":%s,\"subscribed\":%s,\"mtu\":%lu,\"writes\":%lu,\"pairings\":%lu,"
                     "\"rejected_peers\":%lu,\"auth_failures\":%lu,\"lockout_ms\":%lu,\"notify_failures\":%lu,\"advertising\":%s,\"name\":\"%s\"},\"ingest\":",
                     started.load() ? "true" : "false", enabled.load() ? "true" : "false", peerKey.load() ? "true" : "false", open ? "true" : "false",
                     open ? static_cast<unsigned long>(enrollEndsMs.load() - now) : 0ul,
                     open ? ("\"" + String(passkey.load()) + "\"").c_str() : "null", started.load() ? NimBLEDevice::getNumBonds() : 0,
                     connected.load() ? "true" : "false", encrypted.load() ? "true" : "false", notifySubscribed.load() ? "true" : "false",
                     static_cast<unsigned long>(mtu.load()), static_cast<unsigned long>(writes.load()), static_cast<unsigned long>(pairings.load()),
                     static_cast<unsigned long>(rejectedPeers.load()), static_cast<unsigned long>(authFailures.load()),
                     lockoutUntilMs.load() > now ? static_cast<unsigned long>(lockoutUntilMs.load() - now) : 0ul,
                     static_cast<unsigned long>(notifyFailures.load()),
                     started.load() && NimBLEDevice::getAdvertising() && NimBLEDevice::getAdvertising()->isAdvertising() ? "true" : "false", name);
    size_t json = 0;
    if (n > 0 && size_t(n) < capacity && mutex && xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        json = ingestor.json(buffer + n, capacity - n - 2, now, connected.load());
        xSemaphoreGive(mutex);
    }
    String out;
    if (json) { buffer[n + json] = '}'; buffer[n + json + 1] = 0; out = buffer; }
    free(buffer);
    return out;
}
// Full-resolution heartbeat intervals of the latest series (explicit about missing chunks). Heap-allocated for one request only.
String ingestBeats() {
    constexpr size_t capacity = 9216;
    char* buffer = static_cast<char*>(malloc(capacity));
    if (!buffer) return String();
    size_t json = 0;
    if (mutex && xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        json = ingestor.beatsJson(buffer, capacity);
        xSemaphoreGive(mutex);
    }
    String out;
    if (json) out = buffer;
    free(buffer);
    return out;
}
void ingestPrintStatus() {
    Serial.printf("ingest started=%d enabled=%d enrolling=%d connected=%d encrypted=%d writes=%lu pairings=%lu rejected_peers=%lu\n",
                  started.load(), enabled.load(), enrolling.load(), connected.load(), encrypted.load(),
                  static_cast<unsigned long>(writes.load()), static_cast<unsigned long>(pairings.load()),
                  static_cast<unsigned long>(rejectedPeers.load()));
    if (enrolling.load()) Serial.printf("ingest passkey %06lu\n", static_cast<unsigned long>(passkey.load()));
}
}
