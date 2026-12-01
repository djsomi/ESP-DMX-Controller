#pragma once

#include <nvs.h>
#include "owner_timing.h"

namespace lite {
struct NvsStartup {
    esp_err_t result = ESP_ERR_INVALID_STATE;
    const char* step = "not_started";
    uint32_t offset = 0, size = 0;
    bool flash_encrypted = false;
    bool secure_boot = false;
    bool full_erase_blocked = false;
};
const NvsStartup& nvsStartup();

class NvsNamespace {
 public:
    NvsNamespace(const char* name, nvs_open_mode_t mode) : result(nvs_open(name, mode, &handle)) {}
    ~NvsNamespace() { if (result == ESP_OK) nvs_close(handle); }
    NvsNamespace(const NvsNamespace&) = delete;
    NvsNamespace& operator=(const NvsNamespace&) = delete;

    esp_err_t read(const char* key, void* data, size_t expected) const {
        owner_timing::Scope measure(owner_timing::Phase::nvs_read);
        if (result != ESP_OK) return result;
        size_t size = expected;
        const auto rc = nvs_get_blob(handle, key, data, &size);
        if (rc == ESP_ERR_NVS_INVALID_LENGTH || (rc == ESP_OK && size != expected))
            return ESP_ERR_INVALID_SIZE;
        return rc;
    }

    esp_err_t commit() const {
        owner_timing::Scope measure(owner_timing::Phase::nvs_commit);
        return nvs_commit(handle);
    }
    esp_err_t write(const char* key, const void* data, size_t size) const {
        owner_timing::Scope measure(owner_timing::Phase::nvs_write);
        return nvs_set_blob(handle,key,data,size);
    }
    esp_err_t erase(const char* key) const {
        owner_timing::Scope measure(owner_timing::Phase::nvs_write);
        return nvs_erase_key(handle,key);
    }

 private:
    nvs_handle_t handle = 0;

 public:
    const esp_err_t result;
    nvs_handle_t get() const { return handle; }
};
}  // namespace lite
