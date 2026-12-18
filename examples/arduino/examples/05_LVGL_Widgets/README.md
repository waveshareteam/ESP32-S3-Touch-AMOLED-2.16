# LVGL music interface with touch and rotation

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Runs the LVGL music player interface with CST9220 touch input and QMI8658 orientation sensing.

## Hardware Required

- ESP32-S3-Touch-AMOLED-2.16 development board

## How to Run

1. Install the `esp32` board package version listed in the [repository README](../../../../README.md).
2. In Arduino IDE, set the sketchbook location to `examples/arduino/` to use the [bundled libraries](../../libraries/).
3. Select these **Tools** settings to match the [board configuration](../../../../.github/product.json).

   | Tools menu | Value |
   | --- | --- |
   | Board | ESP32S3 Dev Module |
   | Flash Size | 16MB (128Mb) |
   | Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
   | PSRAM | OPI PSRAM |
   | USB CDC On Boot | Enabled |

4. Open [05_LVGL_Widgets.ino](05_LVGL_Widgets.ino) and click **Upload**.

## Expected Result

The playback controls respond to touch, and the interface rotates as you tilt the board. The serial monitor shows touch coordinates at 115200 baud.

## Troubleshooting

The sketch calls `lv_demo_music()` and simulates playback without audio output. To trigger another rotation, bring the board back to a level position before tilting it again.
