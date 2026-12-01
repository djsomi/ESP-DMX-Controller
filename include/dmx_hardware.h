#pragma once

#include <driver/gpio.h>
#include <sdkconfig.h>

// UART0 is reserved for diagnostics. Both boards use the GPIO matrix for UART1.
static constexpr int dmxPort = 1;
static constexpr int dmxInterruptPriority = 1;
static constexpr int dmxQueueSize = 1;

#if defined(DMX_HARDWARE_UNIT) && defined(DMX_HARDWARE_BASE)
#error "Select only one DMX hardware profile"
#endif

#if !defined(DMX_HARDWARE_UNIT) && !defined(DMX_HARDWARE_BASE)
#error "Select a DMX hardware profile"
#endif

#if defined(DMX_BOARD_ESP32LITE)

#if !defined(CONFIG_IDF_TARGET_ESP32) || !defined(DMX_HARDWARE_UNIT)
#error "ESP32 Lite Stage 2 supports only classic ESP32 with Unit DMX"
#endif
static constexpr int DMX_TX_PIN = GPIO_NUM_17;
static constexpr int DMX_RX_PIN = GPIO_NUM_16;
static constexpr int DMX_EN_PIN = -1;

#elif !defined(CONFIG_IDF_TARGET_ESP32S3)
#error "Select an approved controller board"

#elif defined(DMX_HARDWARE_UNIT)

static constexpr int DMX_TX_PIN = GPIO_NUM_2;
static constexpr int DMX_RX_PIN = GPIO_NUM_1;
static constexpr int DMX_EN_PIN = -1;

#elif defined(DMX_HARDWARE_BASE)

static constexpr int DMX_TX_PIN = GPIO_NUM_7;
static constexpr int DMX_RX_PIN = GPIO_NUM_10;
static constexpr int DMX_EN_PIN = GPIO_NUM_6;

#endif
