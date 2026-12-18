# ES8311 playback and echo

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Plays a built-in PCM sample through the ES8311, then sends incoming I²S audio back to the speaker.

## Hardware Required

- ESP32-S3-Touch-AMOLED-2.16 development board
- A speaker connected to the board’s speaker output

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

4. Open [07_ES8311.ino](07_ES8311.ino) and click **Upload**.

## Expected Result

After the sample ends, the serial monitor shows `[echo] Echo start` at 115200 baud. Speak near the microphones to hear your voice through the speaker.

## Troubleshooting

If playback stops, check the serial monitor for `[echo] i2s read failed` or `[echo] i2s write failed`.
