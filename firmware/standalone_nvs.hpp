#pragma once
// NVS-backed store for the persistent standalone policy (core/standalone.hpp). Holds only the minimal versioned
// record: no recordings, no physiological data, no credentials. The key is "policy"; a leftover one-shot "arm" blob
// of an earlier build lives under a different key and is simply ignored (no migration is needed or attempted).
//
// Uses the ESP-IDF NVS API directly so that "not found" (genuinely not armed) is never confused with a
// storage error: every other error is reported as Failed, which the boot decision treats as "storage unavailable"
// (the compiled-in profile still applies; storage is not a startup dependency). Writes and erases are committed and
// verified by a read-back in core/standalone.hpp (configure/clearPolicy).
#include <nvs.h>
#include <nvs_flash.h>
#include "standalone.hpp"

namespace device {
struct NvsStandaloneStore : bs::standalone::Store {
    static constexpr const char* space = "bs_sa";
    static constexpr const char* key = "policy";

    static bool ready() {
        const esp_err_t err = nvs_flash_init();   // idempotent after Arduino's own initialisation
        return err == ESP_OK;
    }
    bs::standalone::ReadResult read(bs::standalone::Record& out) override {
        if (!ready()) return bs::standalone::ReadResult::Failed;
        nvs_handle_t handle;
        esp_err_t err = nvs_open(space, NVS_READONLY, &handle);
        if (err == ESP_ERR_NVS_NOT_FOUND) return bs::standalone::ReadResult::Absent;   // namespace never written: no persisted policy
        if (err != ESP_OK) return bs::standalone::ReadResult::Failed;
        size_t size = 0;
        err = nvs_get_blob(handle, key, nullptr, &size);
        bs::standalone::ReadResult result;
        if (err == ESP_ERR_NVS_NOT_FOUND) result = bs::standalone::ReadResult::Absent;
        else if (err != ESP_OK) result = bs::standalone::ReadResult::Failed;
        else if (size != sizeof(out)) result = bs::standalone::ReadResult::Corrupt;
        else {
            bs::standalone::Record copy;
            size_t length = sizeof(copy);
            err = nvs_get_blob(handle, key, &copy, &length);
            if (err == ESP_OK && length == sizeof(copy)) { out = copy; result = bs::standalone::ReadResult::Ok; }
            else result = err == ESP_ERR_NVS_NOT_FOUND ? bs::standalone::ReadResult::Absent : bs::standalone::ReadResult::Failed;
        }
        nvs_close(handle);
        return result;
    }
    bool write(const bs::standalone::Record& in) override {
        if (!ready()) return false;
        nvs_handle_t handle;
        if (nvs_open(space, NVS_READWRITE, &handle) != ESP_OK) return false;
        bool ok = nvs_set_blob(handle, key, &in, sizeof(in)) == ESP_OK && nvs_commit(handle) == ESP_OK;
        nvs_close(handle);
        return ok;
    }
    bool erase() override {
        if (!ready()) return false;
        nvs_handle_t handle;
        const esp_err_t opened = nvs_open(space, NVS_READWRITE, &handle);
        if (opened != ESP_OK) return false;
        const esp_err_t removed = nvs_erase_key(handle, key);
        // NOT_FOUND is success only for the erase itself ("already gone"); the caller still reads back.
        bool ok = (removed == ESP_OK || removed == ESP_ERR_NVS_NOT_FOUND) && nvs_commit(handle) == ESP_OK;
        nvs_close(handle);
        return ok;
    }
};
}  // namespace device
