# LVGL 显示 AXP2101 电源数据

[English](README.md) | [简体中文](README_ZH.md)

## 功能

使用 LVGL 实时显示 AXP2101 读取的供电和电池数据。

## 硬件需求

- ESP32-S3-Touch-AMOLED-2.16 开发板
- 兼容电池（可选，用于查看电量和充电数据）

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

4. 打开 [03_LVGL_AXP2101_ADC_Data.ino](03_LVGL_AXP2101_ADC_Data.ino)，点击「上传」。

## 预期现象

屏幕显示电源芯片温度、充电状态以及电池、USB 和系统电压。检测到电池后还会显示电量百分比。

## 常见问题

若串口监视器在 115200 波特下显示 `PMU is not online...`，说明程序停在电源芯片初始化阶段，尚未启动屏幕。
