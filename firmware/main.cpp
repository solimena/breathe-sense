#include "device.hpp"
#include "radar.hpp"
#include <Wire.h>
#include <esp_task_wdt.h>
#include <esp_timer.h>

namespace device {
QueueHandle_t starts, observations, rawFrames, beats;
std::atomic<unsigned> stopRequest{0};
std::atomic<bool> returnPace{false};
std::atomic<uint32_t> recordingSession{0}, beatDrops{0};
namespace {
portMUX_TYPE latestLock = portMUX_INITIALIZER_UNLOCKED;
Snapshot latest;
std::atomic<float> ambient{NAN};
std::atomic<bool> fatal{false};
constexpr int ledPin = 1;
HardwareSerial uart(1);
RadarProvider radar;
SessionController controller(false);

void luxTask(void*) {
    Wire.begin(22, 23);
    Wire.setTimeOut(25);
    for (;;) {
        // BH1750 one-shot high resolution. Sample even when the LED is dark.
        Wire.beginTransmission(0x23);
        Wire.write(0x20);
        if (Wire.endTransmission() == 0) {
            vTaskDelay(pdMS_TO_TICKS(180));
            if (Wire.requestFrom(0x23, 2) == 2) {
                const unsigned high = Wire.read();
                const unsigned low = Wire.read();
                ambient = ((high << 8) | low) / 1.2f;
            } else ambient = NAN;
        } else ambient = NAN;
        vTaskDelay(pdMS_TO_TICKS(820));
    }
}

void controlTask(void*) {
    if (esp_task_wdt_add(nullptr) != ESP_OK) fatal = true;
    Snapshot current;
    Command settings;
    uint64_t lastLog = 0;
    uint32_t frameSequence = 0, dropped = 0, rawDropped = 0;
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        const auto now = clockMs();
        for (int i = 0; i < 768 && uart.available(); ++i) {
            const auto frame = radar.feed(uint8_t(uart.read()), now);
            if (frame.bytes && current.guide.active && settings.raw) {
                Raw raw{now, current.session, frame.sequence, frame.type, uint16_t(frame.size + 9), {}};
                memcpy(raw.bytes, frame.bytes, raw.size);
                if (xQueueSend(rawFrames, &raw, 0) != pdTRUE) ++rawDropped;
            }
        }
        Input in;
        Command requested;
        if (xQueueReceive(starts, &requested, 0) == pdTRUE && !current.guide.active) {
            settings = requested;
            in.start = in.consent = true;
        }
        const auto stop = stopRequest.exchange(0);
        in.stop = stop == 1;
        in.discomfort = stop == 2;
        in.fault = fatal.load();
        in.previousPace = returnPace.exchange(false);
        in.presence = radar.presence(now);
        in.lux = ambient.load();
        auto filtered = radar.estimate(now);
        in.rate = filtered.rate;
        in.phase = filtered.phase;
        in.cycles = filtered.cycles;
        const bool wasActive = current.guide.active;
        current.guide = controller.step(in, settings.config, now);
        // STOP and every supervisor termination arrive here before telemetry or storage.
        rgbLedWrite(ledPin, current.guide.rgb[0], current.guide.rgb[1], current.guide.rgb[2]);
        if (current.guide.reason == Reason::Started) {
            current.session = esp_random();
            if (!current.session) current.session = 1;
            current.record = settings.record;
            current.raw = settings.raw;
            current.duration = settings.config.duration;
            current.baseline = settings.config.baseline;
            current.post = settings.config.post;
            current.q = settings.config.q;
            current.authorizedPace = settings.config.pace;
            current.requestedTarget = settings.config.target;
            frameSequence = dropped = rawDropped = 0;
            beatDrops = 0;
            recordingSession = settings.record ? current.session : 0;
        }
        if (wasActive && !current.guide.active) {
            recordingSession = 0;
            bleDeactivate();
        }
        current.now = now;
        current.rate = radar.rate(now);
        current.radarHeart = radar.heart(now);
        current.phase = filtered.phase;
        current.estimate = filtered.rate;
        current.distance = radar.distance(now);
        current.filtered = filtered.filtered;
        current.vendorBreath = std::isfinite(filtered.filtered) ? radar.breath : missing();
        current.lux = in.lux;
        current.presence = in.presence;
        current.revision = radar.revision;
        current.malformed = radar.malformed;
        current.duplicates = radar.duplicates;
        current.gaps = radar.gaps;
        current.bleHeart = bleRate(now);
        current.dropped = dropped + beatDrops.load();
        current.rawDropped = rawDropped;
        if ((wasActive || current.guide.active) && current.record &&
            (now - lastLog >= 1000 || current.guide.reason != Reason::None ||
             current.guide.previousMode != current.guide.mode)) {
            current.sequence = ++frameSequence;
            lastLog = now;
            if (xQueueSend(observations, &current, 0) != pdTRUE) ++dropped;
        }
        portENTER_CRITICAL(&latestLock);
        latest = current;
        portEXIT_CRITICAL(&latestLock);
        esp_task_wdt_reset();
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(20));
    }
}
}

uint64_t clockMs() { return esp_timer_get_time() / 1000; }
Snapshot snapshot() {
    Snapshot copy;
    portENTER_CRITICAL(&latestLock);
    copy = latest;
    portEXIT_CRITICAL(&latestLock);
    return copy;
}
}

void setup() {
    using namespace device;
    rgbLedWrite(1, 0, 0, 0);
    Serial.begin(115200);
    uart.setRxBufferSize(4096);
    uart.begin(115200, SERIAL_8N1, 17, 16);
    starts = xQueueCreate(1, sizeof(Command));
    observations = xQueueCreate(64, sizeof(Snapshot));
    rawFrames = xQueueCreate(24, sizeof(Raw));
    beats = xQueueCreate(16, sizeof(BeatPacket));
    // A stalled control loop reboots into an explicitly dark, unauthorized state.
    const esp_task_wdt_config_t watchdog{1000, 0, true};
    if (esp_task_wdt_reconfigure(&watchdog) != ESP_OK && esp_task_wdt_init(&watchdog) != ESP_OK)
        fatal = true;
    if (!starts || !observations || !rawFrames || !beats ||
        xTaskCreate(controlTask, "control", 6144, nullptr, 5, nullptr) != pdPASS) {
        Serial.println("Control initialization failed. Unplug USB.");
        return;
    }
    xTaskCreate(luxTask, "lux", 3072, nullptr, 2, nullptr);
    xTaskCreate(runBle, "hrs", 6144, nullptr, 2, nullptr);
    if (xTaskCreate(usbService, "usb", 3072, nullptr, 3, nullptr) != pdPASS) {
        fatal = true;
        return;
    }
    xTaskCreate(runWeb, "web", 12288, nullptr, 1, nullptr);
}
void loop() { delay(1000); }
