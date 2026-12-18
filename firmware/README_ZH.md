# 出厂固件

[English](README.md) | [简体中文](README_ZH.md)

从 `0x0` 烧录下方 16 MiB 合并镜像，即可恢复 ESP32-S3-Touch-AMOLED-2.16 的出厂固件。[出厂源码](../examples/factory/README_ZH.md)包含方屏桌面和编译说明。

| 文件 | 用途 |
| --- | --- |
| [ESP32-S3-Touch-AMOLED-2.16_FactoryOnly_20261218.bin](ESP32-S3-Touch-AMOLED-2.16_FactoryOnly_20261218.bin) | 12 个应用的方屏桌面，支持 Hi ESP 唤醒、动态表情和 USB 读卡器 |

SHA-256 `d9712d5ec28390bd4c555fa16e1e4b3372adb4a15aac2d2ff9426c4a46841f00`

请先备份数据。以下命令会擦除整个 Flash 并恢复出厂固件，请将 `<PORT>` 替换为开发板串口。

```bash
python -m pip install esptool
python -m esptool --chip esp32s3 --port <PORT> erase-flash
python -m esptool --chip esp32s3 --port <PORT> write-flash 0x0 ESP32-S3-Touch-AMOLED-2.16_FactoryOnly_20261218.bin
```
