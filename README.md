# ESP DMX Controller – ESP32 DMX512 Lighting Controller

ESP DMX Controller is an **open-source, standalone DMX512 lighting controller for ESP32 and ESP32-S3** with a responsive Wi-Fi Web UI and M5Stack CoreS3SE touchscreen support.

Designed for DIY lighting projects, stage lighting, fixture testing and portable DMX control for simple tasks. Control all 512 DMX channels, manage lighting presets and operate directly from your desktop, tablet or smartphone without an internet connection.

Get started in minutes using the browser-based firmware installer — no programming or compilation required.

[Official Website](https://espdmx.com/) · [Web Installer](https://espdmx.com/#install) · [Latest Release](https://github.com/djsomi/ESP-DMX-Controller/releases/latest) · [Documentation](https://espdmx.com/documentation.html)

![ESP DMX Controller](docs/images/hero.jpg)

## Supported Hardware

<table>
  <tr>
    <td align="center" width="33%"><img src="docs/images/core-unit.jpg" width="260" alt="CoreS3SE with Unit DMX"><br><b>CoreS3SE + Unit DMX</b><br>Recommended</td>
    <td align="center" width="33%"><img src="docs/images/lite-unit.jpg" width="260" alt="ESP32 Lite with Unit DMX"><br><b>ESP32 Lite + Unit DMX</b><br>Headless version</td>
    <td align="center" width="33%"><img src="docs/images/core-base.jpg" width="260" alt="CoreS3SE with Base DMX"><br><b>CoreS3SE + Base DMX</b><br>Experimental</td>
  </tr>
</table>

| Edition | Hardware |
|---|---|
| CoreS3SE | M5Stack CoreS3SE + Unit DMX (U183) + M5GO Battery Bottom3 |
| Lite | Classic ESP32 DEVKIT V1 (4 MB flash) + Unit DMX (U183) |
| CoreS3SE Base | M5Stack CoreS3SE + Base DMX + external power supply |

**Note:** Base DMX support is experimental due to output glitches observed on the tested hardware.

## Features

- **512 DMX channels** — faders, fine adjustments and numeric value entry.
- **Blackout** — instantly set all channels to zero and restore previous values.
- **8 presets** — set name, save, load, copy and manage.
- **Backup & Restore** — JSON format, easy backup and restore function.
- **Wi-Fi Web UI** — desktop, tablet and mobile control.
- **CoreS3SE touchscreen** — physical touch interface, synchronized controls, battery support.
- **ESP32 Lite** — headless control (only web UI) with configurable DMX GPIO pins.

## CoreS3SE Touchscreen

<table>
  <tr>
    <td align="center"><a href="docs/images/esp-dmx-controller-startup-screen.jpg"><img src="docs/images/esp-dmx-controller-startup-screen.jpg" width="280" alt="Startup screen"></a><br><b>Startup</b></td>
    <td align="center"><a href="docs/images/esp-dmx-controller-main-screen.jpg"><img src="docs/images/esp-dmx-controller-main-screen.jpg" width="280" alt="Main DMX screen"></a><br><b>Main Screen</b></td>
    <td align="center"><a href="docs/images/esp-dmx-controller-editor-screen.jpg"><img src="docs/images/esp-dmx-controller-editor-screen.jpg" width="280" alt="Precision value editor"></a><br><b>Value Editor</b></td>
  </tr>
  <tr>
    <td align="center"><a href="docs/images/esp-dmx-controller-preset-screen.jpg"><img src="docs/images/esp-dmx-controller-preset-screen.jpg" width="280" alt="Presets screen"></a><br><b>Presets</b></td>
    <td align="center"><a href="docs/images/esp-dmx-controller-settings-screen.jpg"><img src="docs/images/esp-dmx-controller-settings-screen.jpg" width="280" alt="Settings screen"></a><br><b>Settings</b></td>
    <td align="center"><a href="docs/images/esp-dmx-controller-settings-screen-2.jpg"><img src="docs/images/esp-dmx-controller-settings-screen-2.jpg" width="280" alt="Additional settings screen"></a><br><b>Additional Settings</b></td>
  </tr>
</table>

## Desktop Web UI

| DMX Editor | Presets & Backup | Device Settings |
|---|---|---|
| [![Desktop Editor](docs/images/esp-dmx-controller-web-ui-editor.jpg)](docs/images/esp-dmx-controller-web-ui-editor.jpg) | [![Desktop Presets](docs/images/esp-dmx-controller-web-ui-preset.jpg)](docs/images/esp-dmx-controller-web-ui-preset.jpg) | [![Desktop Settings](docs/images/esp-dmx-controller-web-ui-settings.jpg)](docs/images/esp-dmx-controller-web-ui-settings.jpg) |

## Mobile Web UI

| DMX Editor | Presets & Backup | Device Settings |
|---|---|---|
| [![Mobile Editor](docs/images/esp-dmx-controller-mobile-ui-editor.jpg)](docs/images/esp-dmx-controller-mobile-ui-editor.jpg) | [![Mobile Presets](docs/images/esp-dmx-controller-mobile-ui-preset.jpg)](docs/images/esp-dmx-controller-mobile-ui-preset.jpg) | [![Mobile Settings](docs/images/esp-dmx-controller-mobile-ui-settings.jpg)](docs/images/esp-dmx-controller-mobile-ui-settings.jpg) |


## Download & Installation

Download the factory firmware for your hardware from the [Latest Release](https://github.com/djsomi/ESP-DMX-Controller/releases/latest), or use the web installer at [espdmx.com](https://www.espdmx.com/).

1. Flash the matching factory BIN at address `0x0`.
2. Connect to the controller's Wi-Fi network. The default password is `espdmx-xxxx`, where `xxxx` is the last four characters of the SSID in lowercase.
3. Open **http://192.168.4.1/** in your browser.
4. Optionally, add the web app to your mobile home screen.
5. Or use CoreS3 SE Physical interface.

**Important:** Factory installation erases saved presets, Wi-Fi credentials and device settings. Export your presets before updating, or see the [application-only update guide](https://espdmx.com/documentation.html#advanced-application-only-update).

Change the default Wi-Fi password before using the controller in an untrusted environment.


## Documentation

The complete user manual is available on the official website.

**[Read the Online Documentation →](https://espdmx.com/documentation.html)**

Includes hardware requirements, wiring, firmware installation, touchscreen and Web UI operation, preset management, configuration, and troubleshooting.

## Build from Source

Clone the repository or download the source ZIP. Open the project in PlatformIO (Core 6.2.0) and build the environment matching your hardware:

| Hardware | Build | Upload via USB |
|---|---|---|
| CoreS3SE + Unit DMX | `pio run -e cores3se_unit` | `pio run -e cores3se_unit -t upload` |
| ESP32 Lite + Unit DMX | `pio run -e esp32lite_unit` | `pio run -e esp32lite_unit -t upload` |
| CoreS3SE + Base DMX | `pio run -e cores3se_base` | `pio run -e cores3se_base -t upload` |


## License & Acknowledgements

Distributed under the [MIT License](LICENSE), preserving the original M5Stack copyright and license. Based on M5Stack's [DMX512Tools example](https://github.com/m5stack/M5Module-DMX512/tree/master/examples/DMX512Tools). See [Third-Party Notices](THIRD_PARTY_NOTICES.md) for dependency licenses and corresponding-source requirements.

This is an independent community project, not an official M5Stack product. Test firmware before use at live events.
