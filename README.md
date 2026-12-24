<div align="center">
  <h1>ESP32-S3-Touch-AMOLED-2.16</h1>
  <p><strong>ESP32-S3 development board with a 2.16-inch 480 × 480 QSPI AMOLED touchscreen</strong></p>
  <p><strong>English</strong> | <a href="README_ZH.md">简体中文</a></p>
  <p>
    <a href="https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/actions/workflows/build.yml"><img alt="Build" src="https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/actions/workflows/build.yml/badge.svg"></a>
    <a href="https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/releases/latest"><img alt="Latest Release" src="https://img.shields.io/github/v/release/waveshareteam/ESP32-S3-Touch-AMOLED-2.16"></a>
    <a href="LICENSE"><img alt="License" src="https://img.shields.io/github/license/waveshareteam/ESP32-S3-Touch-AMOLED-2.16"></a>
  </p>
  <p>
    <a href="https://www.waveshare.com/esp32-s3-touch-amoled-2.16.htm">🛒 Product</a> &middot;
    <a href="https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/releases/latest">📦 Firmware</a> &middot;
    <a href="examples/esp-idf/">🧩 ESP-IDF</a> &middot;
    <a href="examples/arduino/examples/">🔧 Arduino</a> &middot;
    <a href="https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.16">📖 Documentation</a>
  </p>
  <p><img src="docs/images/esp32-s3-touch-amoled-2.16.jpg" alt="ESP32-S3-Touch-AMOLED-2.16 development board" width="500"></p>
</div>

---

## ✨ Overview

The ESP32-S3-Touch-AMOLED-2.16 combines a square touchscreen with motion sensing, audio and battery management. Start with a single peripheral or build the [factory desktop](examples/factory/) to use the board as a music player, reader or voice assistant.

| Feature | Device or interface |
| --- | --- |
| MCU | ESP32-S3R8 |
| Memory | 16 MB Flash, 8 MB PSRAM |
| Display | 2.16-inch 480 × 480 AMOLED, CO5300 over QSPI |
| Touch | CST9220 capacitive touch over I²C |
| Power and time | AXP2101 and PCF85063A |
| Motion | QMI8658 six-axis sensor |
| Audio | ES7210 microphone ADC and ES8311 codec |
| Storage | microSD over 1-bit SDMMC |

## 📦 Quick Start

1. Download the desired example’s `*-combined.zip` from the [latest release](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/releases/latest).
2. Extract the archive and install esptool with `python -m pip install esptool`.
3. Connect the board with a USB data cable.
4. Run `flash_combined.bat <PORT>` on Windows or `./flash_combined.sh <PORT>` on Linux. Replace `<PORT>` with the board’s serial port.
5. Reset the board if it does not restart automatically.

To restore the factory demo, download a file containing `FactoryOnly` from [`firmware`](firmware/).

## 🧪 Examples

### ESP-IDF

Keep the full `examples` directory. The examples and factory project use `waveshare/waveshare_boards` 0.3.9. Run `idf.py bmgr -b esp32_s3_touch_amoled_2_16` in the project directory as described in its README.

| Example | Main feature |
| --- | --- |
| [01_AXP2101](examples/esp-idf/01_AXP2101/) | Monitor AXP2101 power rails and charging over the serial port |
| [02_lvgl_demo_v9](examples/esp-idf/02_lvgl_demo_v9/) | Run the LVGL 9 graphics benchmark |
| [03_esp-brookesia](examples/esp-idf/03_esp-brookesia/) | Launch the Squareline app in ESP-Brookesia |
| [04_Immersive_block](examples/esp-idf/04_Immersive_block/) | Tilt the board to move colored blocks |
| [05_Spec_Analyzer](examples/esp-idf/05_Spec_Analyzer/) | Display a 64-band microphone spectrum |

### Arduino

| Example | Main feature |
| --- | --- |
| [01_HelloWorld](examples/arduino/examples/01_HelloWorld/) | Draw text on the AMOLED panel |
| [02_GFX_AsciiTable](examples/arduino/examples/02_GFX_AsciiTable/) | Render a character table with Arduino GFX |
| [03_LVGL_AXP2101_ADC_Data](examples/arduino/examples/03_LVGL_AXP2101_ADC_Data/) | Show power and battery readings in LVGL |
| [04_LVGL_QMI8658_ui](examples/arduino/examples/04_LVGL_QMI8658_ui/) | Plot three axes of QMI8658 acceleration |
| [05_LVGL_Widgets](examples/arduino/examples/05_LVGL_Widgets/) | Try the LVGL music interface with touch and automatic rotation |
| [06_ES7210](examples/arduino/examples/06_ES7210/) | Detect voice activity with the ES7210 |
| [07_ES8311](examples/arduino/examples/07_ES8311/) | Play a PCM clip and monitor I²S audio on the speaker |

The sketches use the bundled [Arduino libraries](examples/arduino/libraries/) and [board pin map](examples/arduino/libraries/board_config/pin_config.h) directly. No `bmgr` step is required.

### Factory firmware

The [factory project](examples/factory/) provides 12 apps and a USB card reader. Its build includes the music and voice prompts.

## 🛠️ Development Environment

| Framework | Version | Examples |
| --- | --- | ---: |
| ESP-IDF | `v6.1.1` | 5 |
| Arduino-ESP32 | `3.3.11` | 7 |
| Factory firmware (ESP-IDF) | `v6.1.1` | 1 |

## 📚 Resources

- [Schematic](hardware/schematic/)
- [Mechanical drawings and 3D model](hardware/mechanical/)
- [Product page](https://www.waveshare.com/esp32-s3-touch-amoled-2.16.htm)
- [Wiki](https://www.waveshare.com/wiki/ESP32-S3-Touch-AMOLED-2.16)

## 🤝 Support

- For help with an example, [open an issue](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/issues/new/choose).
- For hardware and order questions, contact [Waveshare support](https://service.waveshare.com/).

## 📄 License

Apache License 2.0. See [LICENSE](LICENSE).
