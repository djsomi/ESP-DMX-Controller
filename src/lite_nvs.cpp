#include "lite_nvs.h"

#include <esp_efuse.h>
#include <esp_efuse_table.h>
#include <esp_flash_encrypt.h>
#include <esp_partition.h>
#include <nvs_flash.h>
#include <sdkconfig.h>

#if defined(CONFIG_NVS_ENCRYPTION)
#error "The Lite NVS layout has no NVS key partition"
#endif

namespace {
lite::NvsStartup startup;
}

const lite::NvsStartup& lite::nvsStartup() { return startup; }

extern "C" esp_err_t __real_nvs_flash_init();
extern "C" esp_err_t __wrap_nvs_flash_init() {
    startup.flash_encrypted = esp_flash_encryption_enabled();
    startup.secure_boot = esp_efuse_read_field_bit(ESP_EFUSE_ABS_DONE_0) ||
                          esp_efuse_read_field_bit(ESP_EFUSE_ABS_DONE_1);

    startup.step = "partition";
    const auto* partition = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, "nvs");
    if (!partition) return startup.result = ESP_ERR_NOT_FOUND;
    startup.offset = partition->address;
    startup.size = partition->size;
    if (partition->address != 0x9000 || partition->size != 0x17000)
        return startup.result = ESP_ERR_INVALID_SIZE;
    if (startup.flash_encrypted || partition->encrypted) {
        startup.step = "encryption_policy";
        return startup.result = ESP_ERR_INVALID_STATE;
    }

    startup.step = "idf_init";
    startup.result = __real_nvs_flash_init();
    if (startup.result == ESP_OK) startup.step = "ready";
    return startup.result;
}

extern "C" esp_err_t __real_esp_partition_erase_range(const esp_partition_t*, size_t, size_t);
extern "C" esp_err_t __wrap_esp_partition_erase_range(const esp_partition_t* partition,
                                                      size_t offset, size_t size) {
    // Arduino retries by erasing all of NVS for two IDF errors. Deny exactly a
    // whole NVS-partition erase on Lite. IDF's normal individual page erases
    // and the original initializer's error code remain available.
    if (partition && partition->type == ESP_PARTITION_TYPE_DATA &&
        partition->subtype == ESP_PARTITION_SUBTYPE_DATA_NVS &&
        offset == 0 && size == partition->size) {
        startup.full_erase_blocked = true;
        return ESP_ERR_INVALID_STATE;
    }
    return __real_esp_partition_erase_range(partition, offset, size);
}
