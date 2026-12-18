/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once

#include <atomic>
#include <string>
#include <stddef.h>
#include <stdint.h>

#include "esp_jpeg_dec.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "storage_service.h"
#include "systems/phone/esp_brookesia_phone_app.hpp"

namespace esp_brookesia::apps {

class VideoPlayer : public systems::phone::App {
public:
    static VideoPlayer *requestInstance(bool use_status_bar = false, bool use_navigation_bar = false);
    ~VideoPlayer();

    /** Number of decoded frames that the LVGL canvas has actually consumed. */
    uint32_t getPresentedFrameCount() const;

protected:
    VideoPlayer(bool use_status_bar, bool use_navigation_bar);

    bool run() override;
    bool back() override;
    bool close() override;
    bool init() override;
    bool deinit() override;
    bool pause() override;
    bool resume() override;

private:
    enum class State : uint8_t {
        Idle,
        Mounting,
        Scanning,
        Preparing,
        Playing,
        Paused,
        Empty,
        Error,
        Stopping,
    };

    enum class Command : uint8_t {
        None,
        Pause,
        Previous,
        Next,
    };

    static VideoPlayer *_instance;

    lv_obj_t *_canvas = nullptr;
    lv_obj_t *_screen = nullptr;
    lv_obj_t *_header = nullptr;
    lv_obj_t *_controls = nullptr;
    lv_obj_t *_hero_icon = nullptr;
    lv_obj_t *_status_label = nullptr;
    lv_obj_t *_volume_slider = nullptr;
    lv_obj_t *_time_label = nullptr;
    lv_obj_t *_counter_label = nullptr;
    lv_obj_t *_previous_button = nullptr;
    lv_obj_t *_play_button = nullptr;
    lv_obj_t *_next_button = nullptr;
    lv_obj_t *_play_button_label = nullptr;
    lv_timer_t *_ui_timer = nullptr;
    uint16_t _placeholder_pixel = 0;
    State _last_ui_state = State::Idle;
    bool _chrome_visible = true;
    uint32_t _chrome_hide_at_ms = 0;

    std::atomic<State> _state{State::Idle};
    std::atomic<Command> _command{Command::None};
    std::atomic<TaskHandle_t> _worker_task{nullptr};
    std::atomic<bool> _stop_requested{false};
    std::atomic<bool> _user_paused{false};
    // Only the worker accesses the bookmark while it is running.
    std::string _resume_path;
    uint32_t _resume_ms = 0;
    std::atomic<bool> _worker_stopped{true};
    std::atomic<bool> _ui_accept_frames{false};
    std::atomic<int> _file_count{0};
    std::atomic<int> _current_index{0};
    std::atomic<int> _volume{-1};
    std::atomic<int> _volume_request{-1};
    std::atomic<uint32_t> _position_ms{0};
    std::atomic<uint32_t> _duration_ms{0};
    std::atomic<uint32_t> _presented_frame_count{0};
    std::atomic<esp_err_t> _last_error{ESP_OK};
    std::atomic<bool> _cleanup_complete{true};

    storage_service_lease_t _storage_lease = {};
    char **_files = nullptr;
    jpeg_dec_handle_t _jpeg = nullptr;
    struct Frame {
        uint8_t *pixels;
        size_t capacity;
        uint16_t width;
        uint16_t height;
        uint16_t first_row;
        uint16_t end_row;
    } _frames[2] = {};
    std::atomic<int> _display_buffer_index{-1};
    std::atomic<int> _pending_buffer_index{-1};
    bool _audio_claimed = false;
    bool _audio_session_acquired = false;

    bool startWorker();
    bool stopWorker(TickType_t timeout);
    void detachCanvas();
    void destroyUi();
    void updateUi();
    void setChromeVisible(bool visible);
    void showChrome();
    void updateControlState(State state, int file_count);
    esp_err_t scanVideos();
    void freeVideos();
    esp_err_t initJpeg();
    void deinitJpeg();
    esp_err_t decodeVideo(uint8_t *data, uint32_t size);
    esp_err_t playFile(const char *path, int &advance, uint32_t start_ms);
    esp_err_t configureAudio(uint32_t rate, uint8_t channels);
    void releaseFrameBuffers();
    bool cleanupPlaybackResources();
    esp_err_t releaseAudio();

    static void workerTask(void *arg);
    static void controlEvent(lv_event_t *event);
    static void chromeEvent(lv_event_t *event);
    static void uiTimer(lv_timer_t *timer);
};

} // namespace esp_brookesia::apps
