# LVGL 9 图形性能测试

[English](README.md) | [简体中文](README_ZH.md)

## 功能

在 AMOLED 屏幕上运行 LVGL 9 渲染性能测试。

## 硬件需求

- ESP32-S3-Touch-AMOLED-2.16 开发板

## 怎么运行

```bash
python -m pip install --upgrade esp-bmgr-assist
idf.py bmgr -b esp32_s3_touch_amoled_2_16
idf.py build flash monitor
```

## 预期现象

屏幕自动切换绘图测试场景，性能监视器显示帧率。

## 常见问题

[main.c](main/main.c) 默认调用 `lv_demo_benchmark()`。如需体验音乐或控件演示，请将该调用换成对应的演示函数。
