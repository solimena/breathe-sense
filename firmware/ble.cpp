#include "device.hpp"
#include <NimBLEDevice.h>

namespace device {
namespace {
constexpr unsigned limit = 12;
struct Candidate {
    NimBLEAddress address;
    bool hrs = false;
    char name[32]{};
};
Candidate candidates[limit];
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
HeartRateProvider provider;
unsigned count = 0, request = 0, generation = 0, malformed = 0;
bool scanning = false;
const char* status = "disabled";

void changeStatus(const char* value) {
    portENTER_CRITICAL(&lock);
    status = value;
    portEXIT_CRITICAL(&lock);
}

class Discovery : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice* advertised) override {
        const auto address = advertised->getAddress();
        const auto name = advertised->getName();
        const bool hrs = advertised->isAdvertisingService(NimBLEUUID(uint16_t(0x180d)));
        portENTER_CRITICAL(&lock);
        unsigned slot = 0;
        while (slot < count && candidates[slot].address != address) ++slot;
        if (slot == limit && hrs) {
            for (unsigned i = 0; i < count; ++i) {
                if (!candidates[i].hrs) { slot = i; break; }
            }
        }
        if (slot < limit) {
            candidates[slot].address = address;
            candidates[slot].hrs |= hrs;
            if (!name.empty()) {
                const auto size = std::min(name.size(), sizeof(candidates[slot].name) - 1);
                memcpy(candidates[slot].name, name.data(), size);
                candidates[slot].name[size] = 0;
            }
            if (slot == count) ++count;
        }
        portEXIT_CRITICAL(&lock);
    }
    void onScanEnd(const NimBLEScanResults&, int) override {
        portENTER_CRITICAL(&lock);
        scanning = false;
        status = "select";
        portEXIT_CRITICAL(&lock);
    }
} discovery;

class Connection : public NimBLEClientCallbacks {
    void onDisconnect(NimBLEClient*, int) override {
        portENTER_CRITICAL(&lock);
        provider.disconnect();
        status = "disconnected";
        portEXIT_CRITICAL(&lock);
    }
} connection;

void notification(NimBLERemoteCharacteristic*, uint8_t* data, size_t length, bool) {
    BeatPacket packet;
    packet.now = clockMs();
    packet.session = recordingSession.load();
    portENTER_CRITICAL(&lock);
    const bool parsed = provider.packet(data, length, packet.now);
    if (parsed) packet.measurement = provider.measurement();
    else ++malformed;
    portEXIT_CRITICAL(&lock);
    if (parsed && packet.session && xQueueSend(beats, &packet, 0) != pdTRUE)
        ++beatDrops;
}

void quoted(String& out, const char* name) {
    out += '"';
    for (; *name; ++name) {
        const auto c = static_cast<uint8_t>(*name);
        if (c >= 32 && c < 127) {
            if (c == '"' || c == '\\') out += '\\';
            out += char(c);
        }
    }
    out += '"';
}
}

Metric bleRate(uint64_t now) {
    portENTER_CRITICAL(&lock);
    const auto value = provider.rate(now);
    portEXIT_CRITICAL(&lock);
    return value;
}

// The BLE task sleeps (blocked on a notification, no polling wakeups) until a scan/selection/disable request arrives or,
// once the stack has been explicitly initialized, polls at 10 Hz as before. The stack is never initialized by default.
void wakeBle() { if (bleTask) xTaskNotifyGive(bleTask); }

void bleDeactivate() {
    portENTER_CRITICAL(&lock);
    ++generation;
    request = limit + 2;
    provider.disconnect();
    status = "disabled";
    portEXIT_CRITICAL(&lock);
    wakeBle();
}

bool scanBle() {
    portENTER_CRITICAL(&lock);
    const bool allowed = !scanning;
    if (allowed) request = limit + 1;
    portEXIT_CRITICAL(&lock);
    if (allowed) wakeBle();
    return allowed;
}

bool selectBle(unsigned id) {
    portENTER_CRITICAL(&lock);
    const bool allowed = id && id <= count && !scanning;
    if (allowed) request = id;
    portEXIT_CRITICAL(&lock);
    if (allowed) wakeBle();
    return allowed;
}

