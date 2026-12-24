# 出厂固件组件

[English](README.md) | [简体中文](README_ZH.md)

[启动器](../main/main.cpp)按桌面显示顺序注册应用。[方屏主题](../main/square_theme.hpp)定义图标网格、状态栏和底部手势条。工程复用独立示例中的 [Brookesia 核心](../../esp-idf/03_esp-brookesia/components/brookesia_core/)。

## 板级配置与显示

ESP Board Manager 将[出厂设置](esp32_s3_touch_amoled_2_16/)应用到微雪板卡定义。[出厂设备接口](factory_io/)使用对应的设备句柄管理显示、触摸和存储。工程中的 YAML 文件设置 ES7210 四时隙输入、延迟挂载存储卡并限制 QSPI 传输大小。LVGL 使用两个 4 行的内部 DMA 缓冲区，主任务栈位于内部 RAM，以便回调写入 Flash。

## 音频与媒体

[音频会话](audio_session/)协调音乐、视频、频谱和小智对 ES8311 和 ES7210 的使用。应用应先停止音频任务、关闭编解码器，再释放会话。[字体组件](app_fonts/)从 SPIFFS 加载字体，[文本转换组件](text_codec/)负责中文标题和歌词的转码。

## 小智表情

小智使用 [ESP Emote Gen Player](https://github.com/espressif2022/esp_emote_gen_player) 播放像素猫的 9 段动画。[生成脚本](XiaozhiApp/assets/generate_emotes.py)在配置时创建资源包，完整构建将其附在应用镜像尾部。运行时从 Flash 映射表情包，LVGL 只重画发生变化的区域。

唤醒词 **Hi ESP** 使用独立的 WakeNet 9 模型分区。更换唤醒词后请用 `idf.py flash` 同步模型和应用。

## 存储

应用通过[存储服务](storage_service/)申请使用存储卡，关闭所有文件后再释放。[USB 读卡器](usb_storage/)会在安全卸载后重启，让电脑独占存储卡。退出读卡器后设备会再次重启，恢复串口。
