# Audio spectrum analyzer

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Combines the two microphone channels and uses a 1,024-point FFT to measure the frequency content of the sound.

## Hardware Required

- ESP32-S3-Touch-AMOLED-2.16 development board

## How to Run

```bash
python -m pip install --upgrade esp-bmgr-assist
idf.py bmgr -b esp32_s3_touch_amoled_2_16
idf.py build flash monitor
```

## Expected Result

Speak near the onboard microphones. The display shows 64 colored bars and peak markers that respond to the sound.

## Troubleshooting

If the bars do not move, check the serial monitor for `Audio codec init failed` or `I2S read error`.
