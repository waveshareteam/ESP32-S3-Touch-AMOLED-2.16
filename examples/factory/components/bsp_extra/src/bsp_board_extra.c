/*
 * SPDX-FileCopyrightText: 2015-2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include "esp_log.h"
#include "esp_check.h"
#include "esp_err.h"
#include "driver/i2s_std.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_board_manager.h"
#include "esp_board_manager_defs.h"
#include "dev_audio_codec.h"

#include "bsp/esp-bsp.h"
#include "bsp_board_extra.h"

static const char *TAG = "bsp_extra_board";

static esp_codec_dev_handle_t play_dev_handle;
static esp_codec_dev_handle_t record_dev_handle;

static bool _is_audio_init = false;
static int _volume_intensity = CODEC_DEFAULT_VOLUME;
static portMUX_TYPE _audio_session_mux = portMUX_INITIALIZER_UNLOCKED;
static bsp_extra_audio_owner_t _audio_session_owner = BSP_EXTRA_AUDIO_OWNER_NONE;


/**************************************************************************************************
 *
 * Extra Board Function
 *
 **************************************************************************************************/

static void update_result(esp_err_t *result, esp_err_t candidate)
{
    if (*result == ESP_OK && candidate != ESP_OK) {
        *result = candidate;
    }
}

static bool is_valid_audio_owner(bsp_extra_audio_owner_t owner)
{
    return owner > BSP_EXTRA_AUDIO_OWNER_NONE && owner < BSP_EXTRA_AUDIO_OWNER_MAX;
}

const char *bsp_extra_audio_owner_name(bsp_extra_audio_owner_t owner)
{
    switch (owner) {
    case BSP_EXTRA_AUDIO_OWNER_NONE:
        return "None";
    case BSP_EXTRA_AUDIO_OWNER_MUSIC:
        return "MusicPlayer";
    case BSP_EXTRA_AUDIO_OWNER_VIDEO:
        return "VideoPlayer";
    case BSP_EXTRA_AUDIO_OWNER_SPEC_ANALYZER:
        return "SpecAnalyzer";
    case BSP_EXTRA_AUDIO_OWNER_XIAOZHI:
        return "Xiaozhi";
    case BSP_EXTRA_AUDIO_OWNER_MAX:
    default:
        return "Invalid";
    }
}

bsp_extra_audio_owner_t bsp_extra_audio_session_get_owner(void)
{
    bsp_extra_audio_owner_t owner;
    portENTER_CRITICAL(&_audio_session_mux);
    owner = _audio_session_owner;
    portEXIT_CRITICAL(&_audio_session_mux);
    return owner;
}

