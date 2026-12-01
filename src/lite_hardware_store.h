#pragma once

#include "lite_hardware_config.h"
#include "lite_nvs.h"

namespace lite {
class HardwareStore {
 public:
    enum class State { defaults, stored, invalid, error };
    struct Read {
        State state;
        esp_err_t result;
        const char* detail;
        HardwareConfig config;
        bool usable() const { return state == State::defaults || state == State::stored; }
    };

    Read load() const { return read(config_key); }
    Read pending() const { return read(pending_key); }

    esp_err_t save(HardwareConfig config) const {
        if (validateHardware(config)) return ESP_ERR_INVALID_ARG;
        const auto active = load();
        if (!active.usable()) return active.result;  // A corrupt active record needs explicit reset.
        return write(pending_key, config);
    }

    esp_err_t reset() const { return write(pending_key, hardware_defaults); }
    esp_err_t cancel() const { return erase(pending_key); }

    // Only after the existing maintenance path has finished zeroing/quiescing.
    // Each update is a single NVS key. An interrupted cleanup can leave an
    // already-applied pending record; applying that same value is idempotent.
    esp_err_t applyPending() const {
        const auto next = pending();
        if (!next.usable() || next.state == State::defaults) return next.result;
        const auto rc = sameHardware(next.config, hardware_defaults)
            ? erase(config_key) : write(config_key, next.config);
        return rc == ESP_OK ? erase(pending_key) : rc;
    }

 private:
    static Read read(const char* key) {
        NvsNamespace nvs(namespace_name, NVS_READONLY);
        uint8_t data[hardware_record_size]{};
        const auto rc = nvs.read(key, data, sizeof(data));
        if (rc == ESP_ERR_NVS_NOT_FOUND)
            return {State::defaults, ESP_OK, "absent", hardware_defaults};
        if (rc != ESP_OK) {
            const bool corrupt = rc == ESP_ERR_INVALID_SIZE || rc == ESP_ERR_NVS_TYPE_MISMATCH;
            return {corrupt ? State::invalid : State::error, rc, "read", {}};
        }
        HardwareConfig decoded{};
        if (const char* error = decodeHardware(data, decoded))
            return {State::invalid, ESP_ERR_INVALID_STATE, error, {}};
        return {State::stored, ESP_OK, "verified", decoded};
    }

    static esp_err_t write(const char* key, HardwareConfig config) {
        const auto previous = read(key);
        if (previous.state == State::error) return previous.result;
        if (previous.state == State::stored && sameHardware(previous.config, config)) return ESP_OK;
        NvsNamespace nvs(namespace_name, NVS_READWRITE);
        if (nvs.result != ESP_OK) return nvs.result;
        uint8_t data[hardware_record_size];
        encodeHardware(config, data);
        auto rc = nvs.write(key, data, sizeof(data));
        if (rc != ESP_OK) return rc;
        if ((rc = nvs.commit()) != ESP_OK) return rc;
        const auto verified = read(key);
        if (!verified.usable()) return verified.result;
        return verified.state == State::stored && sameHardware(verified.config, config)
            ? ESP_OK : ESP_ERR_INVALID_STATE;
    }

    static esp_err_t erase(const char* key) {
        const auto previous = read(key);
        if (previous.state == State::defaults) return ESP_OK;
        if (previous.state == State::error) return previous.result;
        NvsNamespace nvs(namespace_name, NVS_READWRITE);
        if (nvs.result != ESP_OK) return nvs.result;
        auto rc = nvs.erase(key);
        if (rc != ESP_OK) return rc;
        if ((rc = nvs.commit()) != ESP_OK) return rc;
        const auto verified = read(key);
        if (!verified.usable()) return verified.result;
        return verified.state == State::defaults ? ESP_OK : ESP_ERR_INVALID_STATE;
    }

    static constexpr const char* namespace_name = "dmxhw";
    static constexpr const char* config_key = "config";
    static constexpr const char* pending_key = "pending";
};
}  // namespace lite
