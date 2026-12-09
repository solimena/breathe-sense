#pragma once
// Recurring standalone USB startup (owner-approved direction, ADR-007 / ADR-006 Amendment 4). Host-testable core.
// A persistent POLICY, not a one-shot arm: the owner-approved bench profile (fixed pace, bounded duration, white/green
// bench palette, no recording, no adaptation) starts after every deliberate USB power-on without a computer, console,
// Wi-Fi, access code or dashboard action. Nothing here starts light by itself: decide() only answers "may the
// controller be started once for this boot, at this pace?". Reset reasons classify the boot; they never prove
// intent, so a cold power restoration cannot be told apart from a deliberate reconnect (documented hardware
// limitation). Only a power-on reset is eligible: watchdog, brownout, panic, software, external reset, deep sleep and
// unknown resets never start a session, and one decision per boot means STOP, discomfort, absence, deadline or a
// fault is never followed by an automatic restart while USB stays connected.
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace bs::standalone {

constexpr uint16_t magic = 0xB5A4, version = 3;   // v3: persistent policy (v1/v2 one-shot arms are invalid, fail closed)
constexpr uint16_t minPaceTenths = 60, maxPaceTenths = 300;   // 6..30 per minute

enum class ResetClass : uint8_t { PowerOn, Brownout, Watchdog, Software, Panic, DeepSleep, External, Unknown };
enum class ReadResult : uint8_t { Absent, Ok, Corrupt, Failed };
enum class BootReason : uint8_t {
    Authorized,             // compiled-in owner profile (no persisted record)
    AuthorizedPersisted,    // explicitly configured persisted policy
    AuthorizedStorageUnavailable,   // storage read failed: the compiled-in profile is used, storage is not required
    NotConfigured,          // no compiled-in profile and no persisted policy
    Disabled,               // the owner switched the profile off (persisted)
    IneligibleReset,        // watchdog, brownout, panic, software, external, deep-sleep or unknown reset
    InvalidRecord,          // readable but invalid: fail closed (dark) until rewritten
    InvalidPace
};

struct Record {
    uint16_t magic = standalone::magic, version = standalone::version;
    uint16_t paceTenths = 0;
    uint8_t enabled = 0, consent = 0;   // consent: the owner's explicit acceptance of this bounded profile and its disclosed risk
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
    const uint8_t b[] = {uint8_t(r.magic), uint8_t(r.magic >> 8), uint8_t(r.version), uint8_t(r.version >> 8),
                         uint8_t(r.paceTenths), uint8_t(r.paceTenths >> 8), r.enabled, r.consent};
    return crc32(b, sizeof b);
}
inline bool paceSupported(double pace) { return std::isfinite(pace) && pace >= 6 && pace <= 30; }

struct Store {
    virtual ~Store() = default;
    virtual ReadResult read(Record& out) = 0;
    virtual bool write(const Record& in) = 0;
    virtual bool erase() = 0;
};

// The build's owner-approved bench profile. `enabled` is false for a build that must not start by itself.
struct Profile {
    bool enabled = false;
    double pace = 12;   // engineering reference configuration: 12 breaths/min, 1:1 (not a therapeutic target)
};

struct Decision {
    BootReason reason = BootReason::NotConfigured;
    double pace = 0;   // valid only when authorized()
    bool authorized() const {
        return reason == BootReason::Authorized || reason == BootReason::AuthorizedPersisted ||
               reason == BootReason::AuthorizedStorageUnavailable;
    }
};

// Persists the owner's policy (enabled or disabled) with read-back verification. Enabling needs explicit consent
// and a supported pace. Not consumed by use: it applies to every later eligible boot until changed.
inline bool configure(Store& store, bool enabled, double pace, bool consent) {
    if (enabled && (!consent || !paceSupported(pace))) return false;
    Record r;
    r.paceTenths = static_cast<uint16_t>(std::lround((paceSupported(pace) ? pace : 12) * 10));
    r.enabled = enabled ? 1 : 0;
    r.consent = consent ? 1 : 0;
    r.crc = checksum(r);
    Record back;
    return store.write(r) && store.read(back) == ReadResult::Ok && back.crc == r.crc && back.enabled == r.enabled &&
           back.paceTenths == r.paceTenths;
}
// Removes the persisted policy: the build's compiled-in profile applies again.
inline bool clearPolicy(Store& store) {
    Record r;
    return store.erase() && store.read(r) == ReadResult::Absent;
}

// Boot decision. Only a power-on reset is eligible. Corrupt or invalid persisted data fails closed (the record
// is left in place for diagnosis and is repaired by configure()/clearPolicy()); an unreadable store is not a
// reason to refuse an ordinary start because storage is not a startup dependency.
inline Decision decide(Store& store, ResetClass reset, const Profile& profile) {
    if (reset != ResetClass::PowerOn) return {BootReason::IneligibleReset, 0};
    Record r;
    switch (store.read(r)) {
    case ReadResult::Absent:
        return profile.enabled && paceSupported(profile.pace) ? Decision{BootReason::Authorized, profile.pace}
                                                              : Decision{BootReason::NotConfigured, 0};
    case ReadResult::Failed:
        return profile.enabled && paceSupported(profile.pace) ? Decision{BootReason::AuthorizedStorageUnavailable, profile.pace}
                                                              : Decision{BootReason::NotConfigured, 0};
    case ReadResult::Corrupt: return {BootReason::InvalidRecord, 0};
    case ReadResult::Ok: break;
    }
    if (r.magic != magic || r.version != version || r.crc != checksum(r) || r.enabled > 1 || r.consent > 1)
        return {BootReason::InvalidRecord, 0};
    if (r.paceTenths < minPaceTenths || r.paceTenths > maxPaceTenths) return {BootReason::InvalidPace, 0};
    if (!r.enabled) return {BootReason::Disabled, 0};
    if (r.consent != 1) return {BootReason::InvalidRecord, 0};
    return {BootReason::AuthorizedPersisted, r.paceTenths / 10.0};
}


// ---- startup arbitration ----------------------------------------------------------------------------
// The boot authorization becomes a PENDING boot start. It does NOT wait for a BH1750 sample or a radar estimate
// (a missing lux reading selects the conservative ambient floor; fixed guidance needs no respiratory estimate).
// This state machine is the single owner of that pending state and of the priority between the boot start, a
// manual start, STOP and every cancellation; the firmware control loop calls decide() once per tick and the host
// tests drive the very same function. Every cancellation is permanent for that boot, so there is no restart.
enum class StartupOutcome : uint8_t { None, Pending, Started, Stopped, Disarmed, Fault, Absent, Timeout, Superseded, Rejected };
enum class StartSource : uint8_t { None, Boot, Manual };

struct StartupTick {
    uint64_t now = 0;
    bool stop = false, discomfort = false, fault = false, disarm = false, manualStart = false, sessionActive = false, absent = false;
};

class StartupArbiter {
public:
    static constexpr uint64_t deadlineMs = 3000;   // bounded initialization: the start must be issued within this time of boot
    void authorize(double pace, uint64_t bootNow) {
        pace_ = pace;
        deadline_ = bootNow + deadlineMs;
        outcome_ = StartupOutcome::Pending;
        issued_ = false;
    }
    bool pending() const { return outcome_ == StartupOutcome::Pending; }
    StartupOutcome outcome() const { return outcome_; }
    double pace() const { return pace_; }
    // Priority, highest first: STOP/discomfort, owner disable, fault, manual start (supersedes, never delayed),
    // a live session, confirmed absence, the deadline, and only then the start itself.
    StartSource decide(const StartupTick& t) {
        if (pending()) {
            if (t.stop || t.discomfort) outcome_ = StartupOutcome::Stopped;
            else if (t.disarm) outcome_ = StartupOutcome::Disarmed;
            else if (t.fault) outcome_ = StartupOutcome::Fault;
            else if (t.manualStart || t.sessionActive) outcome_ = StartupOutcome::Superseded;
            else if (t.absent) outcome_ = StartupOutcome::Absent;
            else if (t.now >= deadline_) outcome_ = StartupOutcome::Timeout;
            else {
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
    // Explicit cancellation from the disable path (also reflected by decide() through the tick flag).
    void cancel(StartupOutcome why) { if (pending()) outcome_ = why; }
private:
    double pace_ = 0;
    uint64_t deadline_ = 0;
    StartupOutcome outcome_ = StartupOutcome::None;
    bool issued_ = false;
};

}  // namespace bs::standalone