esp_err_t bsp_extra_audio_session_acquire(bsp_extra_audio_owner_t owner)
{
    if (!is_valid_audio_owner(owner)) {
        ESP_LOGE(TAG, "Invalid audio owner: %d", (int)owner);
        return ESP_ERR_INVALID_ARG;
    }

    // A background worker can still be draining the last I2S transfer.
    // Never replace its token while it can still write or close the codec.
    const TickType_t start = xTaskGetTickCount();
    bsp_extra_audio_owner_t current_owner;
    for (;;) {
        portENTER_CRITICAL(&_audio_session_mux);
        current_owner = _audio_session_owner;
        if (current_owner == BSP_EXTRA_AUDIO_OWNER_NONE) {
            _audio_session_owner = owner;
        }
        portEXIT_CRITICAL(&_audio_session_mux);
        if (current_owner == BSP_EXTRA_AUDIO_OWNER_NONE || current_owner == owner ||
                xTaskGetTickCount() - start >= pdMS_TO_TICKS(500)) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    if (current_owner != BSP_EXTRA_AUDIO_OWNER_NONE) {
        ESP_LOGW(TAG, "Audio session busy: requested=%s, current=%s",
                 bsp_extra_audio_owner_name(owner),
                 bsp_extra_audio_owner_name(current_owner));
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(TAG, "Audio session acquired by %s", bsp_extra_audio_owner_name(owner));
    return ESP_OK;
}

esp_err_t bsp_extra_audio_session_release(bsp_extra_audio_owner_t owner)
{
    if (!is_valid_audio_owner(owner)) {
        ESP_LOGE(TAG, "Invalid audio owner: %d", (int)owner);
        return ESP_ERR_INVALID_ARG;
    }

    bsp_extra_audio_owner_t current_owner;
    portENTER_CRITICAL(&_audio_session_mux);
    current_owner = _audio_session_owner;
    if (current_owner == owner) {
        _audio_session_owner = BSP_EXTRA_AUDIO_OWNER_NONE;
    }
    portEXIT_CRITICAL(&_audio_session_mux);

    if (current_owner != owner) {
        ESP_LOGE(TAG, "Audio session release rejected: requested=%s, current=%s",
                 bsp_extra_audio_owner_name(owner),
                 bsp_extra_audio_owner_name(current_owner));
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(TAG, "Audio session released by %s", bsp_extra_audio_owner_name(owner));
    return ESP_OK;
}

esp_err_t bsp_extra_i2s_read(void *audio_buffer, size_t len, size_t *bytes_read, uint32_t timeout_ms)
{
    /* esp_codec_dev has no caller timeout parameter; its I2S data
     * interface uses a fixed 1000 ms read wait. */
    (void)timeout_ms;
    if (bytes_read) {
        *bytes_read = 0;
    }
    ESP_RETURN_ON_FALSE(record_dev_handle && audio_buffer, ESP_ERR_INVALID_STATE, TAG, "Capture codec is not initialized");
    esp_err_t ret = ESP_OK;
    ret = esp_codec_dev_read(record_dev_handle, audio_buffer, len);
    if (ret == ESP_OK && bytes_read) {
        *bytes_read = len;
    }
    return ret;
}

esp_err_t bsp_extra_i2s_write(void *audio_buffer, size_t len, size_t *bytes_written, uint32_t timeout_ms)
{
    /* esp_codec_dev has no caller timeout parameter; its I2S data
     * interface uses a fixed 1000 ms write wait. */
    (void)timeout_ms;
    if (bytes_written) {
        *bytes_written = 0;
    }
    ESP_RETURN_ON_FALSE(play_dev_handle && audio_buffer, ESP_ERR_INVALID_STATE, TAG, "Player is not initialized");
    esp_err_t ret = ESP_OK;
    ret = esp_codec_dev_write(play_dev_handle, audio_buffer, len);
    if (ret == ESP_OK && bytes_written) {
        *bytes_written = len;
    }
    return ret;
}

esp_err_t bsp_extra_codec_set_fs(uint32_t rate, uint32_t bits_cfg, i2s_slot_mode_t ch)
{
    ESP_RETURN_ON_FALSE(play_dev_handle && record_dev_handle, ESP_ERR_INVALID_STATE,
                        TAG, "Codec is not initialized");
    ESP_RETURN_ON_ERROR(bsp_extra_codec_dev_stop(), TAG, "Close codec devices failed");

    esp_codec_dev_sample_info_t output_fs = {
        .sample_rate = rate,
        .channel = ch,
        .bits_per_sample = bits_cfg,
    };

    int ret = esp_codec_dev_open(play_dev_handle, &output_fs);
    if (ret == ESP_CODEC_DEV_OK) {
        ret = esp_codec_dev_set_out_mute(play_dev_handle, false);
    }
    if (ret == ESP_CODEC_DEV_OK) {
        ret = esp_codec_dev_set_out_vol(play_dev_handle, _volume_intensity);
    }
    if (ret != ESP_CODEC_DEV_OK) {
        (void)bsp_extra_codec_dev_stop();
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Board Manager playback ready: %lu Hz/%lu-bit/%dch",
             (unsigned long)rate, (unsigned long)bits_cfg, (int)ch);
    return ESP_OK;
}

esp_err_t bsp_extra_codec_set_voice_fs(uint32_t rate, uint32_t bits_cfg,
                                       uint8_t record_channels,
                                       uint16_t record_tdm_slot_mask,
                                       uint16_t record_mic_gain_mask)
{
    ESP_RETURN_ON_FALSE(play_dev_handle && record_dev_handle, ESP_ERR_INVALID_STATE,
                        TAG, "Codec is not initialized");
    ESP_RETURN_ON_FALSE(record_channels > 0 && record_channels <= 16 &&
                        record_tdm_slot_mask != 0 &&
                        (record_tdm_slot_mask >> record_channels) == 0 &&
                        record_mic_gain_mask != 0 &&
                        (record_mic_gain_mask >> 4) == 0,
                        ESP_ERR_INVALID_ARG, TAG, "Invalid record channel selection");
    ESP_RETURN_ON_ERROR(bsp_extra_codec_dev_stop(), TAG, "Close codec devices failed");

    esp_codec_dev_sample_info_t output_fs = {
        .sample_rate = rate,
        .channel = I2S_SLOT_MODE_STEREO,
        .bits_per_sample = bits_cfg,
    };
    esp_codec_dev_sample_info_t input_fs = {
        .sample_rate = rate,
        .channel = record_channels,
        .channel_mask = record_tdm_slot_mask,
        .bits_per_sample = bits_cfg,
    };

    int ret = esp_codec_dev_open(play_dev_handle, &output_fs);
    if (ret == ESP_CODEC_DEV_OK) {
        ret = esp_codec_dev_set_out_mute(play_dev_handle, false);
    }
    if (ret == ESP_CODEC_DEV_OK) {
        ret = esp_codec_dev_set_out_vol(play_dev_handle, _volume_intensity);
    }
    if (ret != ESP_CODEC_DEV_OK) {
        (void)bsp_extra_codec_dev_stop();
        return ESP_FAIL;
    }

    ret = esp_codec_dev_open(record_dev_handle, &input_fs);
    if (ret == ESP_CODEC_DEV_OK) {
        ret = esp_codec_dev_set_in_channel_gain(
                  record_dev_handle, record_mic_gain_mask,
                  CODEC_DEFAULT_ADC_VOLUME
              );
    }
    if (ret != ESP_CODEC_DEV_OK) {
        (void)bsp_extra_codec_dev_stop();
        return ESP_FAIL;
    }

    ESP_LOGI(TAG,
             "Board Manager voice ready: %lu Hz/%lu-bit, slots=0x%x, mics=0x%x",
             (unsigned long)rate, (unsigned long)bits_cfg,
             (unsigned int)record_tdm_slot_mask, (unsigned int)record_mic_gain_mask);
    return ESP_OK;
}

bool bsp_extra_codec_pa_is_enabled(void)
{
    /* The Board Manager owns the PA GPIO, so its latch is intentionally not
     * read through a second GPIO driver registration. An opened output codec
     * is the useful state exposed to existing applications. */
    return play_dev_handle != NULL;
}

esp_err_t bsp_extra_codec_volume_set(int volume, int *volume_set)
{
    ESP_RETURN_ON_FALSE(play_dev_handle, ESP_ERR_INVALID_STATE, TAG, "Player is not initialized");
    ESP_RETURN_ON_ERROR(esp_codec_dev_set_out_vol(play_dev_handle, volume), TAG, "Set Codec volume failed");
    _volume_intensity = volume;

    if (volume_set) {
        *volume_set = volume;
    }

    ESP_LOGI(TAG, "Setting volume: %d", volume);

    return ESP_OK;
}

int bsp_extra_codec_volume_get(void)
{
    return _volume_intensity;
}

esp_err_t bsp_extra_codec_mute_set(bool enable)
{
    ESP_RETURN_ON_FALSE(play_dev_handle, ESP_ERR_INVALID_STATE, TAG, "Player is not initialized");
    return esp_codec_dev_set_out_mute(play_dev_handle, enable);
}

esp_err_t bsp_extra_codec_dev_stop(void)
{
    esp_err_t ret = ESP_OK;

    /* Close capture before playback. Both codec devices share one duplex I2S
     * data interface; this is the same ordering used by the P4 reference and
     * avoids leaving the TX side pending behind an active RX side. */
    if (record_dev_handle) {
        update_result(&ret, esp_codec_dev_close(record_dev_handle) == ESP_CODEC_DEV_OK ? ESP_OK : ESP_FAIL);
    }
    if (play_dev_handle) {
        update_result(&ret, esp_codec_dev_close(play_dev_handle) == ESP_CODEC_DEV_OK ? ESP_OK : ESP_FAIL);
    }

    if (play_dev_handle) {
        ESP_LOGI(TAG, "Board Manager audio stopped");
    }
    return ret;
}

esp_err_t bsp_extra_codec_dev_resume(void)
{
    return bsp_extra_codec_set_fs(CODEC_DEFAULT_SAMPLE_RATE, CODEC_DEFAULT_BIT_WIDTH, CODEC_DEFAULT_CHANNEL);
}

esp_err_t bsp_extra_codec_init(void)
{
    if (_is_audio_init) {
        return ESP_OK;
    }

    dev_audio_codec_handles_t *dac = NULL;
    dev_audio_codec_handles_t *adc = NULL;
    ESP_RETURN_ON_ERROR(esp_board_manager_get_device_handle(
                            ESP_BOARD_DEVICE_NAME_AUDIO_DAC, (void **)&dac),
                        TAG, "Board Manager DAC unavailable");
    ESP_RETURN_ON_ERROR(esp_board_manager_get_device_handle(
                            ESP_BOARD_DEVICE_NAME_AUDIO_ADC, (void **)&adc),
                        TAG, "Board Manager ADC unavailable");
    play_dev_handle = dac->codec_dev;
    record_dev_handle = adc->codec_dev;
    ESP_RETURN_ON_FALSE(play_dev_handle && record_dev_handle, ESP_ERR_INVALID_STATE,
                        TAG, "Board Manager codec handles unavailable");

    esp_err_t ret = bsp_extra_codec_set_fs(
        CODEC_DEFAULT_SAMPLE_RATE,
        CODEC_DEFAULT_BIT_WIDTH,
        CODEC_DEFAULT_CHANNEL
    );
    if (ret != ESP_OK) {
        return ret;
    }

    _is_audio_init = true;
    return ESP_OK;

}
