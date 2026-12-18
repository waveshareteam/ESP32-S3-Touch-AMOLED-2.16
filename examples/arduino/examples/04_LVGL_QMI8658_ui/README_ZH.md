# QMI8658 加速度曲线

[English](README.md) | [简体中文](README_ZH.md)

## 功能

使用 LVGL 绘制 QMI8658 三轴加速度滚动曲线，每轴显示最近 20 个采样点。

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

4. 打开 [04_LVGL_QMI8658_ui.ino](04_LVGL_QMI8658_ui.ino)，点击「上传」。

## 预期现象

倾斜开发板，观察红色（X）、绿色（Y）和蓝色（Z）曲线的变化。在串口监视器中选择 115200 波特可查看 `ACCEL` 数值。

## 常见问题

若串口监视器显示 `Failed to find QMI8658`，程序会一直等待。请使用随附的 SensorLib，其中 `QMI8658_L_SLAVE_ADDRESS` 对应 `0x6B`。
