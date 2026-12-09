#pragma once
// NVS-backed store for the one-shot standalone arm (core/standalone.hpp). Holds only the minimal
// versioned record: no recordings, no physiological data, no credentials.
#include <Preferences.h>
#include "standalone.hpp"

namespace device {
struct NvsStandaloneStore : bs::standalone::Store {
    bs::standalone::ReadResult read(bs::standalone::Record& out) override {
        Preferences prefs;
        if (!prefs.begin("bs_sa", true)) return bs::standalone::ReadResult::Absent;   // namespace never created: not armed
        const size_t size = prefs.getBytesLength("arm");
        bs::standalone::ReadResult result = bs::standalone::ReadResult::Absent;
        if (size == sizeof(out)) result = prefs.getBytes("arm", &out, sizeof(out)) == sizeof(out) ? bs::standalone::ReadResult::Ok : bs::standalone::ReadResult::Failed;
        else if (size) result = bs::standalone::ReadResult::Corrupt;
        prefs.end();
        return result;
    }
    bool write(const bs::standalone::Record& in) override {
        Preferences prefs;
        if (!prefs.begin("bs_sa", false)) return false;
        const bool ok = prefs.putBytes("arm", &in, sizeof(in)) == sizeof(in);
        prefs.end();
        return ok;
    }
    bool erase() override {
        Preferences prefs;
        if (!prefs.begin("bs_sa", false)) return false;
        const bool ok = !prefs.isKey("arm") || prefs.remove("arm");
        prefs.end();
        return ok;
    }
};
}  // namespace device
