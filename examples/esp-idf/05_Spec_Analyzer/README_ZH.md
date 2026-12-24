# 音频频谱分析仪

[English](README.md) | [简体中文](README_ZH.md)

## 功能

将两路麦克风信号混合，用 1024 点快速傅里叶变换（FFT）分析声音的频率成分。

## 硬件需求

- ESP32-S3-Touch-AMOLED-2.16 开发板

## 怎么运行

```bash
python -m pip install --upgrade esp-bmgr-assist
idf.py bmgr -b esp32_s3_touch_amoled_2_16
idf.py build flash monitor
```

## 预期现象

对着板载麦克风说话，屏幕上的 64 根彩色频谱柱及峰值标记会随声音变化。

## 常见问题

如果频谱柱没有变化，请查看串口监视器是否输出 `Audio codec init failed` 或 `I2S read error`。
