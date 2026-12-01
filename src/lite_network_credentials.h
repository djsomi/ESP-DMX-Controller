#pragma once

#include "wifi_credential_transaction.h"

namespace lite_network {
constexpr const char* key = "lite_ap";
constexpr const char* default_prefix = softap_policy::lite_prefix;
constexpr char legacy_prefix[] = "ESP-DMX-Lite-";

inline bool makeCredentials(const char* ssid, const char* password, softap_policy::Credentials& out) {
    if (!ssid || !password || !softap_policy::validSsid(ssid, strlen(ssid) + 1) ||
        !softap_policy::validPassword(password, strlen(password) + 1)) return false;
    out = {};
    strcpy(out.ssid, ssid);
    strcpy(out.pass, password);
    out.version = 2;
    out.origin = softap_policy::Origin::custom;
    return true;
}

enum class Load { missing, invalid, error, ready };
inline Load load(wifi_credentials::Store& store, const uint8_t mac[6], softap_policy::Credentials& out) {
    softap_policy::Credentials blob{};
    size_t size = 0;
    const auto rc = store.read(key, &blob, sizeof(blob), size);
    const bool valid = rc == wifi_credentials::Store::Read::found && size == sizeof(blob) &&
        softap_policy::select(&blob, size, true, false, mac, out, softap_policy::Profile::lite) == softap_policy::Decision::keep;
    WifiConfiguration::erase(&blob, sizeof(blob));
    if (valid) return Load::ready;
    WifiConfiguration::erase(&out, sizeof(out));
    return rc == wifi_credentials::Store::Read::missing ? Load::missing :
        rc == wifi_credentials::Store::Read::error ? Load::error : Load::invalid;
}

inline bool save(wifi_credentials::Store& store, const softap_policy::Credentials& candidate) {
    return store.write(key, &candidate, sizeof(candidate)) &&
        wifi_credentials::verify(store, key, &candidate, sizeof(candidate));
}

inline bool forget(wifi_credentials::Store& store) {
    return wifi_credentials::eraseVerified(store, key);
}
}
