# 沉浸式方块

[English](README.md) | [简体中文](README_ZH.md)

## 功能

读取 QMI8658 加速度数据，控制 LVGL 界面中彩色图形的移动。

## 硬件需求

- ESP32-S3-Touch-AMOLED-2.16 开发板

## 怎么运行

将开发板屏幕朝上平放在水平桌面上，启动校准期间保持静止。

```bash
python -m pip install --upgrade esp-bmgr-assist
idf.py bmgr -b esp32_s3_touch_amoled_2_16
idf.py build flash monitor
```

## 预期现象

校准后，倾斜开发板即可移动图形。图形碰到屏幕边缘或其他图形时会停止移动。

## 常见问题

若开发板水平静置时图形仍在漂移，将开发板放平后按 **BOOT** 键重新校准。
