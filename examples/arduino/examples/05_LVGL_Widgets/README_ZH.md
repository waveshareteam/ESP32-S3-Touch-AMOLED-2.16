# LVGL 音乐界面的触摸与自动旋转

[English](README.md) | [简体中文](README_ZH.md)

## 功能

运行 LVGL 音乐播放器界面，使用 CST9220 读取触摸输入、QMI8658 检测屏幕朝向。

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

4. 打开 [05_LVGL_Widgets.ino](05_LVGL_Widgets.ino)，点击「上传」。

## 预期现象

点击播放控件或倾斜开发板，界面会响应触摸或旋转。将串口监视器设为 115200 波特可查看触摸坐标。

## 常见问题

草图调用 `lv_demo_music()` 模拟播放，无音频输出。再次旋转前，请先将开发板放平再倾斜。
