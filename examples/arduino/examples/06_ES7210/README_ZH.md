# ES7210 语音活动检测

[English](README.md) | [简体中文](README_ZH.md)

## 功能

通过 ES7210 以 16 kHz 采集麦克风音频，每帧 30 毫秒，逐帧检测是否有人声。

## 硬件需求

- ESP32-S3-Touch-AMOLED-2.16 开发板

## 怎么运行

1. 在开发板管理器中安装 [仓库首页](../../../../README_ZH.md) 所列版本的 `esp32` 开发板包。
2. 将 Arduino IDE 的项目文件夹位置设为 `examples/arduino/`，以使用[随附的库](../../libraries/)。
3. 根据[开发板配置](../../../../.github/product.json)，在「工具」菜单中设置以下选项。

   | 工具菜单 | 取值 |
   | --- | --- |
   | 开发板 | ESP32S3 Dev Module |
   | Flash Size | 16MB (128Mb) |
   | Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
   | PSRAM | OPI PSRAM |
   | USB CDC On Boot | Enabled |

4. 打开 [06_ES7210.ino](06_ES7210.ino)，点击「上传」。

## 预期现象

将串口监视器设为 115200 波特，对着麦克风说话。每检测到一帧语音，串口就会输出毫秒时间戳和 `Speech detected`。

## 常见问题

检测结果仅通过串口输出。如果反复出现 `Memory allocation failed!`，说明音频缓冲区分配失败。
