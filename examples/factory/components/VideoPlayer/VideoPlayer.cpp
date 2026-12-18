/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "VideoPlayer.hpp"

#include <algorithm>
#include <dirent.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "audio_track.h"
#include "media_reader.h"
#include "bsp/display.h"
#include "bsp_board_extra.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/idf_additions.h"

#ifdef ESP_UTILS_LOG_TAG
#undef ESP_UTILS_LOG_TAG
#endif
#define ESP_UTILS_LOG_TAG "BS:VideoPlayer"
#include "esp_lib_utils.h"

LV_IMG_DECLARE(img_app_vedioplayer);

namespace {

constexpr uint32_t VIDEO_POOL_BYTES = 512 * 1024;
constexpr uint32_t AUDIO_POOL_BYTES = 192 * 1024;
constexpr TickType_t WORKER_JOIN_TIMEOUT = pdMS_TO_TICKS(3000);
constexpr int64_t MIN_FRAME_INTERVAL_US = 40000;
constexpr uint32_t CHROME_VISIBLE_MS = 3500;

bool is_supported_pcm_rate(uint32_t rate)
{
    switch (rate) {
    case 8000:
    case 12000:
    case 16000:
    case 24000:
    case 32000:
    case 44100:
    case 48000:
        return true;
    default:
        return false;
    }
}

int compare_video_paths(const void *lhs, const void *rhs)
{
    const auto *left = static_cast<char *const *>(lhs);
    const auto *right = static_cast<char *const *>(rhs);
    return strcasecmp(*left, *right);
}

} // namespace

