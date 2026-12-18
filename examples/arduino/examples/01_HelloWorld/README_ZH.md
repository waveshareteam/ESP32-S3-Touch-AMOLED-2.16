# AMOLED 显示 Hello World

[English](README.md) | [简体中文](README_ZH.md)

## 功能

使用 Arduino GFX 通过 QSPI 接口在 CO5300 屏幕上绘制文字。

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

4. 打开 [01_HelloWorld.ino](01_HelloWorld.ino)，点击「上传」。

## 预期现象

屏幕先显示黑底红字 `Hello World!`。5 秒后，每隔 200 毫秒在随机位置绘制一条大小和颜色随机的消息。

## 常见问题

如果屏幕一直没有显示，请将串口监视器设为 115200 波特，查看是否出现 `gfx->begin() failed!`。
