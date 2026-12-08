#pragma once
#include <Arduino.h>
#include <atomic>
#include "breathe.hpp"

namespace device {
using namespace bs;
uint64_t clockMs();

struct Command {
    Config config;
    bool record = false, raw = false;
};
struct Snapshot {
    uint64_t now = 0;
    uint32_t session = 0, sequence = 0, dropped = 0, rawDropped = 0, revision = 0;
    uint32_t malformed = 0, duplicates = 0, gaps = 0;
    Output guide;
    Metric rate, radarHeart, bleHeart, phase, estimate, distance;
    Presence presence = Presence::Unknown;
    double filtered = missing(), vendorBreath = missing(), lux = missing();
    bool record = false, raw = false;
    uint32_t duration = 0, baseline = 0, post = 0;
    double q = .5, authorizedPace = missing(), requestedTarget = missing();
};
struct Raw {
    uint64_t now;
    uint32_t session, sequence;
    uint16_t type, size;
    uint8_t bytes[521];
};
struct BeatPacket {
    uint64_t now = 0;
    uint32_t session = 0;
    HrsMeasurement measurement;
};
extern QueueHandle_t starts, observations, rawFrames, beats;
extern std::atomic<unsigned> stopRequest;
extern std::atomic<bool> returnPace;
extern std::atomic<uint32_t> recordingSession, beatDrops;
Snapshot snapshot();
void runWeb(void*);
void usbService(void*);
void runBle(void*);
Metric bleRate(uint64_t now);
void bleDeactivate();
bool scanBle();
bool selectBle(unsigned id);
String bleStatus();
}
