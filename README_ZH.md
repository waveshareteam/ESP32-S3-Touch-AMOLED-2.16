<div align="center">
  <h1>ESP32-S3-Touch-AMOLED-2.16</h1>
  <p><strong>配备 2.16 英寸 480 × 480 QSPI AMOLED 触摸屏的 ESP32-S3 开发板</strong></p>
  <p><a href="README.md">English</a> | <strong>简体中文</strong></p>
  <p>
    <a href="https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/actions/workflows/build.yml"><img alt="构建" src="https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/actions/workflows/build.yml/badge.svg"></a>
    <a href="https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/releases/latest"><img alt="最新版本" src="https://img.shields.io/github/v/release/waveshareteam/ESP32-S3-Touch-AMOLED-2.16"></a>
    <a href="LICENSE"><img alt="许可证" src="https://img.shields.io/github/license/waveshareteam/ESP32-S3-Touch-AMOLED-2.16"></a>
  </p>
  <p>
    <a href="https://www.waveshare.com/esp32-s3-touch-amoled-2.16.htm">🛒 产品</a> &middot;
    <a href="https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/releases/latest">📦 固件</a> &middot;
    <a href="examples/esp-idf/">🧩 ESP-IDF</a> &middot;
    <a href="examples/arduino/examples/">🔧 Arduino</a> &middot;
    <a href="https://docs.waveshare.net/ESP32-S3-Touch-AMOLED-2.16/">📖 文档</a>
  </p>
  <p><img src="docs/images/esp32-s3-touch-amoled-2.16.jpg" alt="ESP32-S3-Touch-AMOLED-2.16 开发板" width="500"></p>
</div>

---

## ✨ 概述

ESP32-S3-Touch-AMOLED-2.16 集成了方形触摸屏、六轴运动传感器、音频和电池管理电路。可以用单个示例调试外设，也可以编译[出厂桌面](examples/factory/README_ZH.md)，体验音乐播放、阅读和语音助手。

| 功能 | 器件或接口 |
| --- | --- |
| 主控 | ESP32-S3R8 |
| 存储器 | 16 MB Flash，8 MB PSRAM |
| 显示 | 2.16 英寸 480 × 480 AMOLED，CO5300，QSPI 接口 |
| 触摸 | CST9220 电容触控，I²C 接口 |
| 电源与时钟 | AXP2101 和 PCF85063A |
| 运动 | QMI8658 六轴传感器 |
| 音频 | ES7210 麦克风 ADC 和 ES8311 编解码器 |
| 存储卡 | microSD，单线 SDMMC 接口 |

## 📦 快速开始

1. 从[最新版本](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/releases/latest)下载所需示例的 `*-combined.zip`。
2. 解压后运行 `python -m pip install esptool` 安装烧录工具。
3. 通过 USB 数据线连接开发板。
4. 将 `<PORT>` 替换为开发板串口，在 Windows 运行 `flash_combined.bat <PORT>`，在 Linux 运行 `./flash_combined.sh <PORT>`。
5. 如果开发板没有自动重启，请手动复位。

恢复出厂演示时，请在 [`firmware`](firmware/) 目录下载文件名带 `FactoryOnly` 的文件。

## 🧪 示例

### ESP-IDF

请保留整个 `examples` 目录。示例和出厂工程均使用 `waveshare/waveshare_boards` 0.3.9，在工程目录按说明运行 `idf.py bmgr -b esp32_s3_touch_amoled_2_16` 选板。

| 示例 | 主要功能 |
| --- | --- |
| [01_AXP2101](examples/esp-idf/01_AXP2101/README_ZH.md) | 通过串口查看 AXP2101 电源轨和充电状态 |
| [02_lvgl_demo_v9](examples/esp-idf/02_lvgl_demo_v9/README_ZH.md) | 运行 LVGL 9 图形性能测试 |
| [03_esp-brookesia](examples/esp-idf/03_esp-brookesia/README_ZH.md) | 在 ESP-Brookesia 桌面启动 Squareline 应用 |
| [04_Immersive_block](examples/esp-idf/04_Immersive_block/README_ZH.md) | 倾斜开发板控制彩色方块移动 |
| [05_Spec_Analyzer](examples/esp-idf/05_Spec_Analyzer/README_ZH.md) | 显示麦克风输入的 64 段频谱 |

### Arduino

| 示例 | 主要功能 |
| --- | --- |
| [01_HelloWorld](examples/arduino/examples/01_HelloWorld/README_ZH.md) | 在 AMOLED 屏幕上绘制文字 |
| [02_GFX_AsciiTable](examples/arduino/examples/02_GFX_AsciiTable/README_ZH.md) | 用 Arduino GFX 显示字符表 |
| [03_LVGL_AXP2101_ADC_Data](examples/arduino/examples/03_LVGL_AXP2101_ADC_Data/README_ZH.md) | 用 LVGL 显示电源和电池数据 |
| [04_LVGL_QMI8658_ui](examples/arduino/examples/04_LVGL_QMI8658_ui/README_ZH.md) | 绘制 QMI8658 三轴加速度曲线 |
| [05_LVGL_Widgets](examples/arduino/examples/05_LVGL_Widgets/README_ZH.md) | 体验触控和自动旋转的 LVGL 音乐界面 |
| [06_ES7210](examples/arduino/examples/06_ES7210/README_ZH.md) | 通过 ES7210 检测人声活动 |
| [07_ES8311](examples/arduino/examples/07_ES8311/README_ZH.md) | 播放内置 PCM 片段并将 I²S 输入送至扬声器 |

草图共用仓库中的 [Arduino 库](examples/arduino/libraries/)，直接读取[板卡引脚映射](examples/arduino/libraries/board_config/pin_config.h)，无需运行 `bmgr`。

### 出厂固件

[出厂工程](examples/factory/README_ZH.md)提供 12 个应用和 USB 读卡器功能。编译时会一并打包内置音乐和语音提示。

## 🛠️ 开发环境

| 开发框架 | 版本 | 示例数 |
| --- | --- | ---: |
| ESP-IDF | `v6.1.1` | 5 |
| Arduino-ESP32 | `3.3.11` | 7 |
| 出厂固件（ESP-IDF） | `v6.1.1` | 1 |

## 📚 资料

- [原理图](hardware/schematic/)
- [机械资料（尺寸图和 3D 模型）](hardware/mechanical/)
- [产品页](https://www.waveshare.com/esp32-s3-touch-amoled-2.16.htm)
- [Wiki](https://docs.waveshare.net/ESP32-S3-Touch-AMOLED-2.16/)

## 🤝 支持

- 遇到示例或仓库问题，请[提交 issue](https://gitee.com/waveshare/ESP32-S3-Touch-AMOLED-2.16/issues)。
- 产品使用、硬件或订单问题请联系[微雪技术支持](https://docs.waveshare.net/ESP32-S3-Touch-AMOLED-2.16/Technical-Support/)。

## 📄 许可证

Apache License 2.0，详见 [LICENSE](LICENSE)。
