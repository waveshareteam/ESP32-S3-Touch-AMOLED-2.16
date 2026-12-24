# ESP-Brookesia 桌面

[English](README.md) | [简体中文](README_ZH.md)

## 功能

启动 ESP-Brookesia 手机界面，加载已注册的 Squareline 应用。此示例默认关闭可选的 AI 框架。

## 硬件需求

- ESP32-S3-Touch-AMOLED-2.16 开发板

## 怎么运行

```bash
python -m pip install --upgrade esp-bmgr-assist
idf.py bmgr -b esp32_s3_touch_amoled_2_16
idf.py build flash monitor
```

## 预期现象

桌面状态栏显示时钟。点击 **Squareline** 图标即可打开演示应用。

## 常见问题

若 UART 日志显示乱码，请按 [sdkconfig.defaults](sdkconfig.defaults) 将串口监视器波特率设为 2000000。
