# AXP2101 power monitor

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Reads the AXP2101 power management chip over I²C and configures battery charging.

## Hardware Required

- ESP32-S3-Touch-AMOLED-2.16 development board
- A compatible battery for charge and discharge readings (optional)

## How to Run

```bash
python -m pip install --upgrade esp-bmgr-assist
idf.py bmgr -b esp32_s3_touch_amoled_2_16
idf.py build flash monitor
```

## Expected Result

The serial monitor lists the supply rails at startup, then prints temperature, voltage and charging status once a second.

## Troubleshooting

This example uses only the serial monitor for output. The periodic battery percentage appears only when the AXP2101 detects a battery.
