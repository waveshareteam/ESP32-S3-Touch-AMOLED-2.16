# ES7210 voice activity detection

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Captures microphone audio at 16 kHz through the ES7210 and checks each 30 ms frame for speech.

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

4. Open [06_ES7210.ino](06_ES7210.ino) and click **Upload**.

## Expected Result

Open the serial monitor at 115200 baud and speak near the microphones. Each frame classified as speech produces a timestamp in milliseconds followed by `Speech detected`.

## Troubleshooting

The sketch reports results over serial only. If `Memory allocation failed!` repeats, the audio buffer could not be allocated.
