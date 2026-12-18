# Arduino GFX 字符表

[English](README.md) | [简体中文](README_ZH.md)

## 功能

使用 Arduino GFX 内置字体绘制字符表。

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

4. 打开 [02_GFX_AsciiTable.ino](02_GFX_AsciiTable.ino)，点击「上传」。

## 预期现象

屏幕显示黑底白字的字符表，绿色列号和蓝色行号均以十六进制表示。

## 常见问题

字符表仅在启动时绘制一次，复位开发板可重新绘制。
