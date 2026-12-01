#pragma once
#include <stdint.h>
#include "network_resources.h"
#include "wifi_configuration.h"
#include "wifi_startup_trace.h"
namespace network_service {
enum class Phase : uint8_t { disabled, prepared, starting, stopping, ready, failed };
struct Memory {
    uint32_t at_ms, internal, minimum, largest, dma, psram;
};
struct Status {
    Phase phase;
    int error;
    uint32_t clients, requests, rejected, max_loop_gap_us, tx_errors, worker_stack, http_stack;
    bool tx_stopped;
    char ip[16];
    Memory before, after, current;
    uint32_t ui_revision, max_clients;
    bool router_option_disabled, reset_pending;
    bool enabled, radio_on; // Persisted intent versus confirmed driver start.
    int power_error;
};
// Owner/setup only, before M5/ADC/Wi-Fi/DMX initialization. No credentials logged.
void prepare();
WifiConfiguration& configuration();
void setConfigurationBusy(bool busy);
// Owner/setup only. UI buffers must already be reserved. Worker owns all radio/HTTP.
void launch(Resources resources);
inline void launch(bool canvas_reserved) { launch(Resources::display(canvas_reserved)); }
// Local owner only; verified separate dmxwifi/enabled U8, absent => ON.
// Reject during startup/teardown or an approved credential transaction.
bool requestEnabled(bool enabled);
void ownerTick(int64_t now, uint32_t tx_errors, bool tx_stopped);
Status status();
Memory sampleMemory();
void resetOwnerGap();
const char* ssid();
const char* password();
const char* credentialMode();
uint32_t uiRevision();
// Local application owner only: mark a Wi-Fi-only factory reset for NEXT boot.
// Existing credentials remain active until the user invokes the existing Restart.
bool requestFactoryReset();
const char* phaseName(Phase phase);

#if defined(DMX_BOARD_ESP32LITE)
enum class Checkpoint : uint8_t {
    boot, before_reserve, after_reserve, ap, http, connected, request, disconnected, stopped,
    application, ws_connected, ws_synced, ws_channels, preset, backup, restore_denied,
    ws_disconnected, ws_reconnected, restart, count
};
struct MemoryPoint {
    Memory memory;
    uint32_t dma_free, occurrences;
};
struct DmxDiagnostics {
    bool sender, blackout, stopped;
    uint32_t errors, failures;
    uint64_t completed_frames;
};
struct LiteStatus {
    Status network;
    DmxDiagnostics dmx;
    MemoryPoint memory;
    bool worker_alive, http_alive, teardown_fault, factory_password;
    uint32_t sessions, max_sessions;
    int credentials_error;
    const char* failure_step;
    char ssid[33];
};
void prepareLocal(bool nvs_ready);
int requestFactoryRecovery();
int provisionLocal(const char* ssid, const char* password); // An absent SSID uses the board default.
int forgetLocal();
struct HardwareDiagnostics {
    enum class Pending : uint8_t { none, staged, unusable };
    const char* model = "";
    const char* config_detail = "";
    bool nvs_ready=false;
    uint32_t flash_configured = 0, flash_detected = 0;
    unsigned chip_revision = 0, restart_phase = 0, restart_reason = 0;
    int active_tx = -1, active_rx = -1, pending_tx = -1, pending_rx = -1;
    Pending pending = Pending::none;
};
void publishDmx(DmxDiagnostics data);
void publishHardware(HardwareDiagnostics data);
void recordApplicationResources();
void recordRestart();
LiteStatus liteStatus();
MemoryPoint memoryPoint(Checkpoint checkpoint);
const char* checkpointName(Checkpoint checkpoint);
#endif
}
