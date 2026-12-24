# Tilt-controlled shapes

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

Moves colored shapes on an LVGL screen using acceleration readings from the QMI8658.

## Hardware Required

- ESP32-S3-Touch-AMOLED-2.16 development board

## How to Run

Place the board face up on a level surface and keep it still during startup calibration.

```bash
python -m pip install --upgrade esp-bmgr-assist
idf.py bmgr -b esp32_s3_touch_amoled_2_16
idf.py build flash monitor
```

## Expected Result

After calibration, tilt the board to move the shapes. They stop at the screen edges or when they meet other shapes.

## Troubleshooting

If the shapes drift while the board is level, lay it flat and press **BOOT** to recalibrate.
