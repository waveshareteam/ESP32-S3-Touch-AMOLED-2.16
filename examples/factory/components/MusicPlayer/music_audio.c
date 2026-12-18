/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 * SPDX-License-Identifier: Apache-2.0
 */
#include "music_audio.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "bsp_board_extra.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "decoder/esp_audio_dec.h"
#include "decoder/impl/esp_mp3_dec.h"
#include "decoder/impl/esp_pcm_dec.h"
#include "simple_dec/esp_audio_simple_dec.h"
#include "simple_dec/impl/esp_wav_dec.h"

static const char *TAG = "music_audio";
enum {
    PLAY = BIT0,
    STOP = BIT1,
    PAUSED = BIT2,
    DONE = BIT3,
    FINISHED = BIT4,
    FAILED = BIT5,
    INPUT_BYTES = 4096,
    PCM_BYTES = 8192,
};

// One worker per open stream. DONE is published only after all file and bus
// operations have finished. These events outlive the singleton Music app.
static EventGroupHandle_t events;
static atomic_uint position_ms;
static atomic_uint peak_level;

typedef struct {
    FILE *file;
    esp_audio_simple_dec_handle_t decoder;
    uint8_t *input;
    int16_t *pcm;
    bool owns_codec;
    uint64_t frames;
} stream_t;

static void release_output(stream_t *stream)
{
    if (stream->owns_codec) {
        bsp_extra_codec_dev_stop();
        bsp_extra_audio_session_release(BSP_EXTRA_AUDIO_OWNER_MUSIC);
        stream->owns_codec = false;
    }
    atomic_store(&peak_level, 0);
}

static bool can_play(stream_t *stream)
{
    EventBits_t flags = xEventGroupGetBits(events);
    while (!(flags & (PLAY | STOP))) {
        release_output(stream);
        xEventGroupSetBits(events, PAUSED);
        xEventGroupWaitBits(events, PLAY | STOP, pdFALSE, pdFALSE, portMAX_DELAY);
        // A second pause can arrive before this task has resumed.
        flags = xEventGroupClearBits(events, PAUSED);
    }
    return !(flags & STOP);
}

static esp_err_t output_pcm(stream_t *stream, const esp_audio_simple_dec_info_t *info, size_t bytes)
{
    if (!stream->owns_codec) {
        ESP_RETURN_ON_ERROR(bsp_extra_audio_session_acquire(BSP_EXTRA_AUDIO_OWNER_MUSIC),
                            TAG, "Output busy");
        stream->owns_codec = true;
        ESP_RETURN_ON_ERROR(bsp_extra_codec_set_fs(info->sample_rate, 16, I2S_SLOT_MODE_STEREO),
                            TAG, "Output format unavailable");
    }

    // The board has one speaker. Mix both channels, expanding mono backwards
    // in the second half of the buffer without overwriting unread samples.
    int16_t *pcm = stream->pcm;
    size_t frames = bytes / (info->channel * sizeof(int16_t));
    unsigned peak = 0;
    for (size_t n = frames; n-- > 0;) {
        int sample = info->channel == 1 ? pcm[n] : (pcm[2*n] + pcm[2*n+1]) / 2;
        pcm[2*n] = pcm[2*n+1] = (int16_t)sample;
        if ((unsigned)abs(sample) > peak) {
            peak = abs(sample);
        }
    }
    const size_t size = frames * 2 * sizeof(int16_t);
    size_t written = 0;
    esp_err_t ret = bsp_extra_i2s_write(pcm, size, &written, 1000);
    if (ret != ESP_OK || written != size) {
        return ESP_FAIL;
    }
    stream->frames += frames;
    atomic_store(&position_ms, (uint32_t)(stream->frames * 1000 / info->sample_rate));
    unsigned level = peak * 100 / 32768;
    if (level > atomic_load(&peak_level)) {
        atomic_store(&peak_level, level);
    }
    return ESP_OK;
}

static esp_err_t decode(stream_t *stream)
{
    esp_audio_simple_dec_info_t info = {};
    unsigned empty_steps = 0;
    while (can_play(stream)) {
        size_t len = fread(stream->input, 1, INPUT_BYTES, stream->file);
        if (!len) {
            return ferror(stream->file) || !stream->frames ? ESP_FAIL : ESP_OK;
        }
        esp_audio_simple_dec_raw_t raw = {
            .buffer = stream->input,
            .len = len,
            .eos = feof(stream->file),
        };
        while (raw.len) {
            if (!can_play(stream)) {
                return ESP_OK;
            }
            esp_audio_simple_dec_out_t out = {.buffer = (uint8_t *)stream->pcm, .len = PCM_BYTES};
            raw.consumed = 0;
            esp_audio_err_t result = esp_audio_simple_dec_process(stream->decoder, &raw, &out);
            // Never spin on a corrupt frame. Also bound scans through junk
            // that consumes input without producing a single PCM sample.
            if (result != ESP_AUDIO_ERR_OK || raw.consumed > raw.len ||
                    (!raw.consumed && !out.decoded_size)) {
                ESP_LOGW(TAG, "Decode stopped, status=%d", result);
                return ESP_FAIL;
            }
            raw.buffer += raw.consumed;
            raw.len -= raw.consumed;
            if (!out.decoded_size) {
                if (++empty_steps > 64) {
                    return ESP_ERR_INVALID_RESPONSE;
                }
                continue;
            }
            empty_steps = 0;
            if (!info.sample_rate) {
                if (esp_audio_simple_dec_get_info(stream->decoder, &info) != ESP_AUDIO_ERR_OK ||
                        !info.sample_rate || info.bits_per_sample != 16 ||
                        (info.channel != 1 && info.channel != 2)) {
                    return ESP_ERR_NOT_SUPPORTED;
                }
                ESP_LOGI(TAG, "Decoded %lu Hz, %u channel(s)", (unsigned long)info.sample_rate, info.channel);
            }
            if (output_pcm(stream, &info, out.decoded_size) != ESP_OK) {
                return ESP_FAIL;
            }
        }
    }
    return ESP_OK;
}

