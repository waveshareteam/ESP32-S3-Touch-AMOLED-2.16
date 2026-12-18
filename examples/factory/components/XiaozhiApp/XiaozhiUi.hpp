/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "lvgl.h"

namespace esp_brookesia::apps {

// The face, voice ring and captions share a 480 x 480 touch surface.
// Only the sphere and halo use a cached RGB565 canvas.
class XiaozhiUi {
public:
    using ActionCallback = void (*)(void *context);

    enum class Mode : uint8_t {
        Offline,
        Busy,           // Preparing or connecting
        Activation,
        Ready,
        Listening,
        Thinking,
        Speaking,
        Error,
    };

    XiaozhiUi() = default;
    ~XiaozhiUi();

    XiaozhiUi(const XiaozhiUi &) = delete;
    XiaozhiUi &operator=(const XiaozhiUi &) = delete;

    bool preload();
    bool create(
        lv_obj_t *parent,
        ActionCallback action_callback,
        void *action_context,
        bool multiline_subtitle = false
    );
    void destroy();
    void setForeground(bool foreground);

    void setNetworkReady(bool ready);
    void setStatus(const char *status);
    void setMode(Mode mode);
    /* Loudness of the voice heard or spoken, 0 to 1 */
    void setLevel(float level);
    void setChatMessage(const char *role, const char *text);
    void clearChatMessages();
    /* Shown below the orb while nothing is being said */
    void setHint(const char *hint);
    /* Replaces the state above the orb for a moment */
    void showToast(const char *text);
    void setEmotion(const char *emotion);
    void setActivation(const char *code, const char *message, bool visible);

    lv_obj_t *root() const
    {
        return _root;
    }

private:
    enum class Eyes : uint8_t {
        Open,
        Happy,
        Round,
        Sad,
        Squint,
        Wink,
        Closed,
    };

    void renderOrb(uint32_t color);
    void applyMode();
    void applyFace();
    void switchStyle();
    const char *expression() const;
    void updateSubtitle();
    void animate();
    void drawRing(lv_layer_t *layer);
    static Eyes eyesForEmotion(const char *emotion);
    static void tickCallback(lv_timer_t *timer);
    static void clickCallback(lv_event_t *event);
    static void ringDrawCallback(lv_event_t *event);

    lv_obj_t *_root = nullptr;
    lv_obj_t *_network = nullptr;
    lv_obj_t *_switch_label = nullptr;
    lv_obj_t *_action = nullptr;
    lv_obj_t *_action_label = nullptr;
    lv_obj_t *_action_icon = nullptr;
    lv_obj_t *_ring = nullptr;
    lv_obj_t *_orb = nullptr;
    uint16_t *_pixels = nullptr;
    lv_obj_t *_eye_pills[2] = {};
    lv_obj_t *_eye_arcs[2] = {};
    lv_obj_t *_mouth = nullptr;
    lv_obj_t *_mouth_arc = nullptr;
    lv_obj_t *_code_label = nullptr;
    lv_obj_t *_chip = nullptr;
    lv_obj_t *_chip_dot = nullptr;
    lv_obj_t *_status_label = nullptr;
    lv_obj_t *_user_label = nullptr;
    lv_obj_t *_reply_box = nullptr;
    lv_obj_t *_reply_label = nullptr;
    lv_timer_t *_tick = nullptr;

    ActionCallback _action_callback = nullptr;
    void *_action_context = nullptr;
    const lv_font_t *_text_font = nullptr;
    lv_obj_t *_user_box = nullptr;
    bool _fonts_acquired = false;
    bool _network_ready = true;
    bool _foreground = true;
    bool _cat = false;
    bool _cat_visible = false;
    bool _angry = false;

    Mode _mode = Mode::Offline;
    bool _mode_valid = false;
    Eyes _eyes = Eyes::Open;
    bool _face_valid = false;
    bool _activation_visible = false;
    static constexpr int RING_BARS = 48;

    float _level_target = 0;
    float _level = 0;
    float _phase = 0;
    uint8_t _bars[RING_BARS] = {};
    uint8_t _orbit = 0;
    uint32_t _blink_ms = 0;
    uint32_t _toast_until = 0;
    char _status[64] = {};
    char _hint[96] = {};
    char _user_text[512] = {};
    char _reply_text[512] = {};
    char _activation_message[192] = {};
};

} // namespace esp_brookesia::apps
