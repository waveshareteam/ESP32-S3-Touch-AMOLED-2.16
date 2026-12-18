# ES8311 播放与回声测试

[English](README.md) | [简体中文](README_ZH.md)

## 功能

使用 ES8311 播放内置 PCM 音频片段，随后将 I²S 输入的音频实时送到扬声器。

## 硬件需求

- ESP32-S3-Touch-AMOLED-2.16 开发板
- 接在开发板扬声器接口上的扬声器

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

4. 打开 [07_ES8311.ino](07_ES8311.ino)，点击「上传」。

## 预期现象

音频片段结束后，串口监视器在 115200 波特下显示 `[echo] Echo start`。对着麦克风说话，可从扬声器听到自己的声音。

## 常见问题

若回放中断，请查看串口监视器是否出现 `[echo] i2s read failed` 或 `[echo] i2s write failed`。
