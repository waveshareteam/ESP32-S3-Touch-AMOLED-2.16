# Hello World on the AMOLED display

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Draws text with Arduino GFX over the CO5300 display’s QSPI interface.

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

4. Open [01_HelloWorld.ino](01_HelloWorld.ino) and click **Upload**.

## Expected Result

The screen first shows a red `Hello World!` on black. After five seconds, new messages appear every 200 ms at random positions, sizes and colors.

## Troubleshooting

If the screen stays blank, check the serial monitor at 115200 baud for `gfx->begin() failed!`.
