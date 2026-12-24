# ESP-Brookesia launcher

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Starts the ESP-Brookesia phone interface and loads the registered Squareline app. The optional AI framework is disabled in this example.

## Hardware Required

- ESP32-S3-Touch-AMOLED-2.16 development board

## How to Run

```bash
python -m pip install --upgrade esp-bmgr-assist
idf.py bmgr -b esp32_s3_touch_amoled_2_16
idf.py build flash monitor
```

## Expected Result

The launcher shows a status bar with a clock. Tap **Squareline** to open the demo.

## Troubleshooting

If the UART log looks garbled, set the serial monitor to 2,000,000 baud as configured in [sdkconfig.defaults](sdkconfig.defaults).
