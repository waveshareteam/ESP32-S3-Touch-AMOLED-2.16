# Factory components

[English](README.md) | [简体中文](README_ZH.md)

The [launcher](../main/main.cpp) registers the apps in display order. The [square theme](../main/square_theme.hpp) sets the grid, status bar and navigation handle. The application reuses [Brookesia](../../esp-idf/03_esp-brookesia/components/brookesia_core/) from the standalone example.

## Board and display

ESP Board Manager applies the [factory settings](esp32_s3_touch_amoled_2_16/) to the Waveshare board definition. [Factory I/O](factory_io/) uses the resulting device handles for the display, touch and storage. The local YAML files enable four-slot ES7210 input, defer card mounting and limit the QSPI transfer size. LVGL uses two four-line internal DMA buffers and an internal task stack so callbacks can write to flash.

## Audio and media

[Audio sessions](audio_session/) coordinate ES8311 playback and ES7210 capture across Music, Video, Spectrum and AIChats. Each app must stop its workers and close the codec before releasing its session. [Fonts](app_fonts/) load from SPIFFS and [text conversion](text_codec/) handles Chinese titles and lyrics.

## Xiaozhi expressions

AIChats uses [ESP Emote Gen Player](https://github.com/espressif2022/esp_emote_gen_player) to play nine pixel cat animations. The [generator](XiaozhiApp/assets/generate_emotes.py) creates the pack at configure time and the full build appends it to the application image. The player maps it from flash and LVGL redraws only the changed regions.

The **Hi ESP** WakeNet 9 model lives in its own partition. Use `idf.py flash` when changing the wake word to update both the model and application.

## Storage

[Storage leases](storage_service/) keep the card mounted while an app owns files. Close files before releasing a lease. The [USB reader](usb_storage/) starts in a separate boot session after safe ejection, so the host has exclusive access to the card. The next normal boot restores the serial interface.
