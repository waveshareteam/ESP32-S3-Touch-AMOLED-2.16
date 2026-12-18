# Factory touchscreen desktop

[English](README.md) | [简体中文](README_ZH.md)

## What It Does

The 480 × 480 launcher includes Music, Gallery, Video, Reader, Pomodoro, Motion, AIChats, Settings, Calculator, Draw, Spectrum and Buttons. Use these folders at the root of the microSD card.

| Folder | Contents |
| --- | --- |
| `music` | MP3, 16-bit PCM WAV and optional matching LRC lyrics |
| `pictures` | Baseline JPEG and PNG images |
| `videos` | MJPEG up to 480 × 480 in AVI, MP4, MOV or M4V with optional AAC, MP3 or 16-bit PCM audio |
| `books` | UTF-8, GBK or UTF-16 text files with the TXT extension |
| `fonts` | Optional TTF fallback font for Reader |

| App | Controls |
| --- | --- |
| AIChats | Tap the character or say **Hi ESP** to talk. Tap **Cat** or **Orb**, or hold the character, to change its appearance. |
| Music | Returning home releases the audio channel. Tap Play to continue the track when you return. |
| Spectrum | Swipe between four views. Tap to freeze or resume. |
| Motion | Swipe left twice to find Star Roll. Tilt to collect stars, tap to center the ball and hold to reset the score. |
| Draw | Try the rainbow pen, change the stroke width or tap Mirror to draw symmetrically. |

## Hardware Required

Use the ESP32-S3-Touch-AMOLED-2.16 and a USB data cable. Built-in music plays without a card, other media use a FAT-formatted microSD card, and AIChats requires 2.4 GHz Wi-Fi.

## How to Run

Keep the shared [Brookesia core](../esp-idf/03_esp-brookesia/components/brookesia_core/) and [SPIFFS assets](spiffs/) in place, then run the command below in this directory with the ESP-IDF version on the [home page](../../README.md). CMake generates the board configuration, so set `ESP_BOARD_MANAGER_SKIP_GEN_CHECK=1` first if esp-bmgr-assist is installed.

```bash
idf.py set-target esp32s3 build flash monitor
```

## Expected Result

Tap any of the twelve icons on the single home screen to open an app. Swipe up from the bottom edge and release to return home, or hold for a second before releasing to see recent apps.

## Troubleshooting

For AIChats, connect in **Settings → WLAN**, open the app and follow the activation prompt at [xiaozhi.me](https://xiaozhi.me/). Before selecting **Settings → Storage → USB card reader**, close apps using the card, then let the board restart, eject the drive on your computer and hold the on-screen return button to restore the desktop and USB serial port.
