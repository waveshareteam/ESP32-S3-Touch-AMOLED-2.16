# Arduino GFX character table

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Draws a grid of characters using the built-in Arduino GFX font.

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

4. Open [02_GFX_AsciiTable.ino](02_GFX_AsciiTable.ino) and click **Upload**.

## Expected Result

White characters appear on a black background, with green column numbers and blue row numbers in hexadecimal.

## Troubleshooting

The table is drawn once at startup. Reset the board to draw it again.
