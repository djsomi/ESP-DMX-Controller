#include <Arduino.h>
#include <esp_flash.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>

#include "controller_runtime.h"
#include "boot_wifi_recovery.h"
#include "dmx_hardware.h"
#include "dmx_transport_esp_dmx.h"
#include "firmware_version.h"
#include "lite_hardware_store.h"
#include "preset_store.h"
#include "serial_console.h"
#include "lite_network_credentials.h"
#include "maintenance_transport.h"
#include "network_service.h"
#include "owner_timing.h"
#include "websocket_service.h"

#if defined(BOARD_HAS_PSRAM) || defined(CONFIG_SPIRAM_BOOT_INIT) || defined(ESP32S3) || (ARDUINO_USB_CDC_ON_BOOT != 0)
#error "Lite must use the classic ESP32 USB-UART profile"
#endif

namespace owner_timing {
Timing& stats() { static Timing timing; return timing; }
}

namespace {
using owner_timing::Phase;
using owner_timing::Scope;
using websocket_bridge::HardwareAction;

static_assert(lite::hardware_defaults.tx == DMX_TX_PIN && lite::hardware_defaults.rx == DMX_RX_PIN &&
              lite::hardware_defaults.enable == DMX_EN_PIN && lite::hardware_defaults.uart == dmxPort,
              "Lite hardware defaults differ from the selected profile");
PresetStore storage;
lite::HardwareStore hardware_store;
lite::HardwareConfig active_config{};
DmxController controller(storage);
CommandDispatcher dispatcher(controller);
EspDmxTransportDriver driver(dmxPort);
DmxTransport transport(driver);
ControllerRuntime runtime(controller, dispatcher, transport);
QueueHandle_t driver_queue = nullptr;
esp_err_t startup_status = ESP_ERR_INVALID_STATE;
const char* transmitter_step = "not_started";
bool driver_installed = false;
network_service::HardwareDiagnostics hardware_diagnostics;
esp_err_t restart_config_result = ESP_OK;

class RestartBackend final : public DeviceMaintenance::Backend {
 public:
    bool busy() override { return dispatcher.pending() != 0; }
    void begin(bool) override {
        network_service::recordRestart();
        shutdown_.begin();
    }
    DeviceMaintenance::Step zeroFrame(int64_t now) override { return shutdown_.zeroFrame(now); }
    DeviceMaintenance::Step quiesce(int64_t now) override {
        return driver_installed ? shutdown_.quiesce(now) : DeviceMaintenance::Step::ready;
    }
    void execute(DeviceMaintenance::Action action) override {
        if (action != DeviceMaintenance::Action::restart) return;
        // Without NVS there is nothing to apply. A quiescent restart may still
        // retry device initialization; it cannot activate an unchecked record.
        if (lite::nvsStartup().result == ESP_OK)
            restart_config_result = hardware_store.applyPending();
        if (restart_config_result == ESP_OK) esp_restart();
    }
 private:
    MaintenanceTransport shutdown_{transport};
};
RestartBackend restart_backend;
DeviceMaintenance maintenance(restart_backend);
BootWifiRecovery wifi_recovery;
bool remote_restart=false, remote_stopping=false;
uint32_t remote_restart_ms=0;

using Console=usb_console::Console;
void consoleReport(Console::Report report);
const char* consoleGuard();
bool consoleRecovery(const char* line);
Console console(controller,dispatcher,consoleReport,consoleGuard,consoleRecovery,
    "chip | wifi start | wifi stop | wifi forget\n"
    "wifi provision-default <password> | wifi provision <suffix> <password>\n"
    "hw show | hw validate <tx> <rx> -1 1 auto | hw save <tx> <rx> -1 1 auto\n"
    "hw reset | hw cancel\n");

void networkStatus() {
    const auto report = network_service::liteStatus();
    const auto& n = report.network;
    console.reply("wifi=%s error=%s step=%s credentials=%s ssid=%s ip=%s radio=%u dhcp_no_router=%u factory_password=%u\n"
          "worker=%u http=%u teardown_fault=%u stations=%u/%u sessions=%u/%u requests=%u rejected=%u"
          " worker_stack_hwm=%u http_stack_hwm=%u owner_max_gap_us=%u\n",
          network_service::phaseName(n.phase), esp_err_to_name(n.error),
          report.failure_step, esp_err_to_name(report.credentials_error), report.ssid, n.ip,
          unsigned(n.radio_on), unsigned(n.router_option_disabled),unsigned(report.factory_password),unsigned(report.worker_alive),
          unsigned(report.http_alive), unsigned(report.teardown_fault),
          unsigned(n.clients), unsigned(n.max_clients), unsigned(report.sessions), unsigned(report.max_sessions),
          unsigned(n.requests), unsigned(n.rejected), unsigned(n.worker_stack), unsigned(n.http_stack),
          unsigned(n.max_loop_gap_us));
}

void networkMemory(bool application) {
    const auto report = network_service::liteStatus();
    const auto& m = report.memory.memory;
    console.reply("now ms=%u internal=%u min=%u largest=%u dma_free=%u dma_largest=%u worker_stack=%u http_stack=%u\n",
          unsigned(m.at_ms), unsigned(m.internal), unsigned(m.minimum), unsigned(m.largest),
          unsigned(report.memory.dma_free), unsigned(m.dma), unsigned(report.network.worker_stack),
          unsigned(report.network.http_stack));
    using Point = network_service::Checkpoint;
    constexpr unsigned split = static_cast<unsigned>(Point::application);
    const unsigned first = application ? split : 0;
    const unsigned end = application ? static_cast<unsigned>(Point::count) : split;
    for (unsigned i = first; i < end; ++i) {
        const auto name = static_cast<Point>(i);
        const auto sample = network_service::memoryPoint(name);
        if(!console.append("%s n=%u ms=%u internal=%u min=%u largest=%u dma_free=%u dma_largest=%u\n",
            network_service::checkpointName(name), unsigned(sample.occurrences), unsigned(sample.memory.at_ms),
            unsigned(sample.memory.internal), unsigned(sample.memory.minimum), unsigned(sample.memory.largest),
            unsigned(sample.dma_free), unsigned(sample.memory.dma)))break;
    }
}

void latencyStatus() {
    const auto& t=owner_timing::stats();
    const auto rate=t.frame_fifo.last?1000000000U/t.frame_fifo.last:0;
    static const char* const names[]={"dmx","diagnostics","bridge","snapshot","dispatch","save","load","delete","rename",
        "archive_read","archive_json","nvs_read","nvs_write","nvs_commit","serial","format","hardware","wifi"};
    static_assert(sizeof(names)/sizeof(names[0])==unsigned(Phase::count),"Every phase needs a serial label");
    const char* peak=t.peak_phase==Phase::count?"none":names[unsigned(t.peak_phase)];
    console.reply("latency us epoch=%u loop=%u/%u/%u work=%u/%u/%u peak_at=%llu peak_work=%u peak_outside=%u peak_phase=%s/%u gaps=%u,%u,%u,%u\n"
          "frames first_fifo=%u/%u/%u observed=%u/%u/%u long_gt_50ms=%u recent_millihz=%u frame_peak_at=%llu\n",
          unsigned(t.epoch),unsigned(t.loop.count),unsigned(t.loop.last),unsigned(t.loop.maximum),
          unsigned(t.work.count),unsigned(t.work.last),unsigned(t.work.maximum),
          static_cast<unsigned long long>(t.peak_at_us),unsigned(t.peak_work),unsigned(t.peak_outside_work),peak,unsigned(t.peak_phase_us),
          unsigned(t.gaps[0]),unsigned(t.gaps[1]),unsigned(t.gaps[2]),unsigned(t.gaps[3]),
          unsigned(t.frame_fifo.count),unsigned(t.frame_fifo.last),unsigned(t.frame_fifo.maximum),
          unsigned(t.frame_observed.count),unsigned(t.frame_observed.last),unsigned(t.frame_observed.maximum),
          unsigned(t.long_frames),unsigned(rate),static_cast<unsigned long long>(t.frame_peak_at_us));
    for(unsigned i=0;i<unsigned(Phase::count);++i){
        const auto& sample=t.phases[i];
        if(!console.append("%s=%u/%u/%u\n",names[i],
            unsigned(sample.count),unsigned(sample.last),unsigned(sample.maximum)))break;
    }
}

void provision(const char* args, bool use_default) {
    Scope measure(Phase::wifi);
    char ssid[33]{};
    const char* password=args;
    if (!use_default) {
        const char* separator = strchr(args, ' ');
        const size_t prefix = sizeof(lite_network::legacy_prefix)-1;
        if (!separator || separator == args || size_t(separator - args) > 32-prefix) {
            console.reply("ERR use wifi provision <suffix> <password> while Wi-Fi is OFF\n");
            return;
        }
        memcpy(ssid,lite_network::legacy_prefix,prefix);
        for (const char* p=args; p<separator; ++p) {
            const char c=*p;
            if (!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_')) {
                console.reply("ERR use letters, digits, hyphens or underscores in the suffix\n");return;
            }
        }
        memcpy(ssid+prefix,args,size_t(separator-args));
        password=separator+1;
    }
    const int rc = network_service::provisionLocal(use_default?nullptr:ssid,password);
    if (rc == ESP_OK) console.reply("OK credentials stored; use wifi start\n");
    else console.reply("ERR provisioning %s; use wifi status\n", esp_err_to_name(rc));
}

void status() {
    const auto& build = firmware_build::info();
    uint32_t configured = 0, detected = 0;
    const auto configured_rc = esp_flash_get_size(nullptr, &configured);
    const auto detected_rc = esp_flash_get_physical_size(nullptr, &detected);
    constexpr uint32_t internal = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    constexpr uint32_t dma = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA;
    const auto& nvs = lite::nvsStartup();
    console.reply("ESP DMX Controller | Lite Edition\nversion=%s dev=%s profile=%s dmx=%s init=%s nvs=%s\n"
          "flash_bytes configured=%u detected=%u rc=%d/%d psram_physical=unverified\n"
          "heap_internal free=%u min=%u largest=%u dma_largest=%u\n",
          build.version, build.build_id, build.environment, transmitter_step,
          esp_err_to_name(startup_status), esp_err_to_name(nvs.result), unsigned(configured), unsigned(detected),
          int(configured_rc), int(detected_rc), unsigned(heap_caps_get_free_size(internal)),
          unsigned(heap_caps_get_minimum_free_size(internal)),
          unsigned(heap_caps_get_largest_free_block(internal)),
          unsigned(heap_caps_get_largest_free_block(dma)));
    console.appendTransport(transport);
}

void nvsStatus() {
    const auto& nvs = lite::nvsStartup();
    nvs_stats_t stats{};
    const auto rc = nvs.result == ESP_OK ? nvs_get_stats(nullptr, &stats) : nvs.result;
    console.reply("NVS step=%s init=%s (%d) offset=0x%x bytes=%u stats=%s entries_used=%u entries_free=%u"
          " entries_total=%u namespaces=%u encrypted=%u secure_boot=%u full_erase_blocked=%u\n",
          nvs.step, esp_err_to_name(nvs.result), int(nvs.result), unsigned(nvs.offset),
          unsigned(nvs.size), esp_err_to_name(rc),
          unsigned(stats.used_entries), unsigned(stats.free_entries), unsigned(stats.total_entries),
          unsigned(stats.namespace_count), unsigned(nvs.flash_encrypted), unsigned(nvs.secure_boot),
          unsigned(nvs.full_erase_blocked));
}

void chipInfo() {
    esp_chip_info_t chip{};
    esp_chip_info(&chip);
    uint32_t detected = 0, configured = 0;
    const auto detected_rc = esp_flash_get_physical_size(nullptr, &detected);
    const auto configured_rc = esp_flash_get_size(nullptr, &configured);
    console.reply("chip=%s revision=%u cores=%u features=0x%x flash_bytes configured=%u detected=%u"
          " rc=%d/%d psram_physical=unverified\n",
          ESP.getChipModel(), unsigned(chip.revision), unsigned(chip.cores), unsigned(chip.features),
          unsigned(configured), unsigned(detected), int(configured_rc), int(detected_rc));
}

bool storageReady() {
    const auto result = lite::nvsStartup().result;
    if (result == ESP_OK) return true;
    console.reply("ERR NVS %s; use nvs status\n", esp_err_to_name(result));
    return false;
}

void hardwareStatus() {
    Scope measure(Phase::hardware);
    if (!storageReady()) return;
    using State = lite::HardwareStore::State;
    const auto stored = hardware_store.load();
    const auto pending = hardware_store.pending();
    const char* state = stored.state == State::stored ? "stored" :
        stored.state == State::defaults ? "defaults" : stored.state == State::invalid ? "invalid" : "error";
    console.reply("HW schema=%u board=devkit_v1 direction=unit_auto\n"
          "active=%s tx=%d rx=%d en=%d uart=%u\n"
          "stored=%s tx=%d rx=%d en=%d uart=%u detail=%s rc=%s\n"
          "pending=%s tx=%d rx=%d en=%d uart=%u detail=%s rc=%s\n",
          unsigned(lite::hardware_schema), startup_status == ESP_OK ? "yes" : "disabled",
          active_config.tx, active_config.rx, active_config.enable, unsigned(active_config.uart),
          state, stored.config.tx, stored.config.rx, stored.config.enable, unsigned(stored.config.uart),
          stored.detail, esp_err_to_name(stored.result),
          pending.state == State::defaults ? "none" : pending.state == State::stored ? "staged" : "unusable",
          pending.config.tx, pending.config.rx, pending.config.enable, unsigned(pending.config.uart),
          pending.detail, esp_err_to_name(pending.result));
}

void publishHardware() {
    const auto restart = maintenance.snapshot();
    hardware_diagnostics.restart_phase = unsigned(restart.phase);
    hardware_diagnostics.restart_reason = unsigned(restart.reason);
    network_service::publishHardware(hardware_diagnostics);
}

void readHardwareRecords() {
    using State = lite::HardwareStore::State;
    using Pending = network_service::HardwareDiagnostics::Pending;
    if (lite::nvsStartup().result != ESP_OK) {
        hardware_diagnostics.config_detail = "nvs_unavailable";
    } else {
        const auto stored = hardware_store.load();
        const auto pending = hardware_store.pending();
        hardware_diagnostics.pending = pending.state == State::defaults ? Pending::none :
            pending.state == State::stored ? Pending::staged : Pending::unusable;
        hardware_diagnostics.pending_tx = pending.state == State::stored ? pending.config.tx : -1;
        hardware_diagnostics.pending_rx = pending.state == State::stored ? pending.config.rx : -1;
        hardware_diagnostics.config_detail = !pending.usable() ? pending.detail :
            !stored.usable() ? stored.detail : startup_status == ESP_OK ? stored.detail : transmitter_step;
    }
    hardware_diagnostics.active_tx = startup_status == ESP_OK ? active_config.tx : -1;
    hardware_diagnostics.active_rx = startup_status == ESP_OK ? active_config.rx : -1;
    publishHardware();
}

const char* consoleGuard() {
    if(maintenance.active()||remote_restart)return "ERR restart pending or failed; use restart status";
    if(startup_status!=ESP_OK||transport.health().fault_stopped)return "ERR transmitter unavailable; use status";
    return nullptr;
}

bool parseHardware(const char* args, lite::HardwareConfig& config) {
    unsigned tx, rx, enable, uart;
    if (!Console::decimal(args, tx, 127) || *args++ != ' ' ||
        !Console::decimal(args, rx, 127) || *args++ != ' ') return false;
    if (strncmp(args, "-1 ", 3) == 0) {
        enable = 255;
        args += 2;
    } else if (!Console::decimal(args, enable, 127)) return false;
    if (*args++ != ' ' || !Console::decimal(args, uart, 255) || *args++ != ' ') return false;
    lite::Direction direction;
    if (strcmp(args, "auto") == 0) direction = lite::Direction::automatic;
    else if (strcmp(args, "manual") == 0) direction = lite::Direction::manual;
    else return false;
    config = {int8_t(tx), int8_t(rx), enable == 255 ? int8_t(-1) : int8_t(enable),
              uint8_t(uart), direction};
    return true;
}

void editHardware(const char* args, bool save) {
    Scope measure(Phase::hardware);
    lite::HardwareConfig proposed{};
    if (!parseHardware(args, proposed)) {
        console.reply("ERR use hw validate/save <tx> <rx> <en> <uart> <auto|manual>\n");
        return;
    }
    if (const char* error = lite::validateHardware(proposed)) {
        console.reply("ERR hardware %s\n", error);
        return;
    }
    if (!save) { console.reply("OK valid for selected board profile\n"); return; }
    if (!storageReady()) return;
    if(remote_restart) {console.reply("ERR restart pending; use restart status\n");return;}
    const auto result = hardware_store.save(proposed);
    readHardwareRecords();
    console.reply(result == ESP_OK ? "OK staged; use hw show and restart\n" :
          "ERR hw save %s; inspect hw show before retry\n", esp_err_to_name(result));
}

void restart() {
    const auto network = network_service::liteStatus();
    using Phase = network_service::Phase;
    if (network.http_alive || network.network.radio_on || network.teardown_fault ||
        network.network.phase == Phase::starting || network.network.phase == Phase::stopping) {
        console.reply("ERR restart requires clean Wi-Fi shutdown; use wifi stop and wifi status\n");
        return;
    }
    if (lite::nvsStartup().result == ESP_OK && !hardware_store.pending().usable()) {
        console.reply("ERR pending settings unreadable; use hw show or hw reset\n");
        return;
    }
    if (maintenance.local(DeviceMaintenance::Action::restart, millis(), startup_status == ESP_OK)
        != DeviceMaintenance::Result::accepted) {
        console.reply("ERR restart unavailable; use restart status\n");
        return;
    }
    dispatcher.setSenderActive(false);
    publishHardware();
    console.reply("OK controlled restart requested\n");
}

const char* applyHardware(HardwareAction action,int first,int second) {
    if(remote_restart||maintenance.active())return "busy";
    if(action==HardwareAction::restart) {
        if(dispatcher.pending()||!hardware_store.pending().usable())return "unavailable";
        remote_restart=true;remote_stopping=false;remote_restart_ms=millis();
        dispatcher.setSenderActive(false);
        network_service::setConfigurationBusy(true);
        return "accepted";
    }
    auto config=lite::hardware_defaults;
    config.tx=int8_t(first);config.rx=int8_t(second);
    const auto rc=action==HardwareAction::pins?hardware_store.save(config):
        action==HardwareAction::defaults?hardware_store.reset():hardware_store.cancel();
    readHardwareRecords();
    return rc==ESP_OK?"applied":"storage_error";
}

void serviceRemoteRestart(uint32_t now) {
    if(!remote_restart)return;
    const auto elapsed=uint32_t(now-remote_restart_ms);
    if(elapsed<400)return; // Let the HTTP worker deliver the accepted result.
    if(!remote_stopping)remote_stopping=network_service::requestEnabled(false);
    if(remote_stopping&&network_service::status().phase==network_service::Phase::disabled) {
        remote_restart=false;
        network_service::setConfigurationBusy(false);
        restart(); // Existing clean shutdown, confirmed zeros and quiescence checks.
    } else if(elapsed>=8000) {
        remote_restart=false;
        network_service::setConfigurationBusy(false);
        restart_config_result=ESP_ERR_TIMEOUT;
        console.reply("ERR browser restart cancelled: network did not stop cleanly\n");
    }
}

void consoleReport(Console::Report report) {
    switch(report) {
        case Console::Report::status: status();break;
        case Console::Report::memory: networkMemory(false);break;
        case Console::Report::application_memory: networkMemory(true);break;
        case Console::Report::latency: latencyStatus();break;
        case Console::Report::reset_latency:
            owner_timing::stats().reset();
            network_service::resetOwnerGap();
            console.reply("OK latency statistics reset\n");break;
        case Console::Report::network: networkStatus();break;
        case Console::Report::nvs: nvsStatus();break;
        case Console::Report::restart:
            if(remote_restart)console.reply("ERR restart pending; use restart status\n");
            else restart();
            break;
        case Console::Report::restart_status: {
            const auto state=maintenance.snapshot();
            console.reply("restart phase=%u reason=%u config_rc=%s\n",unsigned(state.phase),
                  unsigned(state.reason),esp_err_to_name(restart_config_result));break;
        }
    }
}

bool consoleRecovery(const char* line) {
    if(!strcmp(line,"chip")){chipInfo();return true;}
    if(!strcmp(line,"hw show")){hardwareStatus();return true;}
    if(strncmp(line,"wifi ",5)&&strncmp(line,"hw ",3))return false;
    if (maintenance.active() || remote_restart) {
        console.reply("ERR restart pending or failed; use restart status\n");
    } else if (strcmp(line, "wifi start") == 0 || strcmp(line, "wifi stop") == 0) {
        Scope measure(Phase::wifi);
        const bool enable = strcmp(line, "wifi start") == 0;
        if (network_service::requestEnabled(enable)) console.reply("OK Wi-Fi request; use wifi status\n");
        else console.reply("ERR Wi-Fi request rejected; use wifi status\n");
    } else if (strcmp(line, "wifi forget") == 0) {
        const int rc = network_service::forgetLocal();
        if (rc == ESP_OK) console.reply("OK Lite Wi-Fi credentials removed\n");
        else console.reply("ERR Wi-Fi recovery %s; use wifi status\n", esp_err_to_name(rc));
    } else if (strncmp(line, "wifi provision ", 15) == 0) {
        provision(line + 15,false);
    } else if (strncmp(line, "wifi provision-default ", 23) == 0) {
        provision(line + 23,true);
    } else if (strncmp(line, "hw validate ", 12) == 0 || strncmp(line, "hw save ", 8) == 0) {
        const bool save = line[3] == 's';
        editHardware(line + (save ? 8 : 12), save);
    } else if (strcmp(line, "hw reset") == 0 || strcmp(line,"hw cancel")==0) {
        if (!storageReady()) return true;
        Scope measure(Phase::hardware);
        const bool cancel=strcmp(line,"hw cancel")==0;
        const auto result=cancel?hardware_store.cancel():hardware_store.reset();
        readHardwareRecords();
        console.reply(result==ESP_OK?(cancel?"OK pending settings cancelled\n":"OK hardware reset staged; use hw show and restart\n"):
              "ERR hardware operation %s; inspect hw show before retry\n",esp_err_to_name(result));
    } else return false;
    return true;
}

void startTransmitter() {
    const auto& nvs = lite::nvsStartup();
    transmitter_step = "nvs";
    startup_status = nvs.result;
    if (startup_status != ESP_OK) { nvsStatus(); return; }
    transmitter_step = "hardware_config";
    const auto stored = hardware_store.load();
    startup_status = stored.result;
    if (!stored.usable()) { hardwareStatus(); return; }

    const auto pins = stored.config;
    transmitter_step = "uart";
    const dmx_config_t config = DMX_DEFAULT_CONFIG;
    startup_status = dmx_param_config(dmxPort, &config);
    if (startup_status == ESP_OK)
        startup_status = dmx_set_pin(dmxPort, pins.tx, pins.rx, pins.enable);
    if (startup_status == ESP_OK)
        startup_status = dmx_driver_install(dmxPort, DMX_MAX_PACKET_SIZE, dmxQueueSize,
                                            &driver_queue, dmxInterruptPriority);
    if (startup_status == ESP_OK) {
        driver_installed = true;
        dispatcher.setSenderActive(true);
        if (!runtime.startSender()) {
            dispatcher.setSenderActive(false);
            startup_status = ESP_ERR_INVALID_STATE;
        } else {
            active_config = pins;
            transmitter_step = "sender";
        }
    }
    status();
}
}  // namespace