namespace esp_brookesia::apps {

VideoPlayer *VideoPlayer::_instance = nullptr;

VideoPlayer *VideoPlayer::requestInstance(bool use_status_bar, bool use_navigation_bar)
{
    if (!_instance) {
        _instance = new VideoPlayer(use_status_bar, use_navigation_bar);
    }
    return _instance;
}

VideoPlayer::VideoPlayer(bool use_status_bar, bool use_navigation_bar)
    : App("Video", &img_app_vedioplayer, true, use_status_bar, use_navigation_bar)
{
}

VideoPlayer::~VideoPlayer()
{
    _ui_accept_frames.store(false);
    // LVGL may redraw the canvas until the screen is actually cleared by the
    // core.  Point it at permanent storage before freeing the PSRAM frames.
    detachCanvas();
    if (stopWorker(portMAX_DELAY)) {
        releaseFrameBuffers();
        freeVideos();
    }
    destroyUi();
    _instance = nullptr;
}

uint32_t VideoPlayer::getPresentedFrameCount() const
{
    return _presented_frame_count.load(std::memory_order_relaxed);
}

bool VideoPlayer::init()
{
    if (!_worker_stopped.load() || _worker_task.load() || !_cleanup_complete.load()) {
        return false;
    }
    _state.store(State::Idle);
    _last_error.store(ESP_OK);
    _command.store(Command::None);
    return true;
}

bool VideoPlayer::run()
{
    // Keep one counter for the complete app session. In particular, do not
    // reset it when the worker advances automatically to the next clip.
    _presented_frame_count.store(0, std::memory_order_relaxed);
    _ui_accept_frames.store(false);
    detachCanvas();
    destroyUi();
    if (_worker_stopped.load() && _cleanup_complete.load()) {
        // A naturally completed/failed playback keeps its last frame alive until
        // the UI is detached.  A fresh run no longer references that frame.
        releaseFrameBuffers();
        _resume_path.clear();
        _user_paused.store(false);
    }
    _screen = lv_screen_active();
    lv_obj_set_style_bg_color(_screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(_screen, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_event_cb_with_user_data(_screen, chromeEvent, this);
    lv_obj_add_event_cb(_screen, chromeEvent, LV_EVENT_CLICKED, this);

    // Draw the movie beneath the controls. Scale uniformly to fit the square.
    _canvas = lv_canvas_create(_screen);
    lv_canvas_set_buffer(_canvas, &_placeholder_pixel, 1, 1, LV_COLOR_FORMAT_RGB565);
    lv_image_set_antialias(_canvas, false);
    lv_obj_set_size(_canvas, 1, 1);
    lv_obj_align(_canvas, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(_canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(_canvas, chromeEvent, LV_EVENT_CLICKED, this);

    _hero_icon = lv_image_create(_screen);
    lv_image_set_src(_hero_icon, &img_app_vedioplayer);
    lv_obj_align(_hero_icon, LV_ALIGN_CENTER, 0, -42);

    _status_label = lv_label_create(_screen);
    lv_label_set_text(_status_label, "Mounting SD card...");
    lv_obj_set_width(_status_label, 420);
    lv_obj_set_style_text_align(_status_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_font(_status_label, &lv_font_montserrat_18, LV_PART_MAIN);
    lv_obj_set_style_text_color(_status_label, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_color(_status_label, lv_color_hex(0x111118), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_status_label, LV_OPA_80, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(_status_label, 16, LV_PART_MAIN);
    lv_obj_set_style_pad_ver(_status_label, 9, LV_PART_MAIN);
    lv_obj_set_style_radius(_status_label, 18, LV_PART_MAIN);
    lv_obj_align(_status_label, LV_ALIGN_CENTER, 0, 48);

    _header = lv_obj_create(_screen);
    lv_obj_remove_style_all(_header);
    lv_obj_set_size(_header, 440, 52);
    lv_obj_remove_flag(_header, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(_header, lv_color_hex(0x101016), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_header, LV_OPA_70, LV_PART_MAIN);
    lv_obj_set_style_border_width(_header, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(_header, lv_color_hex(0x393444), LV_PART_MAIN);
    lv_obj_set_style_border_opa(_header, LV_OPA_60, LV_PART_MAIN);
    lv_obj_set_style_radius(_header, 16, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(_header, 18, LV_PART_MAIN);
    lv_obj_set_flex_flow(_header, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(
        _header,
        LV_FLEX_ALIGN_SPACE_BETWEEN,
        LV_FLEX_ALIGN_CENTER,
        LV_FLEX_ALIGN_CENTER
    );
    lv_obj_align(_header, LV_ALIGN_TOP_MID, 0, 16);

    lv_obj_t *speaker = lv_label_create(_header);
    lv_label_set_text(speaker, LV_SYMBOL_VOLUME_MAX);
    lv_obj_set_style_text_font(speaker, &lv_font_montserrat_18, LV_PART_MAIN);
    lv_obj_set_style_text_color(speaker, lv_color_hex(0xC695FF), LV_PART_MAIN);

    _volume_slider = lv_slider_create(_header);
    lv_slider_set_range(_volume_slider, 0, 95);
    lv_obj_set_size(_volume_slider, 112, 8);
    lv_obj_set_ext_click_area(_volume_slider, 18);
    lv_obj_set_style_bg_color(_volume_slider, lv_color_hex(0x3E3B48), LV_PART_MAIN);
    lv_obj_set_style_bg_color(_volume_slider, lv_color_hex(0xC695FF), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(_volume_slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_pad_all(_volume_slider, 8, LV_PART_KNOB);
    lv_obj_add_event_cb(_volume_slider, [](lv_event_t *event) {
        auto *self = static_cast<VideoPlayer *>(lv_event_get_user_data(event));
        self->showChrome();
        self->_volume_request.store(lv_slider_get_value(self->_volume_slider));
    }, LV_EVENT_VALUE_CHANGED, this);

    _time_label = lv_label_create(_header);
    lv_label_set_text(_time_label, "");
    lv_obj_set_style_text_font(_time_label, &lv_font_montserrat_18, LV_PART_MAIN);
    lv_obj_set_style_text_color(_time_label, lv_color_white(), LV_PART_MAIN);

    _counter_label = lv_label_create(_header);
    lv_label_set_text(_counter_label, "0 / 0");
    lv_obj_set_style_text_font(_counter_label, &lv_font_montserrat_18, LV_PART_MAIN);
    lv_obj_set_style_text_color(_counter_label, lv_color_white(), LV_PART_MAIN);

    _controls = lv_obj_create(_screen);
    lv_obj_remove_style_all(_controls);
    lv_obj_set_size(_controls, 440, 80);
    lv_obj_remove_flag(_controls, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(_controls, lv_color_hex(0x101016), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_controls, LV_OPA_70, LV_PART_MAIN);
    lv_obj_set_style_border_width(_controls, 1, LV_PART_MAIN);
    lv_obj_set_style_border_color(_controls, lv_color_hex(0x393444), LV_PART_MAIN);
    lv_obj_set_style_border_opa(_controls, LV_OPA_60, LV_PART_MAIN);
    lv_obj_set_style_radius(_controls, 20, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(_controls, 12, LV_PART_MAIN);
    lv_obj_set_flex_flow(_controls, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(
        _controls,
        LV_FLEX_ALIGN_SPACE_EVENLY,
        LV_FLEX_ALIGN_CENTER,
        LV_FLEX_ALIGN_CENTER
    );
    lv_obj_align(_controls, LV_ALIGN_BOTTOM_MID, 0, -24);

    auto add_control = [this](const char *text, Command command, bool primary) -> lv_obj_t * {
        lv_obj_t *button = lv_button_create(_controls);
        lv_obj_set_size(button, primary ? 112 : 100, 64);
        lv_obj_set_style_radius(button, 16, LV_PART_MAIN);
        lv_obj_set_style_bg_color(
            button,
            primary ? lv_color_hex(0x8E42FF) : lv_color_hex(0x2B2932),
            LV_PART_MAIN
        );
        lv_obj_set_style_bg_opa(button, primary ? LV_OPA_COVER : LV_OPA_80, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(button, primary ? 18 : 0, LV_PART_MAIN);
        lv_obj_set_style_shadow_color(button, lv_color_hex(0x8E42FF), LV_PART_MAIN);
        lv_obj_set_style_shadow_opa(button, primary ? LV_OPA_30 : LV_OPA_TRANSP, LV_PART_MAIN);
        const lv_style_selector_t disabled_selector =
            static_cast<lv_style_selector_t>(LV_PART_MAIN) |
            static_cast<lv_style_selector_t>(LV_STATE_DISABLED);
        lv_obj_set_style_opa(button, LV_OPA_30, disabled_selector);
        lv_obj_set_user_data(button, reinterpret_cast<void *>(static_cast<uintptr_t>(command)));
        lv_obj_add_event_cb(button, controlEvent, LV_EVENT_CLICKED, this);
        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, text);
        lv_obj_set_style_text_font(label, primary ? &lv_font_montserrat_24 : &lv_font_montserrat_20, LV_PART_MAIN);
        lv_obj_set_style_text_color(label, lv_color_white(), LV_PART_MAIN);
        lv_obj_center(label);
        if (primary) {
            _play_button_label = label;
        }
        return button;
    };
    _previous_button = add_control(LV_SYMBOL_PREV, Command::Previous, false);
    _play_button = add_control(LV_SYMBOL_PAUSE, Command::Pause, true);
    _next_button = add_control(LV_SYMBOL_NEXT, Command::Next, false);

    _ui_timer = lv_timer_create(uiTimer, 33, this);
    _last_ui_state = State::Idle;
    _chrome_visible = true;
    _chrome_hide_at_ms = 0;
    updateControlState(State::Mounting, 0);
    return _ui_timer && startWorker();
}

bool VideoPlayer::back()
{
    return notifyCoreClosed();
}

bool VideoPlayer::close()
{
    _ui_accept_frames.store(false);
    detachCanvas();
    const bool stopped = stopWorker(WORKER_JOIN_TIMEOUT);
    if (stopped) {
        releaseFrameBuffers();
    }
    destroyUi();
    return stopped;
}

bool VideoPlayer::deinit()
{
    return close();
}

bool VideoPlayer::pause()
{
    _ui_accept_frames.store(false);
    detachCanvas();
    if (_ui_timer) {
        lv_timer_pause(_ui_timer);
    }
    const bool stopped = stopWorker(WORKER_JOIN_TIMEOUT);
    if (stopped) {
        releaseFrameBuffers();
    }
    return stopped;
}

bool VideoPlayer::resume()
{
    if (_ui_timer) {
        lv_timer_resume(_ui_timer);
    }
    return startWorker();
}

void VideoPlayer::detachCanvas()
{
    if (_canvas) {
        lv_image_set_scale(_canvas, 256);
        lv_canvas_set_buffer(_canvas, &_placeholder_pixel, 1, 1, LV_COLOR_FORMAT_RGB565);
        lv_obj_set_size(_canvas, 1, 1);
        lv_obj_invalidate(_canvas);
    }
    _display_buffer_index = -1;
    _pending_buffer_index = -1;
}

void VideoPlayer::destroyUi()
{
    if (_ui_timer) {
        lv_timer_del(_ui_timer);
        _ui_timer = nullptr;
    }
    if (_screen) {
        lv_obj_remove_event_cb_with_user_data(_screen, chromeEvent, this);
    }
    if (_canvas) {
        lv_obj_remove_event_cb_with_user_data(_canvas, chromeEvent, this);
    }
    _screen = nullptr;
    _canvas = nullptr;
    _header = nullptr;
    _controls = nullptr;
    _hero_icon = nullptr;
    _status_label = nullptr;
    _volume_slider = nullptr;
    _time_label = nullptr;
    _counter_label = nullptr;
    _previous_button = nullptr;
    _play_button = nullptr;
    _next_button = nullptr;
    _play_button_label = nullptr;
    _chrome_visible = true;
    _chrome_hide_at_ms = 0;
}

void VideoPlayer::setChromeVisible(bool visible)
{
    auto set_visible = [visible](lv_obj_t *object) {
        if (!object) {
            return;
        }
        if (visible) {
            lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
        }
    };
    set_visible(_header);
    set_visible(_controls);
    _chrome_visible = visible;
}

void VideoPlayer::showChrome()
{
    setChromeVisible(true);
    _chrome_hide_at_ms = lv_tick_get() + CHROME_VISIBLE_MS;
}

void VideoPlayer::updateControlState(State state, int file_count)
{
    const bool enabled = file_count > 0 &&
        (state == State::Playing || state == State::Paused);
    const int volume = _volume.load();
    if (enabled && volume >= 0) {
        lv_obj_remove_state(_volume_slider, LV_STATE_DISABLED);
        if (!lv_slider_is_dragged(_volume_slider) && _volume_request.load() < 0 &&
                lv_slider_get_value(_volume_slider) != volume) {
            lv_slider_set_value(_volume_slider, volume, LV_ANIM_OFF);
        }
    } else {
        lv_obj_add_state(_volume_slider, LV_STATE_DISABLED);
    }
    lv_obj_t *buttons[] = {_previous_button, _play_button, _next_button};
    for (lv_obj_t *button : buttons) {
        if (!button) {
            continue;
        }
        if (enabled) {
            lv_obj_remove_state(button, LV_STATE_DISABLED);
        } else {
            lv_obj_add_state(button, LV_STATE_DISABLED);
        }
    }
}

bool VideoPlayer::startWorker()
{
    if (_worker_task.load() || !_worker_stopped.load()) {
        return false;
    }

    if (!_cleanup_complete.load() && !cleanupPlaybackResources()) {
        _state.store(State::Error);
        return false;
    }

    _stop_requested.store(false);
    _command.store(Command::None);
    _file_count.store(0);
    _current_index.store(0);
    _position_ms.store(0);
    _duration_ms.store(0);
    _volume.store(-1);
    _volume_request.store(-1);
    _last_error.store(ESP_OK);
    _cleanup_complete.store(false);
    _state.store(State::Mounting);
    _worker_stopped.store(false);

    TaskHandle_t task = nullptr;
    BaseType_t result = xTaskCreatePinnedToCoreWithCaps(
        workerTask,
        "sd_video",
        16 * 1024,
        this,
        4,
        &task,
        PRO_CPU_NUM,
        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT
    );
    if (result != pdPASS) {
        _worker_stopped.store(true);
        _cleanup_complete.store(true);
        _state.store(State::Error);
        _last_error.store(ESP_ERR_NO_MEM);
        return false;
    }
    _worker_task.store(task);
    // Publish the task handle before allowing the worker to run to completion
    // on the other core; otherwise a fast mount failure can leave a stale
    // handle after the worker has already cleared it.
    _ui_accept_frames.store(true);
    xTaskNotifyGive(task);
    return true;
}

bool VideoPlayer::stopWorker(TickType_t timeout)
{
    _stop_requested.store(true);
    _state.store(State::Stopping);
    TaskHandle_t task = _worker_task.load();
    if (task == xTaskGetCurrentTaskHandle()) {
        return false;
    }
    const TickType_t started = xTaskGetTickCount();
    while (!_worker_stopped.load()) {
        if (timeout != portMAX_DELAY && xTaskGetTickCount() - started >= timeout) {
            ESP_UTILS_LOGE("Timed out waiting for video worker");
            return false;
        }
        vTaskDelay(1);
    }
    if (!_cleanup_complete.load()) {
        return cleanupPlaybackResources();
    }
    return true;
}

esp_err_t VideoPlayer::scanVideos()
{
    freeVideos();
    const char *directories[] = {
        STORAGE_SERVICE_MOUNT_POINT "/videos",
        STORAGE_SERVICE_MOUNT_POINT "/Videos",
        STORAGE_SERVICE_MOUNT_POINT "/video",
        STORAGE_SERVICE_MOUNT_POINT "/Video",
        STORAGE_SERVICE_MOUNT_POINT "/avi",
        STORAGE_SERVICE_MOUNT_POINT "/AVI",
        STORAGE_SERVICE_MOUNT_POINT "/movies",
        STORAGE_SERVICE_MOUNT_POINT "/Movies",
        STORAGE_SERVICE_MOUNT_POINT,
    };

    for (const char *directory_path : directories) {
        DIR *directory = opendir(directory_path);
        if (!directory) {
            continue;
        }
        dirent *entry = nullptr;
        while (!_stop_requested.load() && (entry = readdir(directory)) != nullptr) {
            if (!media_reader_is_video_file(entry->d_name)) {
                continue;
            }
            char **grown = static_cast<char **>(
                realloc(_files, sizeof(char *) * static_cast<size_t>(_file_count.load() + 1))
            );
            if (!grown) {
                closedir(directory);
                freeVideos();
                return ESP_ERR_NO_MEM;
            }
            _files = grown;
            const size_t length = strlen(directory_path) + strlen(entry->d_name) + 2;
            char *path = static_cast<char *>(malloc(length));
            if (!path) {
                closedir(directory);
                freeVideos();
                return ESP_ERR_NO_MEM;
            }
            snprintf(path, length, "%s/%s", directory_path, entry->d_name);
            struct stat file_info = {};
            if (stat(path, &file_info) != 0 || !S_ISREG(file_info.st_mode)) {
                free(path);
                continue;
            }
            const int index = _file_count.load();
            _files[index] = path;
            _file_count.store(index + 1);
        }
        closedir(directory);
        if (_file_count.load() > 0) {
            break;
        }
    }
    if (_file_count.load() > 1) {
        qsort(
            _files,
            static_cast<size_t>(_file_count.load()),
            sizeof(_files[0]),
            compare_video_paths
        );
    }
    return _file_count.load() > 0 ? ESP_OK : ESP_ERR_NOT_FOUND;
}

void VideoPlayer::freeVideos()
{
    const int count = _file_count.exchange(0);
    if (_files) {
        for (int i = 0; i < count; ++i) {
            free(_files[i]);
        }
        free(_files);
        _files = nullptr;
    }
}

esp_err_t VideoPlayer::initJpeg()
{
    if (_jpeg) {
        return ESP_OK;
    }
    jpeg_dec_config_t config = DEFAULT_JPEG_DEC_CONFIG();
    config.output_type = JPEG_PIXEL_FORMAT_RGB565_LE;
    return jpeg_dec_open(&config, &_jpeg) == JPEG_ERR_OK ? ESP_OK : ESP_FAIL;
}

void VideoPlayer::deinitJpeg()
{
    if (_jpeg) {
        jpeg_dec_close(_jpeg);
        _jpeg = nullptr;
    }
}

bool VideoPlayer::cleanupPlaybackResources()
{
    deinitJpeg();
    freeVideos();
    storage_service_release(&_storage_lease);
    const esp_err_t result = releaseAudio();
    _cleanup_complete.store(result == ESP_OK);
    if (result != ESP_OK) {
        _last_error.store(result);
        ESP_UTILS_LOGE("Audio shutdown failed: %s", esp_err_to_name(result));
    }
    return result == ESP_OK;
}

esp_err_t VideoPlayer::configureAudio(uint32_t rate, uint8_t channels)
{
    if (!_audio_session_acquired) {
        ESP_RETURN_ON_ERROR(bsp_extra_audio_session_acquire(BSP_EXTRA_AUDIO_OWNER_VIDEO),
                            ESP_UTILS_LOG_TAG, "Acquire playback codec");
        _audio_session_acquired = true;
        if (_stop_requested.load()) {
            return ESP_ERR_INVALID_STATE;
        }
        ESP_RETURN_ON_ERROR(bsp_extra_codec_init(), ESP_UTILS_LOG_TAG, "Initialize playback codec");
        _audio_claimed = true;
    }
    ESP_RETURN_ON_ERROR(bsp_extra_codec_set_fs(rate, 16, channels == 1 ? I2S_SLOT_MODE_MONO :
                                               I2S_SLOT_MODE_STEREO), ESP_UTILS_LOG_TAG, "Set playback format");
    _volume.store(bsp_extra_codec_volume_get());
    return ESP_OK;
}

esp_err_t VideoPlayer::releaseAudio()
{
    _volume.store(-1);
    _volume_request.store(-1);
    if (_audio_claimed) {
        ESP_RETURN_ON_ERROR(bsp_extra_codec_dev_stop(), ESP_UTILS_LOG_TAG, "Close playback codec");
        _audio_claimed = false;
    }
    if (_audio_session_acquired) {
        ESP_RETURN_ON_ERROR(bsp_extra_audio_session_release(BSP_EXTRA_AUDIO_OWNER_VIDEO),
                            ESP_UTILS_LOG_TAG, "Release playback codec");
        _audio_session_acquired = false;
    }
    return ESP_OK;
}

// The worker only ever writes the buffer that LVGL is not displaying. The
// pending slot also publishes its dimensions, so consecutive clips may differ.
esp_err_t VideoPlayer::decodeVideo(uint8_t *data, uint32_t size)
{
    if (!_ui_accept_frames.load() || _pending_buffer_index.load() >= 0) {
        return ESP_ERR_INVALID_STATE;
    }
    jpeg_dec_io_t io = {
        .inbuf = data,
        .inbuf_len = static_cast<int>(size),
    };
    jpeg_dec_header_info_t info = {};
    if (jpeg_dec_parse_header(_jpeg, &io, &info) != JPEG_ERR_OK) {
        return ESP_FAIL;
    }
    int bytes = 0;
    if (jpeg_dec_get_outbuf_len(_jpeg, &bytes) != JPEG_ERR_OK ||
            bytes <= 0 || !info.width || !info.height ||
            info.width > BSP_LCD_H_RES || info.height > BSP_LCD_V_RES ||
            static_cast<size_t>(bytes) > BSP_LCD_H_RES * BSP_LCD_V_RES * sizeof(uint16_t) ||
            static_cast<size_t>(bytes) < info.width * info.height * sizeof(uint16_t)) {
        return ESP_ERR_INVALID_SIZE;
    }

    const int previous = _display_buffer_index.load();
    const int index = previous == 0 ? 1 : 0;
    auto &buffer = _frames[index];
    if (buffer.capacity < static_cast<size_t>(bytes)) {
        heap_caps_free(buffer.pixels);
        buffer = {};
        buffer.pixels = static_cast<uint8_t *>(heap_caps_aligned_alloc(
            16, (bytes + 15U) & ~15U, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (!buffer.pixels) {
            return ESP_ERR_NO_MEM;
        }
        buffer.capacity = bytes;
    }
    io.outbuf = buffer.pixels;
    if (jpeg_dec_process(_jpeg, &io) != JPEG_ERR_OK) {
        return ESP_FAIL;
    }
    buffer.width = info.width;
    buffer.height = info.height;
    buffer.first_row = 0;
    buffer.end_row = info.height;
    // Compare only the unchanged top and bottom margins on the decoder
    // task. A full-motion frame usually exits after just two comparisons.
    if (previous >= 0 && _frames[previous].width == info.width && _frames[previous].height == info.height) {
        const size_t stride = info.width * sizeof(uint16_t);
        auto same_row = [&](uint16_t y) {
            return memcmp(buffer.pixels + y * stride, _frames[previous].pixels + y * stride, stride) == 0;
        };
        while (buffer.first_row < buffer.end_row && same_row(buffer.first_row)) {
            ++buffer.first_row;
        }
        if (buffer.first_row == buffer.end_row) {
            return ESP_OK;
        }
        while (same_row(buffer.end_row - 1)) {
            --buffer.end_row;
        }
    }
    _pending_buffer_index.store(index);
    return ESP_OK;
}

void VideoPlayer::releaseFrameBuffers()
{
    for (auto &buffer : _frames) {
        heap_caps_free(buffer.pixels);
        buffer = {};
    }
    _display_buffer_index = -1;
    _pending_buffer_index = -1;
}

esp_err_t VideoPlayer::playFile(const char *path, int &advance, uint32_t start_ms)
{
    _position_ms.store(start_ms);
    // Keep both readers and the audio decoder in the worker. No file, codec
    // callback or additional task can survive beyond the storage lease.
    struct Clip {
        media_file_t *file = nullptr;
        media_reader_t *video = nullptr;
        media_reader_t *audio = nullptr;
        audio_track_t *track = nullptr;
        esp_extractor_frame_info_t picture = {};
        esp_extractor_frame_info_t sound = {};

        void closeSound()
        {
            if (sound.frame_buffer) {
                media_reader_release(audio, &sound);
            }
            audio_track_close(track);
            track = nullptr;
            media_reader_close(audio);
            audio = nullptr;
        }

        ~Clip()
        {
            closeSound();
            if (picture.frame_buffer) {
                media_reader_release(video, &picture);
            }
            media_reader_close(video);
            media_file_close(file);
        }
    } clip;

    ESP_RETURN_ON_ERROR(media_file_open(path, &clip.file), ESP_UTILS_LOG_TAG, "Open clip");
    ESP_RETURN_ON_ERROR(media_reader_open(clip.file, ESP_EXTRACTOR_STREAM_TYPE_VIDEO,
                                         VIDEO_POOL_BYTES, &clip.video), ESP_UTILS_LOG_TAG, "Read video");
    const auto *info = media_reader_info(clip.video);
    if (info->video_info.format != ESP_EXTRACTOR_VIDEO_FORMAT_MJPEG ||
            info->video_info.width > BSP_LCD_H_RES || info->video_info.height > BSP_LCD_V_RES) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    if (media_reader_open(clip.file, ESP_EXTRACTOR_STREAM_TYPE_AUDIO, AUDIO_POOL_BYTES, &clip.audio) == ESP_OK &&
            audio_track_open(&media_reader_info(clip.audio)->audio_info, &clip.track) != ESP_OK) {
        clip.closeSound();
    }
    if (start_ms && (!media_reader_seek(clip.video, start_ms) ||
                     (clip.audio && !media_reader_seek(clip.audio, start_ms)))) {
        // Reopen both streams from zero if either track has no seek index.
        return ESP_ERR_NOT_SUPPORTED;
    }

    _last_error.store(ESP_OK);
    _state.store(_user_paused.load() ? State::Paused : State::Playing);
    _duration_ms.store(info->duration);
    int64_t start_us = esp_timer_get_time() - start_ms * 1000LL;
    int64_t last_shown_us = -MIN_FRAME_INTERVAL_US;
    bool seen_video = false;
    uint32_t rate = 0;
    uint8_t channels = 0;
    int16_t *pcm = nullptr;
    uint32_t remaining = 0;
    uint32_t offset = 0;

    while (!_stop_requested.load()) {
        // Only the worker touches the codec, including while paused.
        const int volume = _volume_request.exchange(-1);
        if (volume >= 0 && _audio_claimed) {
            (void)bsp_extra_codec_volume_set(volume, nullptr);
            _volume.store(bsp_extra_codec_volume_get());
        }
        const Command command = _command.exchange(Command::None);
        if (command == Command::Next || command == Command::Previous) {
            advance = command == Command::Next ? 1 : -1;
            return ESP_OK;
        }
        const bool paused = _user_paused.load();
        if (paused && seen_video) {
            const int64_t before = esp_timer_get_time();
            if (_audio_session_acquired && releaseAudio() != ESP_OK) {
                return ESP_FAIL;
            }
            _state.store(State::Paused);
            vTaskDelay(pdMS_TO_TICKS(20));
            start_us += esp_timer_get_time() - before;
            continue;
        }
        if (!paused && _state.load() == State::Paused) {
            _state.store(State::Playing);
        }

        if (!clip.picture.frame_buffer) {
            const esp_err_t result = media_reader_read(clip.video, &clip.picture);
            if (result != ESP_OK) {
                return result == ESP_ERR_NOT_FOUND && seen_video ? ESP_OK : result;
            }
        }
        bool format_changed = false;
        if (!paused && clip.audio && !remaining) {
            if (clip.sound.frame_buffer) {
                media_reader_release(clip.audio, &clip.sound);
            }
            bool ready = media_reader_read(clip.audio, &clip.sound) == ESP_OK &&
                         audio_track_decode(clip.track, clip.sound.frame_buffer, clip.sound.frame_size,
                                            &pcm, &remaining) == ESP_OK;
            offset = 0;
            if (ready && remaining) {
                uint32_t sample_rate;
                uint8_t ch;
                audio_track_format(clip.track, &sample_rate, &ch);
                format_changed = rate != sample_rate || channels != ch;
                rate = sample_rate;
                channels = ch;
                ready = is_supported_pcm_rate(rate) && (ch == 1 || ch == 2);
            }
            if (!ready) {
                clip.closeSound();
                remaining = 0;
                if (releaseAudio() != ESP_OK) {
                    return ESP_FAIL;
                }
            }
        }

        // A paused bookmark should display its frame without taking the bus.
        // Claim only when PCM is ready, including partially consumed buffers.
        if (!paused && remaining && (!_audio_claimed || format_changed)) {
            if (_stop_requested.load()) {
                break;
            }
            const esp_err_t result = configureAudio(rate, channels);
            if (_stop_requested.load()) {
                break;
            }
            if (result != ESP_OK) {
                if (releaseAudio() != ESP_OK) {
                    return ESP_FAIL;
                }
                _last_error.store(result);
                _user_paused.store(true);
                _state.store(State::Paused);
                continue;
            }
            _last_error.store(ESP_OK);
        }

        const int64_t elapsed = esp_timer_get_time() - start_us;
        const int64_t due = clip.picture.pts * 1000LL;
        // Split long AVI PCM packets into small writes so pictures and the
        // pause/skip controls keep advancing even on slow SD cards.
        if (remaining && !paused) {
            const uint32_t bytes_per_sample = channels * sizeof(int16_t);
            const int64_t sound_due = clip.sound.pts * 1000LL + offset * 1000000LL / (rate * bytes_per_sample);
            if (sound_due <= elapsed + 40000 && sound_due <= due + 40000) {
                const size_t count = std::min(remaining, (rate / 100) * bytes_per_sample);
                size_t written = 0;
                if (bsp_extra_i2s_write(reinterpret_cast<uint8_t *>(pcm) + offset, count, &written, 1000) != ESP_OK ||
                        written != count) {
                    clip.closeSound();
                    remaining = 0;
                    if (releaseAudio() != ESP_OK) {
                        return ESP_FAIL;
                    }
                } else {
                    offset += count;
                    remaining -= count;
                }
                continue;
            }
        }
        if (!paused && due > elapsed) {
            vTaskDelay(pdMS_TO_TICKS(3));
            continue;
        }

        _position_ms.store(clip.picture.pts);
        if (!seen_video || (elapsed - last_shown_us >= MIN_FRAME_INTERVAL_US - 3000 &&
                            (elapsed - due < 100000 || elapsed - last_shown_us >= 200000))) {
            const esp_err_t decoded = decodeVideo(clip.picture.frame_buffer, clip.picture.frame_size);
            if (decoded == ESP_OK) {
                seen_video = true;
                last_shown_us = elapsed;
            } else if (decoded == ESP_ERR_INVALID_SIZE || decoded == ESP_ERR_NO_MEM) {
                return decoded;
            }
        }
        media_reader_release(clip.video, &clip.picture);
    }
    return ESP_OK;
}

void VideoPlayer::workerTask(void *arg)
{
    auto *self = static_cast<VideoPlayer *>(arg);
    (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    esp_err_t result = storage_service_acquire(&self->_storage_lease);
    if (result == ESP_OK) {
        self->_state.store(State::Scanning);
        result = self->scanVideos();
        if (result == ESP_ERR_NOT_FOUND) {
            self->_state.store(State::Empty);
        }
    }
    if (result == ESP_OK) {
        self->_state.store(State::Preparing);
        result = self->initJpeg();
    }

    int index = 0;
    int failures = 0;
    uint32_t resume_ms = 0;
    const int count = self->_file_count.load();
    for (int i = 0; i < count; ++i) {
        if (self->_resume_path == self->_files[i]) {
            index = i;
            resume_ms = self->_resume_ms;
            break;
        }
    }
    while (result == ESP_OK && !self->_stop_requested.load()) {
        self->_current_index.store(index);
        int advance = 1;
        const auto *path = self->_files[index];
        result = self->playFile(path, advance, resume_ms);
        if (resume_ms && result == ESP_ERR_NOT_SUPPORTED && !self->_stop_requested.load()) {
            result = self->playFile(path, advance, 0);
        }
        resume_ms = 0;
        if (self->releaseAudio() != ESP_OK) {
            result = ESP_FAIL;
            break;
        }
        if (self->_stop_requested.load()) {
            self->_resume_path = path;
            self->_resume_ms = self->_position_ms.load();
            break;
        }
        if (result == ESP_OK) {
            failures = 0;
        } else {
            ESP_UTILS_LOGW("Skipping clip %d: %s", index + 1, esp_err_to_name(result));
            if (++failures >= count) {
                break;
            }
            result = ESP_OK;
        }
        index = (index + advance + count) % count;
    }

    const bool cleanup_ok = self->cleanupPlaybackResources();
    if (!cleanup_ok) {
        self->_state.store(State::Error);
    } else if (self->_stop_requested.load()) {
        self->_state.store(State::Idle);
    } else if (self->_state.load() != State::Empty) {
        self->_last_error.store(result);
        self->_state.store(State::Error);
    }
    self->_worker_task.store(nullptr);
    self->_worker_stopped.store(true);
    vTaskDeleteWithCaps(nullptr);
}

void VideoPlayer::controlEvent(lv_event_t *event)
{
    auto *self = static_cast<VideoPlayer *>(lv_event_get_user_data(event));
    if (!self || lv_event_get_code(event) != LV_EVENT_CLICKED) {
        return;
    }
    self->showChrome();
    auto *target = static_cast<lv_obj_t *>(lv_event_get_target(event));
    Command command = static_cast<Command>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target)));
    if (command == Command::Pause) {
        self->_user_paused.store(!self->_user_paused.load());
    } else {
        self->_user_paused.store(false);
        self->_command.store(command);
    }
}

void VideoPlayer::chromeEvent(lv_event_t *event)
{
    auto *self = static_cast<VideoPlayer *>(lv_event_get_user_data(event));
    if (!self || lv_event_get_code(event) != LV_EVENT_CLICKED) {
        return;
    }
    if (self->_state.load() != State::Playing) {
        self->showChrome();
        return;
    }
    if (self->_chrome_visible) {
        self->setChromeVisible(false);
        self->_chrome_hide_at_ms = 0;
    } else {
        self->showChrome();
    }
}

void VideoPlayer::uiTimer(lv_timer_t *timer)
{
    auto *self = static_cast<VideoPlayer *>(lv_timer_get_user_data(timer));
    if (self) {
        self->updateUi();
    }
}

void VideoPlayer::updateUi()
{
    const int pending_index = _pending_buffer_index.load();
    if (pending_index >= 0 && pending_index < 2 && _canvas && _ui_accept_frames.load()) {
        const auto &frame = _frames[pending_index];
        auto *buf = lv_canvas_get_draw_buf(_canvas);
        if (_display_buffer_index.load() < 0 || buf->header.w != frame.width || buf->header.h != frame.height) {
            lv_canvas_set_buffer(_canvas, frame.pixels, frame.width, frame.height, LV_COLOR_FORMAT_RGB565);
            lv_obj_set_size(_canvas, frame.width, frame.height);
            lv_obj_center(_canvas);
            lv_image_set_scale(_canvas, std::min(BSP_LCD_H_RES * 256 / frame.width, BSP_LCD_V_RES * 256 / frame.height));
        } else {
            // Rebinding the whole canvas would invalidate its complete bounds.
            // LVGL reads aligned RGB565 sources directly without caching.
            // Replace the backing pixels only while holding the LVGL lock.
            buf->data = frame.pixels;
            buf->unaligned_data = frame.pixels;
            lv_area_t area;
            lv_obj_get_coords(_canvas, &area);
            const int scale = lv_image_get_scale(_canvas);
            if (scale == LV_SCALE_NONE) {
                area.y2 = area.y1 + frame.end_row - 1;
                area.y1 += frame.first_row;
            } else {
                // LVGL interpolates the scaled source over each display
                // buffer stripe. Keep those boundaries stable at both edges.
                lv_point_t pivot;
                lv_image_get_pivot(_canvas, &pivot);
                const int cy = area.y1 + pivot.y;
                const auto *display_buf = lv_display_get_buf_active(lv_obj_get_display(_canvas));
                const int rows = std::max<int>(1, display_buf->data_size / (BSP_LCD_H_RES * sizeof(uint16_t)));
                const int top = cy + (frame.first_row - 1 - pivot.y) * scale / 256 - 2;
                const int bottom = cy + (frame.end_row + 1 - pivot.y) * scale / 256 + 1;
                area.y1 = top / rows * rows;
                area.y2 = (bottom / rows + 1) * rows - 1;
                area.x1 = 0;
                area.x2 = BSP_LCD_H_RES - 1;
            }
            lv_obj_invalidate_area(_screen, &area);
        }
        _display_buffer_index.store(pending_index);
        _pending_buffer_index.store(-1);
        _presented_frame_count.fetch_add(1, std::memory_order_relaxed);
        if (_hero_icon) {
            lv_obj_add_flag(_hero_icon, LV_OBJ_FLAG_HIDDEN);
        }
    }

    const State state = _state.load();
    const int count = _file_count.load();
    const int index = _current_index.load();
    if (state != _last_ui_state) {
        if (state == State::Playing) {
            showChrome();
        } else {
            setChromeVisible(true);
            _chrome_hide_at_ms = 0;
        }
        _last_ui_state = state;
    }
    if (state == State::Playing && _chrome_visible && !lv_slider_is_dragged(_volume_slider) &&
            _chrome_hide_at_ms != 0 &&
            static_cast<int32_t>(lv_tick_get() - _chrome_hide_at_ms) >= 0) {
        setChromeVisible(false);
        _chrome_hide_at_ms = 0;
    }
    if (!_chrome_visible && state == State::Playing) {
        return;
    }
    updateControlState(state, count);

    if (_time_label) {
        const unsigned pos = _position_ms.load() / 1000;
        const unsigned total = _duration_ms.load() / 1000;
        char time[32] = {};
        if (count) {
            snprintf(time, sizeof(time), "%u:%02u / %u:%02u", pos / 60, pos % 60, total / 60, total % 60);
        }
        if (strcmp(lv_label_get_text(_time_label), time) != 0) {
            lv_label_set_text(_time_label, time);
        }
    }
    if (_counter_label) {
        char counter[32];
        snprintf(counter, sizeof(counter), "%d / %d", count ? index + 1 : 0, count);
        if (strcmp(lv_label_get_text(_counter_label), counter) != 0) {
            lv_label_set_text(_counter_label, counter);
        }
    }
    if (_play_button_label) {
        const char *symbol = state == State::Paused ? LV_SYMBOL_PLAY : LV_SYMBOL_PAUSE;
        if (strcmp(lv_label_get_text(_play_button_label), symbol) != 0) {
            lv_label_set_text(_play_button_label, symbol);
        }
    }
    if (_status_label) {
        const char *text = nullptr;
        switch (state) {
        case State::Mounting: text = "Mounting SD card..."; break;
        case State::Scanning: text = "Scanning videos..."; break;
        case State::Preparing: text = "Preparing video..."; break;
        case State::Paused:
            text = _last_error.load() == ESP_OK ? "Paused" : "Audio unavailable. Tap play to retry.";
            break;
        case State::Empty:
            text = "No clips found\nCopy MJPEG MP4 or AVI to /videos";
            break;
        case State::Error:
            text = "Check SD card and video format\nUse MJPEG up to 480 x 480";
            break;
        case State::Stopping: text = "Closing..."; break;
        case State::Idle: text = "Stopped"; break;
        case State::Playing: default: break;
        }
        if (text) {
            if (strcmp(lv_label_get_text(_status_label), text) != 0) {
                lv_label_set_text(_status_label, text);
            }
            lv_obj_remove_flag(_status_label, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(_status_label, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

} // namespace esp_brookesia::apps