static void close_stream(stream_t *stream)
{
    release_output(stream);
    if (stream->decoder) {
        esp_audio_simple_dec_close(stream->decoder);
    }
    if (stream->file) {
        fclose(stream->file);
    }
    free(stream->input);
    free(stream->pcm);
    free(stream);
}

static void player_task(void *arg)
{
    stream_t *stream = arg;
    esp_err_t result = decode(stream);
    ESP_LOGI(TAG, "Played %llu frames, %lu ms (%s)", (unsigned long long)stream->frames,
             (unsigned long)atomic_load(&position_ms), esp_err_to_name(result));
    close_stream(stream);
    EventBits_t end = (xEventGroupGetBits(events) & STOP) ? 0 : (result == ESP_OK ? FINISHED : FAILED);
    xEventGroupSetBits(events, DONE | end);
    vTaskDelete(NULL);
}

esp_err_t music_audio_init(void)
{
    if (events) {
        return ESP_OK;
    }
    if (esp_audio_dec_check_audio_type(ESP_AUDIO_TYPE_MP3) != ESP_AUDIO_ERR_OK) {
        esp_mp3_dec_register();
    }
    if (esp_audio_dec_check_audio_type(ESP_AUDIO_TYPE_PCM) != ESP_AUDIO_ERR_OK) {
        esp_pcm_dec_register();
    }
    esp_wav_dec_register();
    events = xEventGroupCreate();
    ESP_RETURN_ON_FALSE(events, ESP_ERR_NO_MEM, TAG, "Cannot create player events");
    xEventGroupSetBits(events, DONE);
    return ESP_OK;
}

esp_err_t music_audio_play_file(const char *path, uint32_t start_offset)
{
    if (!path || !events) {
        return ESP_ERR_INVALID_STATE;
    }
    ESP_RETURN_ON_ERROR(music_audio_stop(), TAG, "Previous track is still closing");
    const char *ext = strrchr(path, '.');
    const bool wav = ext && !strcasecmp(ext, ".wav");
    esp_audio_simple_dec_cfg_t config = {
        .dec_type = wav ? ESP_AUDIO_SIMPLE_DEC_TYPE_WAV : ESP_AUDIO_SIMPLE_DEC_TYPE_MP3,
    };
    stream_t *stream = calloc(1, sizeof(*stream));
    if (!stream) {
        return ESP_ERR_NO_MEM;
    }
    stream->file = fopen(path, "rb");
    // Skip the ID3 tag, including embedded artwork, before looking for frames.
    if (!stream->file || (start_offset && fseek(stream->file, start_offset, SEEK_SET))) {
        close_stream(stream);
        return ESP_ERR_NOT_FOUND;
    }
    stream->input = heap_caps_malloc(INPUT_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    stream->pcm = heap_caps_malloc(PCM_BYTES * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!stream->input || !stream->pcm ||
            esp_audio_simple_dec_open(&config, &stream->decoder) != ESP_AUDIO_ERR_OK) {
        close_stream(stream);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Play %s %s at byte %lu", !strncmp(path, "/sdcard/", 8) ? "SD" : "internal",
             wav ? "WAV" : "MP3", (unsigned long)start_offset);
    atomic_store(&position_ms, 0);
    xEventGroupClearBits(events, STOP | PAUSED | DONE | FINISHED | FAILED);
    xEventGroupSetBits(events, PLAY);
    if (xTaskCreatePinnedToCore(player_task, "music_decode", 12 * 1024, stream, 5, NULL, 0) != pdPASS) {
        close_stream(stream);
        xEventGroupSetBits(events, DONE);
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t music_audio_pause(void)
{
    if (!events) {
        return ESP_OK;
    }
    xEventGroupClearBits(events, PLAY);
    EventBits_t flags = xEventGroupWaitBits(events, DONE | PAUSED, pdFALSE, pdFALSE, pdMS_TO_TICKS(1200));
    return flags & (DONE | PAUSED) ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t music_audio_resume(void)
{
    if (!events || (xEventGroupGetBits(events) & (STOP | DONE))) {
        return ESP_ERR_INVALID_STATE;
    }
    xEventGroupSetBits(events, PLAY);
    return ESP_OK;
}

esp_err_t music_audio_stop(void)
{
    if (!events) {
        return ESP_OK;
    }
    xEventGroupSetBits(events, STOP);
    EventBits_t flags = xEventGroupWaitBits(events, DONE, pdFALSE, pdTRUE, pdMS_TO_TICKS(1600));
    if (!(flags & DONE)) {
        return ESP_ERR_TIMEOUT;
    }
    xEventGroupClearBits(events, PLAY | FINISHED | FAILED);
    return ESP_OK;
}

bool music_audio_is_playing(void)
{
    if (!events) {
        return false;
    }
    return (xEventGroupGetBits(events) & (PLAY | STOP | DONE)) == PLAY;
}

uint32_t music_audio_position_ms(void)
{
    return atomic_load(&position_ms);
}

uint8_t music_audio_level(void)
{
    return atomic_exchange(&peak_level, 0);
}

bool music_audio_take_finished(void)
{
    return events && (xEventGroupClearBits(events, FINISHED) & FINISHED);
}

bool music_audio_take_error(void)
{
    return events && (xEventGroupClearBits(events, FAILED) & FAILED);
}
