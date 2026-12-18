# 方屏出厂桌面

[English](README.md) | [简体中文](README_ZH.md)

## 功能

480 × 480 触摸桌面提供音乐、相册、视频、阅读器、番茄钟、运动、AIChats 小智、设置、计算器、画板、频谱和按键检测。媒体文件放在 microSD 卡根目录下的对应文件夹中。

| 文件夹 | 内容 |
| --- | --- |
| `music` | MP3、16 位 PCM WAV 和可选的同名 LRC 歌词 |
| `pictures` | 基线 JPEG、PNG |
| `videos` | 画面不超过 480 × 480 的 MJPEG 视频，支持 AVI、MP4、MOV 和 M4V 容器，可带 AAC、MP3 或 16 位 PCM 音轨 |
| `books` | UTF-8、GBK 或 UTF-16 编码的 TXT 文件 |
| `fonts` | 阅读器可选的 TTF 补充字体 |

| 操作 | 使用方法 |
| --- | --- |
| 小智对话 | 在 **AIChats** 中点按角色或说 **Hi ESP** 唤醒。点 **Cat** 或 **Orb** 切换角色，也可以长按角色切换。 |
| 音频切换 | 退出到桌面后释放音频通道。返回 Music 时点播放继续原曲。 |
| 频谱 | 左右滑动切换四种视图，轻点冻结或恢复。 |
| 滚珠集星 | 在 Motion 左滑两次进入 Star Roll，倾斜屏幕收集星星，轻点归中，长按清零。 |
| 涂鸦 | 在 Draw 选择彩虹笔和笔宽，点击 Mirror 开启对称绘制。 |

## 硬件需求

使用 ESP32-S3-Touch-AMOLED-2.16 和 USB 数据线，播放内置音乐无需插卡。读写媒体文件需要 FAT 格式的 microSD 卡，使用小智需要连接 2.4 GHz Wi-Fi。

## 怎么运行

保留仓库中的 [Brookesia 核心](../esp-idf/03_esp-brookesia/components/brookesia_core/) 和 [SPIFFS 素材](spiffs/)，在[首页](../../README_ZH.md)指定的 ESP-IDF 环境中进入本目录构建。工程通过 CMake 生成板级配置，已安装 esp-bmgr-assist 时请先设置环境变量 `ESP_BOARD_MANAGER_SKIP_GEN_CHECK=1`。

```bash
idf.py set-target esp32s3 build flash monitor
```

## 预期现象

桌面以四列三行显示全部应用，点按图标打开应用，从底边上滑后松手返回桌面，上滑后按住一秒可查看最近使用的应用。首次使用小智时，在 **Settings → WLAN** 或小智的 **Connect Wi-Fi** 页面联网，再打开 **AIChats** 并按屏幕提示在[小智控制台](https://xiaozhi.me/)激活。

## 常见问题

使用 **Settings → Storage → USB card reader** 前先关闭占用存储卡的应用，确认后设备会重启并将 USB 切换为读卡器。请先在电脑上安全弹出磁盘，再按屏幕提示长按返回桌面，USB 串口会重新连接。
