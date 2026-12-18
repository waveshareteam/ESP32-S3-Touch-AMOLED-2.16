/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include "lvgl.h"

/**
 * Touch controls for the square 480 × 480 display. All methods run in the LVGL task.
 * The player owns playback state, the codec and the parent screen.
 */
class NowPlayingView {
public:
    enum class Action {
        PREV,
        PLAY_PAUSE,
        NEXT,
        LIST,
        MODE,
        VOLUME,
    };
    using ActionHandler = std::function<void(Action)>;

    ~NowPlayingView();

    void create(lv_obj_t *parent, ActionHandler handler, int volume);
    // Release image buffers before the parent screen is deleted.
    void destroy();

    lv_obj_t *root() const
    {
        return _root;
    }

    void setTitle(const char *text);
    void setSubtitle(const char *text);
    void setTime(uint32_t position_ms, uint32_t duration_ms);
    void setPlaying(bool playing);
    void setSource(bool sd);
    // Feed the current decoded audio level (0–100) on the player UI tick.
    void setLevel(uint8_t level);
    void setModeSymbol(const char *symbol);
    void setVolume(int volume);
    int volume() const;

    // Decodes a JPEG cover; the previous cover stays until the new one is ready
    bool setCoverJpeg(const uint8_t *jpeg, size_t len);
    void clearCover();

private:
    lv_obj_t *_root = nullptr;
    lv_obj_t *_progress = nullptr;
    lv_obj_t *_volume_slider = nullptr;
    lv_obj_t *_volume_label = nullptr;
    lv_obj_t *_cover_img = nullptr;
    lv_obj_t *_placeholder = nullptr;
    lv_obj_t *_source = nullptr;
    lv_obj_t *_state = nullptr;
    lv_obj_t *_title_label = nullptr;
    lv_obj_t *_subtitle_label = nullptr;
    lv_obj_t *_elapsed_label = nullptr;
    lv_obj_t *_duration_label = nullptr;
    lv_obj_t *_play_btn = nullptr;
    lv_obj_t *_play_icon = nullptr;
    lv_obj_t *_mode_icon = nullptr;

    ActionHandler _handler;
    bool _playing = false;
    static constexpr int METER_BARS = 11;
    lv_obj_t *_meters[2] = {};
    uint8_t _levels[METER_BARS] = {};
    lv_color_t _accent = {};

    lv_image_dsc_t _cover_dsc[2] = {};
    uint8_t *_cover_pixels[2] = {};
    int _cover_index = 0;

    lv_obj_t *createButton(lv_obj_t *parent, const char *symbol, int size, Action action, const lv_font_t *font);
    void setAccent(lv_color_t color);
    void releaseCoverBuffer(int index);
    bool decodeCover(const uint8_t *jpeg, size_t len, int index);

    static void draw_meter_cb(lv_event_t *e);
    static void action_event_cb(lv_event_t *e);
};
