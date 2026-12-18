// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Commands are serialized by the Music app's LVGL callbacks. Only the decoder
// task operates the codec, and a paused track keeps its decoder and file.
esp_err_t music_audio_init(void);
esp_err_t music_audio_play_file(const char *path, uint32_t start_offset);
esp_err_t music_audio_resume(void);
esp_err_t music_audio_pause(void);
esp_err_t music_audio_stop(void);

bool music_audio_is_playing(void);
uint32_t music_audio_position_ms(void);
uint8_t music_audio_level(void);
bool music_audio_take_finished(void);
bool music_audio_take_error(void);

#ifdef __cplusplus
}
#endif
