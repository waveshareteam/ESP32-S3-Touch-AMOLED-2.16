# AXP2101 power dashboard

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Displays live AXP2101 power and battery readings using LVGL.

## Hardware Required

- ESP32-S3-Touch-AMOLED-2.16 development board
- A compatible battery for battery level and charging data (optional)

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

4. Open [03_LVGL_AXP2101_ADC_Data.ino](03_LVGL_AXP2101_ADC_Data.ino) and click **Upload**.

## Expected Result

The screen shows the power chip temperature, charging state, and battery, USB and system voltages. The battery percentage appears when a battery is detected.

## Troubleshooting

If the serial monitor shows `PMU is not online...` at 115200 baud, the sketch has stopped before initializing the display.
