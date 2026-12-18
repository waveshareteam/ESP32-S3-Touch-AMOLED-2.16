# Factory firmware

[English](README.md) | [简体中文](README_ZH.md)

Flash the 16 MiB combined image at offset `0x0` to restore the ESP32-S3-Touch-AMOLED-2.16. The [factory source](../examples/factory/) includes the square desktop and build instructions.

| File | Purpose |
| --- | --- |
| [ESP32-S3-Touch-AMOLED-2.16_FactoryOnly_20261218.bin](ESP32-S3-Touch-AMOLED-2.16_FactoryOnly_20261218.bin) | 12-app desktop with Hi ESP wake-up, animated expressions and a USB card reader |

SHA-256 `d9712d5ec28390bd4c555fa16e1e4b3372adb4a15aac2d2ff9426c4a46841f00`

Back up your data first. The following commands erase all flash contents and restore the factory firmware. Replace `<PORT>` with the board's serial port.

```bash
python -m pip install esptool
python -m esptool --chip esp32s3 --port <PORT> erase-flash
python -m esptool --chip esp32s3 --port <PORT> write-flash 0x0 ESP32-S3-Touch-AMOLED-2.16_FactoryOnly_20261218.bin
```
