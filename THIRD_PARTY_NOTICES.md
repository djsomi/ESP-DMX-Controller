# Third-party notices — ESP DMX Controller v0.4.0

ESP DMX Controller extends M5Stack’s DMX512Tools example. The original
**Copyright (c) 2022 M5Stack** and the complete MIT notice are in [LICENSE](LICENSE).

The [complete third-party license texts](licenses/THIRD_PARTY_LICENSES.txt) accompany
this document. Their [manifest](licenses/manifest.json) identifies the upstream
sources and records the notice hashes. Additional source-file, SDK, and font
notices are indexed in the [source materials manifest](licenses/source_materials/manifest.json).
Classic ESP32 notices are in [licenses/lite-sdk](licenses/lite-sdk).

## Dependencies and notices

The build uses [PlatformIO Espressif32 6.7.0](https://github.com/platformio/platform-espressif32/tree/v6.7.0),
Arduino-ESP32 package 3.20016.0, and Xtensa toolchain package 8.4.0+2021r2-patch5.
For build commands, see [Build from Source](README.md#build-from-source) and the
profile settings in [platformio.ini](platformio.ini).

| Component | Version or source | License and attribution |
|---|---|---|
| DMX512Tools | [M5Stack DMX512 module example](https://github.com/m5stack/M5Module-DMX512/blob/master/LICENSE) | MIT, Copyright (c) 2022 M5Stack. |
| M5Unified | 0.2.21 | MIT, Copyright (c) 2021 M5Stack. |
| M5GFX | 0.2.28 | Top-level MIT, Copyright (c) 2021 M5Stack. Vendored code and fonts carry additional terms. |
| LovyanGFX and TFT_eSPI-derived code | Vendored in M5GFX. [LovyanGFX 1.2.7](https://github.com/lovyan03/LovyanGFX/blob/1.2.7/license.txt) is the notice source. | Composite FreeBSD/BSD and Adafruit notices. |
| Adafruit classic font | M5GFX `glcdfont.h` and `Fonts/GFXFF/license.txt` | BSD, Copyright (c) 2012 Adafruit Industries. |
| Other M5GFX fonts | AsciiFont8x16, Font2, Font4, Font7, IPA, efont and FreeFonts | See the M5GFX and LovyanGFX notices and the individual font texts, including IPA Font License 1.0, efont BSD terms and the GNU FreeFont license and font exception. |
| `result.hpp` | Vendored M5GFX header | MIT, Copyright (c) 2017–2021 Matthew Rodusek. |
| esp_dmx | 2.0.2, [upstream v2.02](https://github.com/someweisguy/esp_dmx/tree/v2.02), with [project patches](patches/esp_dmx_v202) | MIT, Copyright (c) 2020 Mitch Weisbrod. |
| Arduino-ESP32 | [2.0.16](https://github.com/espressif/arduino-esp32/blob/2.0.16/LICENSE.md), PlatformIO package 3.20016.0 | LGPL-2.1-or-later. Individual files can carry additional terms, including in the core, Preferences, SPI and Wire. |
| ESP-IDF, Wi-Fi and PHY | [ESP-IDF v4.4.7](https://github.com/espressif/esp-idf/blob/v4.4.7/LICENSE) is the SDK notice reference. See the Classic ESP32 SDK version record for the installed package. | Apache-2.0 for covered Espressif code. SDK components can carry separate notices and terms, including inherited FreeBSD notices for net80211. |
| FreeRTOS | Installed headers V10.4.3 | MIT, Copyright (C) 2020 Amazon.com, Inc. or its affiliates. |
| lwIP | Espressif fork, v4.4.7 submodule `a45be9e438f6cf9c54ec150581819c3b95d5af6b` supplies the COPYING text | BSD-style terms in COPYING and the installed initialization header. |
| wpa_supplicant and hostapd | ESP-IDF v4.4.7 component | BSD, Jouni Malinen and contributors. |
| fast-pbkdf2 | ESP-IDF v4.4.7 component | Joseph Birr-Pixton’s dedication and CC0-1.0. |
| Mbed TLS | Installed headers 2.28.7 | Apache-2.0 OR GPL-2.0-or-later. Apache-2.0 is the selected alternative. |
| HTTP parser | ESP-IDF v4.4.7, `nghttp/port/http_parser.c` | MIT-style notice for Igor Sysoev, Joyent and Node. |
| Xtensa HAL | Installed ESP32-S3 SDK header | Cadence 1999–2015 MIT-style header notice. The exact archive redistribution grant remains unresolved. |
| GCC runtime and libstdc++ | Xtensa toolchain 8.4.0+2021r2-patch5 | GPLv3 with GCC Runtime Library Exception 3.1. |
| newlib and libgloss | Bundled with that toolchain | Component-specific notices in COPYING.NEWLIB and COPYING.LIBGLOSS. |

## Binary distribution and corresponding source

Firmware statically links Arduino-ESP32. Binary distribution must include
applicable notices and follow an available LGPL section 6 delivery method.
Provide the exact corresponding framework source, application source or
relinkable object materials as applicable, pinned dependencies, patches, and
instructions that allow recipients to rebuild and relink against a modified
framework.

Public binary distribution requires separate SDK redistribution approval.
Outstanding items include the grant and notice scope for `libxt_hal.a`,
complete inherited `libnet80211.a` notices, and rights for required standalone
SDK inputs. Retain the matching source and relinking materials with the exact
Factory BIN provenance and SHA-256 checksums.
