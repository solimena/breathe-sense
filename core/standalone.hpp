#pragma once
// One-shot standalone fixed-guidance preauthorization (issue #23, ADR-007 proposal). Host-testable core:
// a minimal versioned record behind an abstract store, and the boot decision. It never starts light by
// itself: it only answers "may the controller be started once, at this accepted fixed pace?" and
// only after the arm was consumed AND the consumption was read back. Reset reasons classify the boot;
// they never prove intent, so an eligible cold boot cannot be told apart from power restoration.
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace bs::standalone {

constexpr uint16_t magic = 0xB5A3, version = 2;   // v2: 32-bit build identity; v1 records are refused (dark)
constexpr uint16_t minPaceTenths = 60, maxPaceTenths = 300;   // 6..30 per minute, no default

enum class ResetClass : uint8_t { PowerOn, Brownout, Watchdog, Software, Panic, DeepSleep, External, Unknown };
enum class ReadResult : uint8_t { Absent, Ok, Corrupt, Failed };
enum class BootReason : uint8_t {
    Authorized, NotArmed, IneligibleReset, InvalidRecord, IncompatibleFirmware, InvalidPace, PersistenceFailure, ConsumeNotVerified, LuxUnavailable
};

struct Record {
    uint16_t magic = standalone::magic, version = standalone::version;
    uint32_t firmware = 0;   // build identity (see device::firmwareId); a different build never consumes an arm
    uint16_t paceTenths = 0;
    uint8_t consent = 0, reserved = 0;   // consent: the owner's explicit acceptance of this bounded session and its disclosed risk
    uint32_t crc = 0;
};

inline uint32_t crc32(const uint8_t* data, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) {
        c ^= data[i];
        for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}
inline uint32_t checksum(const Record& r) {
    const uint8_t b[] = {uint8_t(r.magic), uint8_t(r.magic >> 8), uint8_t(r.version), uint8_t(r.version >> 8), uint8_t(r.firmware),
                         uint8_t(r.firmware >> 8), uint8_t(r.firmware >> 16), uint8_t(r.firmware >> 24), uint8_t(r.paceTenths),
                         uint8_t(r.paceTenths >> 8), r.consent, r.reserved};
    return crc32(b, sizeof b);
}
inline bool paceSupported(double pace) { return std::isfinite(pace) && pace >= 6 && pace <= 30; }

struct Store {
    virtual ~Store() = default;
    virtual ReadResult read(Record& out) = 0;
    virtual bool write(const Record& in) = 0;
    virtual bool erase() = 0;
};

struct Decision {
    BootReason reason = BootReason::NotArmed;
    double pace = 0;   // valid only when reason == Authorized
    bool authorized() const { return reason == BootReason::Authorized; }
};

// Arms the NEXT eligible cold power-on. Requires explicit consent; verifies by reading back.
inline bool arm(Store& store, double pace, uint32_t firmware, bool consent) {
    if (!consent || !paceSupported(pace)) return false;
    Record r;
    r.firmware = firmware;
    r.paceTenths = static_cast<uint16_t>(std::lround(pace * 10));
    r.consent = 1;
    r.crc = checksum(r);
    Record back;
    return store.write(r) && store.read(back) == ReadResult::Ok && back.crc == r.crc && back.paceTenths == r.paceTenths;
}
inline bool disarm(Store& store) {
    Record r;
    return store.erase() && store.read(r) == ReadResult::Absent;
}

// Boot decision. Any uncertainty returns a dark reason. The record is consumed (erased and verified
// gone) BEFORE Authorized is returned, so a session can never restart from the same arm.
inline Decision decide(Store& store, ResetClass reset, uint32_t firmware) {
    if (reset != ResetClass::PowerOn) return {BootReason::IneligibleReset, 0};   // arm kept for a later eligible boot, nothing starts
    Record r;
    switch (store.read(r)) {
    case ReadResult::Absent: return {BootReason::NotArmed, 0};
    case ReadResult::Failed: return {BootReason::PersistenceFailure, 0};
    case ReadResult::Corrupt: store.erase(); return {BootReason::InvalidRecord, 0};
    case ReadResult::Ok: break;
    }
    const bool valid = r.magic == magic && r.version == version && r.consent == 1 && r.crc == checksum(r);
    if (!valid) { store.erase(); return {BootReason::InvalidRecord, 0}; }
    if (r.firmware != firmware) { store.erase(); return {BootReason::IncompatibleFirmware, 0}; }
    if (r.paceTenths < minPaceTenths || r.paceTenths > maxPaceTenths) { store.erase(); return {BootReason::InvalidPace, 0}; }
    if (!store.erase()) return {BootReason::PersistenceFailure, 0};
    Record check;
    if (store.read(check) != ReadResult::Absent) return {BootReason::ConsumeNotVerified, 0};
    return {BootReason::Authorized, r.paceTenths / 10.0};
}


// ---- startup arbitration ----------------------------------------------------------------------------
// The consumed authorization becomes a PENDING boot start that waits for a fresh BH1750 reading. This
// state machine is the single owner of that pending state and of the priority between the boot start,
// a manual start, STOP and every cancellation; the firmware control loop calls decide() once per tick
// and the host tests drive the very same function. STOP does not touch a persisted next-boot arm (only an
// explicit disarm does); it cancels a pending boot authorization permanently, so no later reading restarts it.
enum class StartupOutcome : uint8_t { None, Pending, Started, Stopped, Disarmed, Fault, Absent, Timeout, Superseded, Rejected };
enum class StartSource : uint8_t { None, Boot, Manual };

struct StartupTick {
    uint64_t now = 0;
    bool stop = false, discomfort = false, fault = false, disarm = false, manualStart = false, sessionActive = false, absent = false;
    bool luxValid = false;   // newest BH1750 sample succeeded and is finite
    uint64_t luxAgeMs = 0;   // age of that sample
};

class StartupArbiter {
public:
    static constexpr uint64_t deadlineMs = 3000, maxLuxAgeMs = 2500;
    void authorize(double pace, uint64_t bootNow) {
        pace_ = pace;
        deadline_ = bootNow + deadlineMs;
        outcome_ = StartupOutcome::Pending;
        issued_ = false;
    }
    bool pending() const { return outcome_ == StartupOutcome::Pending; }
    StartupOutcome outcome() const { return outcome_; }
    double pace() const { return pace_; }
    // Priority, highest first: STOP/discomfort, explicit disarm, fault, manual start (supersedes, never
    // delayed), a live session, confirmed absence, the deadline, and only then a fresh credible reading.
    StartSource decide(const StartupTick& t) {
        if (pending()) {
            if (t.stop || t.discomfort) outcome_ = StartupOutcome::Stopped;
            else if (t.disarm) outcome_ = StartupOutcome::Disarmed;
            else if (t.fault) outcome_ = StartupOutcome::Fault;
            else if (t.manualStart || t.sessionActive) outcome_ = StartupOutcome::Superseded;
            else if (t.absent) outcome_ = StartupOutcome::Absent;
            else if (t.now >= deadline_) outcome_ = StartupOutcome::Timeout;
            else if (t.luxValid && t.luxAgeMs <= maxLuxAgeMs) {
                issued_ = true;
                return StartSource::Boot;
            }
        }
        return t.manualStart ? StartSource::Manual : StartSource::None;
    }
    // Called with the controller's verdict for the tick in which Boot was returned.
    void result(bool accepted) {
        if (!issued_) return;
        issued_ = false;
        outcome_ = accepted ? StartupOutcome::Started : StartupOutcome::Rejected;
    }
    // Explicit cancellation from the disarm path (also reflected by decide() through the tick flag).
    void cancel(StartupOutcome why) { if (pending()) outcome_ = why; }
private:
    double pace_ = 0;
    uint64_t deadline_ = 0;
    StartupOutcome outcome_ = StartupOutcome::None;
    bool issued_ = false;
};

}  // namespace bs::standalone