String bleStatus() {
    Candidate copy[limit];
    portENTER_CRITICAL(&lock);
    const auto size = count;
    const auto phase = status;
    const auto bad = malformed;
    for (unsigned i = 0; i < size; ++i) copy[i] = candidates[i];
    portEXIT_CRITICAL(&lock);
    String out = "{\"status\":\"";
    out += phase;
    out += "\",\"malformed\":" + String(bad) + ",\"candidates\":[";
    for (unsigned i = 0; i < size; ++i) {
        if (i) out += ',';
        out += "{\"id\":" + String(i + 1) + ",\"label\":";
        quoted(out, copy[i].name[0] ? copy[i].name : "Unnamed");
        out += copy[i].hrs ? ",\"advertisesHrs\":true}" : ",\"advertisesHrs\":false}";
    }
    out += "]}";
    return out;
}

void runBle(void*) {
    NimBLEClient* client = nullptr;
    NimBLEScan* scan = nullptr;
    NimBLEAddress peer;
    bool authorized = false, hadConnection = false;
    unsigned attempts = 0;
    uint64_t retryAt = 0;
    constexpr unsigned backoff[] = {1000, 2000, 4000, 8000, 15000};
    for (;;) {
        ++wakesBle;
        portENTER_CRITICAL(&lock);
        const auto action = request;
        const auto permit = generation;
        request = 0;
        if (action && action <= count) peer = candidates[action - 1].address;
        portEXIT_CRITICAL(&lock);
        if (action == limit + 2 && !client) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);   // nothing was ever initialized: sleep until the next request
            continue;
        }
        if (action && !client) {
            NimBLEDevice::init("");
            client = NimBLEDevice::createClient();
            if (client) {
                client->setClientCallbacks(&connection, false);
                client->setConnectTimeout(3000);
            }
            scan = NimBLEDevice::getScan();
            scan->setActiveScan(true);
            scan->setMaxResults(0);
            scan->setScanCallbacks(&discovery);
        }
        if (action && client) {
            if (scan->isScanning()) scan->stop();
            if (client->isConnected()) client->disconnect();
            portENTER_CRITICAL(&lock);
            provider.disconnect();
            portEXIT_CRITICAL(&lock);
            authorized = action <= limit;
            hadConnection = false;
            attempts = 0;
            retryAt = clockMs();
            if (action >= limit + 1) {
                portENTER_CRITICAL(&lock);
                count = 0;
                for (auto& candidate : candidates) candidate = {};
                scanning = action == limit + 1;
                status = scanning ? "scanning" : "disabled";
                portEXIT_CRITICAL(&lock);
                if (action == limit + 1 && !scan->start(15000, false, true)) {
                    portENTER_CRITICAL(&lock);
                    scanning = false;
                    status = "scan_failed";
                    portEXIT_CRITICAL(&lock);
                }
            }
        }
        if (client && authorized && hadConnection && !client->isConnected()) {
            hadConnection = false;
            // Unresolved private/rotating identities require a new selection.
            if (peer.getType() != BLE_ADDR_PUBLIC || !snapshot().guide.active) {
                authorized = false;
                changeStatus("reselect");
            } else retryAt = clockMs() + backoff[0];
        }
        if (client && authorized && !client->isConnected() && clockMs() >= retryAt) {
            changeStatus("connecting");
            bool supported = false;
            if (client->connect(peer)) {
                auto* service = client->getService(NimBLEUUID(uint16_t(0x180d)));
                auto* hr = service ? service->getCharacteristic(NimBLEUUID(uint16_t(0x2a37))) : nullptr;
                portENTER_CRITICAL(&lock);
                const bool allowed = generation == permit;
                if (allowed) provider.connect();
                portEXIT_CRITICAL(&lock);
                supported = allowed && hr && hr->canNotify() && hr->subscribe(true, notification);
                if (!supported) {
                    client->disconnect();
                    authorized = false;
                    changeStatus("unsupported_or_cancelled");
                }
            } else if (peer.getType() != BLE_ADDR_PUBLIC || !snapshot().guide.active ||
                       attempts == std::size(backoff)) {
                authorized = false;
                changeStatus("reselect");
            } else {
                retryAt = clockMs() + backoff[attempts++];
                changeStatus("retry_wait");
            }
            if (supported) {
                hadConnection = true;
                attempts = 1;
                changeStatus("connected");
            }
        }
        if (client) vTaskDelay(pdMS_TO_TICKS(100));        // stack initialized by an explicit request: poll as before
        else ulTaskNotifyTake(pdTRUE, portMAX_DELAY);       // default: no wakeups at all until a request arrives
    }
}
}