void setup() {
    Serial.begin(115200);
    const auto& nvs = lite::nvsStartup();
    websocket_service::initialize(controller, dispatcher, nullptr, nullptr, &network_service::configuration());
    websocket_service::configureHardware(applyHardware);
    startTransmitter();
    network_service::prepareLocal(nvs.result == ESP_OK);

    hardware_diagnostics.nvs_ready=nvs.result==ESP_OK;
    hardware_diagnostics.model = ESP.getChipModel();
    esp_chip_info_t chip{};
    esp_chip_info(&chip);
    hardware_diagnostics.chip_revision = chip.revision;
    esp_flash_get_size(nullptr, &hardware_diagnostics.flash_configured);
    esp_flash_get_physical_size(nullptr, &hardware_diagnostics.flash_detected);
    readHardwareRecords();
    const bool archive_ready = nvs.result == ESP_OK &&
        websocket_service::prepareArchive(websocket_service::ArchiveMemory::internal);
    network_service::recordApplicationResources();
    network_service::launch(network_service::Resources::headlessHttp(archive_ready));
    pinMode(lite::devkit_wifi_recovery_gpio,INPUT_PULLUP);
}

void loop() {
    const int64_t now = esp_timer_get_time();
    auto& timing=owner_timing::stats();
    timing.begin(now);
    if (maintenance.active()) {
        const auto before = maintenance.snapshot().revision;
        if (maintenance.snapshot().phase != DeviceMaintenance::Phase::executing ||
            !console.pendingOutput())
            maintenance.poll(millis(), now, startup_status == ESP_OK);
        if (maintenance.snapshot().revision != before) publishHardware();
    } else if (startup_status == ESP_OK) {
        Scope measure(Phase::dmx);
        runtime.serviceTx(now);
    }
    const auto& health = transport.health();
    {
        Scope measure(Phase::diagnostics);
        network_service::ownerTick(now, health.errors, health.fault_stopped);
        static int64_t published_at = 0;
        if (now - published_at >= 100000) {
            published_at = now;
            network_service::publishDmx({startup_status == ESP_OK && !maintenance.committed(),
                controller.blackoutActive(), health.fault_stopped, health.errors,
                health.consecutive_failures, health.completed_frames});
        }
    }
    serviceRemoteRestart(millis());
    const bool sender = startup_status == ESP_OK && !maintenance.active() && !remote_restart && !health.fault_stopped;
    dispatcher.setSenderActive(sender);
    { Scope measure(Phase::bridge); websocket_service::ownerPoll(sender); }
    { Scope measure(Phase::dispatch); dispatcher.process(1); }
    if(wifi_recovery.poll(digitalRead(lite::devkit_wifi_recovery_gpio)==LOW,millis())&&
       !maintenance.active()&&!remote_restart) {
        Scope measure(Phase::wifi);
        const auto result=network_service::requestFactoryRecovery();
        console.reply(result==ESP_OK?"OK factory Wi-Fi recovery requested; use wifi status\n":
              "ERR factory Wi-Fi recovery %s; use wifi status\n",esp_err_to_name(result));
    }
    { Scope measure(Phase::serial); console.service(Serial,millis()); }
    timing.end(esp_timer_get_time());
    delay(1);
}
