# AXP2101 电源监测

[English](README.md) | [简体中文](README_ZH.md)

## 功能

通过 I²C 读取 AXP2101 电源管理芯片的数据，并配置电池充电参数。

## 硬件需求

- ESP32-S3-Touch-AMOLED-2.16 开发板
- 兼容电池（可选，用于查看充放电数据）

## 怎么运行

```bash
python -m pip install --upgrade esp-bmgr-assist
idf.py bmgr -b esp32_s3_touch_amoled_2_16
idf.py build flash monitor
```

## 预期现象

串口监视器先列出各路供电电压，随后每秒输出一次温度、电压和充电状态。

## 常见问题

示例仅通过串口输出。AXP2101 检测到电池后才会定期输出电量百分比。
