# LVGL 9 graphics benchmark

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Runs the LVGL 9 rendering benchmark on the AMOLED display.

## Hardware Required

- ESP32-S3-Touch-AMOLED-2.16 development board

## How to Run

```bash
python -m pip install --upgrade esp-bmgr-assist
idf.py bmgr -b esp32_s3_touch_amoled_2_16
idf.py build flash monitor
```

## Expected Result

A series of drawing tests runs automatically. The performance monitor shows the frame rate.

## Troubleshooting

The default call in [main.c](main/main.c) is `lv_demo_benchmark()`. To try the music or widgets demo, enable its call in place of the benchmark.
