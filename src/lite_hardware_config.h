#pragma once

#include <stdint.h>

namespace lite {
enum class Direction : uint8_t { automatic, manual };

struct HardwareConfig {
    int8_t tx;
    int8_t rx;
    int8_t enable;
    uint8_t uart;
    Direction direction;
};

constexpr uint64_t pin(unsigned gpio) { return uint64_t(1) << gpio; }
constexpr uint64_t classic_gpio = (pin(20) - 1) |
    (pin(24) - pin(21)) | (pin(28) - pin(25)) | (pin(40) - pin(32));
constexpr uint64_t classic_reserved = (pin(12) - pin(6)) |  // SPI flash
    pin(1) | pin(3) |  // UART0 console
    pin(0) | pin(2) | pin(5) | pin(12) | pin(15);  // Boot straps

// The selected DevKit profile is a provisioning assertion, not a module probe.
struct BoardPins {
    uint64_t exposed;
    uint64_t psram_reserved;
};
constexpr BoardPins devkit_v1{
    pin(4) | pin(13) | pin(14) | pin(16) | pin(17) | pin(18) | pin(19) |
    pin(21) | pin(22) | pin(23) | pin(25) | pin(26) | pin(27) | pin(32) |
    pin(33) | pin(34) | pin(35) | pin(36) | pin(39), 0
};
constexpr int8_t devkit_wifi_recovery_gpio = 0;
static_assert(classic_reserved & pin(devkit_wifi_recovery_gpio), "Keep GPIO0 reserved");
constexpr HardwareConfig hardware_defaults{17, 16, -1, 1, Direction::automatic};
constexpr uint8_t hardware_schema = 1;

inline const char* validateHardware(HardwareConfig config, BoardPins board = devkit_v1) {
    if (config.uart != 1) return "only_uart1";
    if (config.direction != Direction::automatic || config.enable != -1)
        return "only_unit_auto_en_minus_one";
    if (config.tx < 0 || config.tx > 39 || config.rx < 0 || config.rx > 39)
        return "invalid_gpio";
    if (config.tx == config.rx) return "gpio_conflict";
    if (config.tx >= 34) return "tx_input_only";
    const uint64_t pair = pin(config.tx) | pin(config.rx);
    if ((pair & classic_gpio) != pair) return "invalid_gpio";
    if ((pair & classic_reserved) != 0) return "gpio_reserved_or_unavailable";
    if ((pair & board.psram_reserved) != 0) return "psram_reserved";
    if ((pair & board.exposed) != pair) return "gpio_reserved_or_unavailable";
    return nullptr;
}

inline uint64_t gpioOptions(bool transmit) {
    uint64_t options=0;
    for(int8_t gpio=0;gpio<=39;++gpio) {
        auto config=hardware_defaults;
        if(transmit) { config.tx=gpio; if(gpio==config.rx)config.rx=hardware_defaults.tx; }
        else { config.rx=gpio; if(gpio==config.tx)config.tx=hardware_defaults.rx; }
        if(!validateHardware(config))options|=pin(gpio);
    }
    return options;
}

inline bool sameHardware(HardwareConfig left, HardwareConfig right) {
    return left.tx == right.tx && left.rx == right.rx && left.enable == right.enable &&
           left.uart == right.uart && left.direction == right.direction;
}

constexpr unsigned hardware_record_size = 12;
inline uint16_t hardwareCrc(const uint8_t* data) {
    uint16_t crc = 0xffff;
    for (unsigned i = 0; i < hardware_record_size - 2; ++i) {
        crc ^= uint16_t(data[i]) << 8;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = uint16_t((crc << 1) ^ (crc & 0x8000 ? 0x1021 : 0));
    }
    return crc;
}

inline void encodeHardware(HardwareConfig config, uint8_t (&data)[hardware_record_size]) {
    data[0] = 'D'; data[1] = 'M'; data[2] = 'X'; data[3] = 'H'; data[4] = hardware_schema;
    data[5] = uint8_t(config.tx); data[6] = uint8_t(config.rx);
    data[7] = uint8_t(config.enable); data[8] = config.uart; data[9] = uint8_t(config.direction);
    const uint16_t crc = hardwareCrc(data);
    data[10] = uint8_t(crc); data[11] = uint8_t(crc >> 8);
}

inline const char* decodeHardware(const uint8_t (&data)[hardware_record_size], HardwareConfig& out) {
    if (data[0] != 'D' || data[1] != 'M' || data[2] != 'X' || data[3] != 'H') return "magic";
    if (data[4] != hardware_schema) return "schema";
    if (hardwareCrc(data) != (uint16_t(data[11]) << 8 | data[10])) return "crc";
    if (data[5] > 39 || data[6] > 39 || (data[7] > 39 && data[7] != 255)) return "invalid_gpio";
    const HardwareConfig candidate{int8_t(data[5]), int8_t(data[6]),
        data[7] == 255 ? int8_t(-1) : int8_t(data[7]), data[8], Direction(data[9])};
    if (const char* error = validateHardware(candidate)) return error;
    out = candidate;
    return nullptr;
}
}  // namespace lite
