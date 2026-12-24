/*
 * SPDX-FileCopyrightText: 2015-2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <sys/cdefs.h>
#include <stdbool.h>
#include "esp_codec_dev.h"
#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CODEC_DEFAULT_SAMPLE_RATE           (16000)
#define CODEC_VOICE_SAMPLE_RATE             (24000)
#define CODEC_DEFAULT_BIT_WIDTH             (16)
#define CODEC_DEFAULT_ADC_VOLUME            (24.0)
#define CODEC_DEFAULT_CHANNEL               (2)
#define CODEC_VOICE_INPUT_CHANNELS          (4)
#define CODEC_DEFAULT_VOLUME                (80)

/* ES7210 serializes MIC1, MIC3(reference), MIC2, MIC4 in that order. TDM slot
 * masks and physical microphone masks are deliberately separate namespaces. */
#define ES7210_TDM_SLOT_MIC1_MASK            (1U << 0)
#define ES7210_TDM_SLOT_MIC3_ECHO_MASK       (1U << 1)
#define ES7210_TDM_SLOT_MIC2_MASK            (1U << 2)
#define ES7210_TDM_SLOT_MIC4_MASK            (1U << 3)
#define ES7210_TDM_ALL_SLOTS_MASK            \
    (ES7210_TDM_SLOT_MIC1_MASK |             \
     ES7210_TDM_SLOT_MIC3_ECHO_MASK |        \
     ES7210_TDM_SLOT_MIC2_MASK |             \
     ES7210_TDM_SLOT_MIC4_MASK)
#define ES7210_PHYSICAL_MIC1_MASK            (1U << 0)
#define ES7210_PHYSICAL_MIC2_MASK            (1U << 1)
#define ES7210_PHYSICAL_MIC3_MASK            (1U << 2)
#define ES7210_PHYSICAL_FRONT_MIC_MASK       \
    (ES7210_PHYSICAL_MIC1_MASK | ES7210_PHYSICAL_MIC2_MASK)
#define ES7210_PHYSICAL_CONNECTED_MIC_MASK   \
    (ES7210_PHYSICAL_FRONT_MIC_MASK | ES7210_PHYSICAL_MIC3_MASK)

/**
 * @brief Exclusive users of the board's shared ES8311/ES7210 audio bus.
 *
 * The owner token protects the complete codec session, not an individual
 * playback or capture call. Acquire is deliberately non-recursive: every
 * successful acquire must have exactly one matching release.
 */
typedef enum {
    AUDIO_OWNER_NONE = 0,
    AUDIO_OWNER_MUSIC,
    AUDIO_OWNER_VIDEO,
    AUDIO_OWNER_SPEC_ANALYZER,
    AUDIO_OWNER_XIAOZHI,
    AUDIO_OWNER_MAX,
} audio_owner_t;

/**
 * @brief Wait up to 500 ms for the previous audio worker to finish closing.
 *
 * @return ESP_OK on success, ESP_ERR_INVALID_ARG for NONE/out-of-range owners,
 *         or ESP_ERR_INVALID_STATE when a session is already owned.
 */
esp_err_t audio_session_acquire(audio_owner_t owner);

/**
 * @brief Release a previously acquired board audio session.
 *
 * Only the current owner may release the session.
 *
 * @return ESP_OK on success, ESP_ERR_INVALID_ARG for NONE/out-of-range owners,
 *         or ESP_ERR_INVALID_STATE when owner does not own the session.
 */
esp_err_t audio_session_release(audio_owner_t owner);

/**
 * @brief Return the current audio owner using a cross-core-safe snapshot.
 */
audio_owner_t audio_session_get_owner(void);

/**
 * @brief Return a stable diagnostic name for an owner value.
 *
 * Invalid values return "Invalid".
 */
const char *audio_owner_name(audio_owner_t owner);

/**************************************************************************************************
 * BSP Extra interface
 * Mainly provided some I2S Codec interfaces.
 **************************************************************************************************/
/**
 * @brief Player set mute.
 *
 * @param enable: true or false
 *
 * @return
 *    - ESP_OK: Success
 *    - Others: Fail
 */
esp_err_t session_codec_mute_set(bool enable);

/**
 * @brief Player set volume.
 *
 * @param volume: volume set
 * @param volume_set: volume set response
 *
 * @return
 *    - ESP_OK: Success
 *    - Others: Fail
 */
esp_err_t session_codec_volume_set(int volume, int *volume_set);

/**
 * @brief Player get volume.
 *
 * @return
 *   - volume: volume get
 */
int session_codec_volume_get(void);

/**
 * @brief Stop I2S function.
 *
 * @return
 *    - ESP_OK: Success
 *    - Others: Fail
 */
esp_err_t session_codec_dev_stop(void);

/**
 * @brief Resume I2S function.
 *
 * @return
 *    - ESP_OK: Success
 *    - Others: Fail
 */
esp_err_t session_codec_dev_resume(void);

/**
 * @brief Set I2S format to codec.
 *
 * @param rate: Sample rate of sample
 * @param bits_cfg: Bit lengths of one channel data
 * @param ch: Channels of sample
 *
 * @return
 *    - ESP_OK: Success
 *    - Others: Fail
 */
esp_err_t session_codec_set_fs(uint32_t rate, uint32_t bits_cfg, i2s_slot_mode_t ch);

/**
 * @brief Configure ES8311 STD playback and ES7210 four-slot TDM capture.
 *
 * record_channels is the physical TDM slot count. record_tdm_slot_mask selects
 * serialized slots returned by reads, while record_mic_gain_mask selects
 * physical ES7210 inputs for gain control. The two masks are not interchangeable.
 */
esp_err_t session_codec_set_voice_fs(uint32_t rate, uint32_t bits_cfg,
                                       uint8_t record_channels,
                                       uint16_t record_tdm_slot_mask,
                                       uint16_t record_mic_gain_mask);

/**
 * @brief Return whether the active-high ES8311 PA GPIO is currently asserted.
 */
bool session_codec_pa_is_enabled(void);

/**
 * @brief Read data from recoder.
 *
 * @param audio_buffer: The pointer of receiving data buffer
 * @param len: Max data buffer length
 * @param bytes_read: Byte number that actually be read, can be NULL if not needed
 * @param timeout_ms: Retained for API compatibility and ignored. The current
 *                    esp_codec_dev data path uses its own fixed
 *                    1000 ms I2S read wait.
 *
 * @return
 *    - ESP_OK: Success
 *    - Others: Fail
 */
esp_err_t session_i2s_read(void *audio_buffer, size_t len, size_t *bytes_read, uint32_t timeout_ms);

/**
 * @brief Write data to player.
 *
 * @param audio_buffer: The pointer of sent data buffer
 * @param len: Max data buffer length
 * @param bytes_written: Byte number that actually be sent, can be NULL if not needed
 * @param timeout_ms: Retained for API compatibility and ignored. The current
 *                    esp_codec_dev data path uses its own fixed
 *                    1000 ms I2S write wait.
 *
 * @return
 *    - ESP_OK: Success
 *    - Others: Fail
 */
esp_err_t session_i2s_write(void *audio_buffer, size_t len, size_t *bytes_written, uint32_t timeout_ms);


/**
 * @brief Initialize codec play and record handle.
 *
 * @return
 *      - ESP_OK: Success
 *      - Others: Fail
 */
esp_err_t session_codec_init(void);

#ifdef __cplusplus
}
#endif
