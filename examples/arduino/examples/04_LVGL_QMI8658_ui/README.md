# QMI8658 acceleration chart

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Plots the three QMI8658 acceleration axes in a scrolling LVGL chart with 20 samples per axis.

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

4. Open [04_LVGL_QMI8658_ui.ino](04_LVGL_QMI8658_ui.ino) and click **Upload**.

## Expected Result

Tilt the board to change the red (X), green (Y) and blue (Z) traces. Open the serial monitor at 115200 baud to see the numeric `ACCEL` readings.

## Troubleshooting

If the serial monitor shows `Failed to find QMI8658`, the sketch waits indefinitely. Use the bundled SensorLib, which defines `QMI8658_L_SLAVE_ADDRESS` as `0x6B`.
