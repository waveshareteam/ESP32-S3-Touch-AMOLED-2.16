/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "XiaozhiUi.hpp"
#include "emote_face.h"

#include <algorithm>
#include <initializer_list>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app_fonts.h"
#include "sdkconfig.h"
#include "esp_heap_caps.h"
#include "esp_random.h"

namespace esp_brookesia::apps {

namespace {

constexpr uint32_t TICK_MS = 50;
constexpr int ORB_Y = -66;
constexpr int ORB_SIZE = 152;
constexpr int SCENE = 256;
constexpr int RING_INNER = 90;
constexpr int RING_REACH = 25;
constexpr int EYE_W = 18;
constexpr int EYE_H = 36;
constexpr int EYE_GAP = 24;             // From the orb's centre to each eye
constexpr int EYE_Y = -10;
constexpr int ARC_EYE_SIZE = 36;
constexpr int MOUTH_Y = 26;
// Calculate the unit vectors once. The panel driver may split a single
// redraw into many 12-line bands, each with its own drawing callback.
struct RingGeometry {
    static constexpr int COUNT = 48;
    struct Direction { float x, y; } direction[COUNT];

    RingGeometry()
    {
        for (int i = 0; i < COUNT; ++i) {
            const float angle = i * (2.0f * static_cast<float>(M_PI) / COUNT);
            direction[i] = {cosf(angle), sinf(angle)};
        }
    }
};
const RingGeometry ring;

constexpr uint32_t BLINK_MS = 180;
constexpr uint32_t TOAST_MS = 1200;

constexpr uint32_t NAVY = 0x080C18;
constexpr uint32_t TEXT_CHIP = 0xC9D1DE;
constexpr uint32_t TEXT_DIM = 0xB5C2DB;
constexpr uint32_t TEXT_USER = 0x95A9CB;

struct Rgb {
    float r, g, b;
};

Rgb rgbOf(uint32_t hex)
{
    return {((hex >> 16) & 0xFF) / 255.0f, ((hex >> 8) & 0xFF) / 255.0f, (hex & 0xFF) / 255.0f};
}

Rgb mix(Rgb a, Rgb b, float t)
{
    return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

float clamp01(float v)
{
    return v < 0 ? 0 : (v > 1 ? 1 : v);
}

uint32_t modeColor(XiaozhiUi::Mode mode)
{
    switch (mode) {
    case XiaozhiUi::Mode::Offline:
        return 0x658FFB;
    case XiaozhiUi::Mode::Busy:
    case XiaozhiUi::Mode::Activation:
        return 0x5B8CFF;
    case XiaozhiUi::Mode::Ready:
        return 0x4F7CFF;
    case XiaozhiUi::Mode::Listening:
        return 0x2EE6A6;
    case XiaozhiUi::Mode::Thinking:
        return 0xFFB84D;
    case XiaozhiUi::Mode::Speaking:
        return 0xA78BFA;
    case XiaozhiUi::Mode::Error:
    default:
        return 0xFF5C7A;
    }
}

void setHidden(lv_obj_t *object, bool hidden)
{
    if (!object || lv_obj_has_flag(object, LV_OBJ_FLAG_HIDDEN) == hidden) {
        return;
    }
    if (hidden) {
        lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
    }
}

void setLabelTextIfChanged(lv_obj_t *label, const char *text)
{
    if (!label) {
        return;
    }
    const char *value = text ? text : "";
    const char *current = lv_label_get_text(label);
    if (!current || strcmp(current, value) != 0) {
        lv_label_set_text(label, value);
    }
}

void copyText(char *destination, size_t capacity, const char *source)
{
    const char *text = source ? source : "";
    size_t size = strlen(text);
    if (size >= capacity) {
        size = capacity - 1;
        while (size && (static_cast<unsigned char>(text[size]) & 0xc0) == 0x80) --size;
    }
    memcpy(destination, text, size);
    destination[size] = 0;
}

lv_obj_t *createPlain(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    return obj;
}

lv_obj_t *createArc(lv_obj_t *parent, int size, int width)
{
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(arc, size, size);
    lv_arc_set_bg_angles(arc, 0, 0);
    lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, lv_color_white(), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(arc, 0, LV_PART_KNOB);
    lv_obj_add_flag(arc, LV_OBJ_FLAG_HIDDEN);
    return arc;
}

/* 0 to 1 and back over the blink */
float blinkClosure(uint32_t elapsed_ms)
{
    const float t = static_cast<float>(elapsed_ms) / BLINK_MS;
    return t < 0.5f ? t * 2 : (1 - t) * 2;
}

constexpr uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

} // namespace

XiaozhiUi::~XiaozhiUi()
{
    destroy();
}

bool XiaozhiUi::preload()
{
    return true;
}

// Composite the reference sphere, rim light and halo once per state. No
// full-screen wallpaper or ARGB layers need to be blended during speech.
void XiaozhiUi::renderOrb(uint32_t color)
{
    if (!_pixels) {
        lv_obj_set_style_bg_color(_orb, lv_color_hex(color), 0);
        return;
    }
    const Rgb base = rgbOf(color);
    const Rgb sky = rgbOf(NAVY);
    const Rgb white = {1, 1, 1};
    const Rgb dark = mix(rgbOf(0x0D1740), base, 0.12f);
    const Rgb rim = mix(base, white, 0.54f);
    constexpr float radius = ORB_SIZE / 2.0f;
    for (int y = 0; y < SCENE; ++y) {
        const float ny = (y + 0.5f - SCENE / 2) / radius;
        for (int x = 0; x < SCENE; ++x) {
            const float nx = (x + 0.5f - SCENE / 2) / radius;
            const float d2 = nx * nx + ny * ny;
            if (d2 >= 2.8f) {
                _pixels[y * SCENE + x] = 0x0863;
                continue;
            }
            const float d = sqrtf(d2);
            const float halo = clamp01((1.66f - d) * 1.5f);
            Rgb c = mix(sky, base, 0.50f * halo * halo);
            if (_cat_visible) {
                // Keep the light continuous across the entire circular field.
                const float glow = clamp01(1 - d2 / 2.75f);
                c = mix(sky, base, 0.56f * glow * glow);
            } else if (d < 1.01f) {
                const float nz = sqrtf(fmaxf(0, 1 - d2));
                const float diffuse = clamp01(0.63f*nz - 0.4f*nx - 0.6f*ny);
                Rgb body = mix(dark, base, diffuse * diffuse);
                const float edge = 1 - nz;
                body = mix(body, rim, edge * edge * 0.85f);
                const float shine = clamp01(0.72f*nz - 0.40f*nx - 0.57f*ny);
                const float shine4 = shine * shine * shine * shine;
                const float shine16 = shine4 * shine4 * shine4 * shine4;
                body = mix(body, white, 0.2f * shine4 + 0.62f * shine16 * shine16);
                body = mix(body, rim, clamp01((d - 0.966f) * 30));
                c = mix(c, body, clamp01((1 - d) * radius + 0.5f));
            }
            const float noise = (BAYER[y & 3][x & 3] + 0.5f) / 16.0f;
            _pixels[y * SCENE + x] = (static_cast<int>(31*c.r + noise) << 11) |
                                     (static_cast<int>(63*c.g + noise) << 5) |
                                      static_cast<int>(31*c.b + noise);
        }
    }
    if (_cat_visible) emote_face_set_backdrop(_pixels, SCENE);
    lv_obj_invalidate(_orb);
}

bool XiaozhiUi::create(
    lv_obj_t *parent,
    ActionCallback action_callback,
    void *action_context,
    bool multiline_subtitle
)
{
    (void)multiline_subtitle;
    if (!parent) {
        return false;
    }
    destroy();
    app_fonts_acquire();
    _fonts_acquired = true;
    _text_font = app_font_text_20();
    _action_callback = action_callback;
    _action_context = action_context;
    _root = createPlain(parent);
    lv_obj_set_size(_root, lv_pct(100), lv_pct(100));
    lv_obj_center(_root);
    lv_obj_set_style_bg_color(_root, lv_color_hex(NAVY), 0);
    lv_obj_set_style_bg_opa(_root, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(_root, lv_color_white(), 0);
    lv_obj_set_style_text_font(_root, _text_font, 0);

    // Sparse points of light frame the face without repainting the corners.
    constexpr int lights[][3] = {
        {42,112,3},{68,170,7},{105,129,3},{58,251,4},{108,218,5},{147,79,3},
        {364,93,4},{418,126,6},{381,179,4},{444,213,3},{390,252,6},{353,235,3}
    };
    for (auto &point : lights) {
        auto *star = createPlain(_root);
        lv_obj_set_pos(star, point[0], point[1]);
        lv_obj_set_size(star, point[2], point[2]);
        lv_obj_set_style_radius(star, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(star, lv_color_hex(0x8EBAF9), 0);
        lv_obj_set_style_bg_opa(star, point[2] * 23, 0);
    }

    _pixels = static_cast<uint16_t *>(heap_caps_malloc(SCENE * SCENE * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (_pixels) {
        _orb = lv_canvas_create(_root);
        lv_canvas_set_buffer(_orb, _pixels, SCENE, SCENE, LV_COLOR_FORMAT_RGB565);
        lv_obj_remove_flag(_orb, LV_OBJ_FLAG_CLICKABLE);
    } else {
        _orb = createPlain(_root);
        lv_obj_set_size(_orb, ORB_SIZE, ORB_SIZE);
        lv_obj_set_style_radius(_orb, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(_orb, LV_OPA_COVER, 0);
    }
    lv_obj_align(_orb, LV_ALIGN_CENTER, 0, ORB_Y);
    _ring = createPlain(_root);
    lv_obj_set_size(_ring, SCENE, SCENE);
    lv_obj_align(_ring, LV_ALIGN_CENTER, 0, ORB_Y);
    lv_obj_add_event_cb(_ring, ringDrawCallback, LV_EVENT_DRAW_MAIN, this);

    // Short taps act on the conversation, a hold switches the character.
    lv_obj_t *face = createPlain(_root);
    lv_obj_set_size(face, ORB_SIZE, ORB_SIZE);
    lv_obj_align(face, LV_ALIGN_CENTER, 0, ORB_Y);
    lv_obj_add_flag(face, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(face, clickCallback, LV_EVENT_SHORT_CLICKED, this);
    lv_obj_add_event_cb(face, [](lv_event_t *e) {
        static_cast<XiaozhiUi *>(lv_event_get_user_data(e))->switchStyle();
    }, LV_EVENT_LONG_PRESSED, this);
    for (int i = 0; i < 2; i++) {
        const int x = i == 0 ? -EYE_GAP : EYE_GAP;
        _eye_pills[i] = createPlain(face);
        lv_obj_set_size(_eye_pills[i], EYE_W, EYE_H);
        lv_obj_set_style_radius(_eye_pills[i], LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_bg_color(_eye_pills[i], lv_color_white(), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(_eye_pills[i], LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_shadow_width(_eye_pills[i], 14, LV_PART_MAIN);
        lv_obj_set_style_shadow_color(_eye_pills[i], lv_color_white(), LV_PART_MAIN);
        lv_obj_set_style_shadow_opa(_eye_pills[i], LV_OPA_40, LV_PART_MAIN);
        lv_obj_align(_eye_pills[i], LV_ALIGN_CENTER, x, EYE_Y);

        _eye_arcs[i] = createArc(face, ARC_EYE_SIZE, 6);
        lv_obj_align(_eye_arcs[i], LV_ALIGN_CENTER, x, EYE_Y + 6);
    }
    _mouth = createPlain(face);
    lv_obj_set_style_radius(_mouth, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(_mouth, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_mouth, LV_OPA_90, LV_PART_MAIN);
    lv_obj_align(_mouth, LV_ALIGN_CENTER, 0, MOUTH_Y);
    _mouth_arc = createArc(face, 34, 5);
    lv_obj_align(_mouth_arc, LV_ALIGN_CENTER, 0, MOUTH_Y - 10);

    _code_label = lv_label_create(face);
    lv_obj_set_style_text_font(_code_label, &lv_font_montserrat_32, 0);
    lv_obj_center(_code_label);
    setHidden(_code_label, true);

    auto *name = lv_label_create(_root);
    lv_label_set_text(name, "Xiaozhi");
    lv_obj_set_style_text_font(name, &lv_font_montserrat_22, 0);
    lv_obj_set_pos(name, 24, 22);
    _network = lv_label_create(_root);
    lv_obj_set_style_text_font(_network, &lv_font_montserrat_18, 0);
    lv_obj_align_to(_network, name, LV_ALIGN_OUT_RIGHT_MID, 12, 0);
    _network_ready = true;
    setNetworkReady(false);
    _chip = createPlain(_root);
    lv_obj_set_size(_chip, LV_SIZE_CONTENT, 38);
    lv_obj_set_style_radius(_chip, 19, 0);
    lv_obj_set_style_pad_hor(_chip, 14, 0);
    lv_obj_set_style_pad_column(_chip, 9, 0);
    lv_obj_set_style_bg_color(_chip, lv_color_hex(0x192337), 0);
    lv_obj_set_style_bg_opa(_chip, LV_OPA_COVER, 0);
    lv_obj_set_flex_flow(_chip, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(_chip, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_align(_chip, LV_ALIGN_TOP_RIGHT, -20, 16);
    _chip_dot = createPlain(_chip);
    lv_obj_set_size(_chip_dot, 9, 9);
    lv_obj_set_style_radius(_chip_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(_chip_dot, LV_OPA_COVER, 0);
    _status_label = lv_label_create(_chip);
    lv_obj_set_style_text_color(_status_label, lv_color_hex(TEXT_CHIP), 0);
    lv_obj_set_style_max_width(_status_label, 248, 0);
    lv_label_set_long_mode(_status_label, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(_status_label, "");

    // Keep each message independently scrollable. Long replies never push
    // the action control into the bottom-edge navigation area.
    auto caption = [this](lv_obj_t *&box, lv_obj_t *&label, int top, int height, uint32_t color) {
        box = createPlain(_root);
        lv_obj_set_size(box, 432, height);
        lv_obj_align(box, LV_ALIGN_TOP_MID, 0, top);
        lv_obj_add_flag(box, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE));
        lv_obj_set_scroll_dir(box, LV_DIR_VER);
        lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_AUTO);
        label = lv_label_create(box);
        lv_obj_set_width(label, 420);
        lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_line_space(label, 3, 0);
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 0);
        lv_label_set_text(label, "");
    };
    caption(_user_box, _user_label, 297, 27, TEXT_USER);
    caption(_reply_box, _reply_label, 329, 56, 0xFFFFFF);

    _action = lv_button_create(_root);
    lv_obj_set_size(_action, 246, 58);
    lv_obj_align(_action, LV_ALIGN_TOP_MID, -58, 396);
    lv_obj_set_style_radius(_action, 29, 0);
    lv_obj_set_style_shadow_width(_action, 0, 0);
    lv_obj_set_style_pad_all(_action, 0, 0);
    lv_obj_set_style_pad_column(_action, 12, 0);
    lv_obj_set_flex_flow(_action, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(_action, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    _action_icon = lv_label_create(_action);
    lv_obj_set_style_text_font(_action_icon, &lv_font_montserrat_20, 0);
    _action_label = lv_label_create(_action);
    lv_obj_set_style_text_font(_action_label, _text_font, 0);
    lv_obj_add_event_cb(_action, clickCallback, LV_EVENT_CLICKED, this);

    auto *toggle = lv_button_create(_root);
    lv_obj_set_size(toggle, 104, 58);
    lv_obj_align(toggle, LV_ALIGN_TOP_MID, 129, 396);
    lv_obj_set_style_radius(toggle, 29, 0);
    lv_obj_set_style_bg_color(toggle, lv_color_hex(0x1C293D), 0);
    lv_obj_set_style_shadow_width(toggle, 0, 0);
    lv_obj_set_style_pad_all(toggle, 0, 0);
    _switch_label = lv_label_create(toggle);
    lv_obj_set_style_text_font(_switch_label, &lv_font_montserrat_18, 0);
    lv_obj_center(_switch_label);
    lv_obj_add_event_cb(toggle, [](lv_event_t *e) {
        static_cast<XiaozhiUi *>(lv_event_get_user_data(e))->switchStyle();
    }, LV_EVENT_CLICKED, this);

    _foreground = true;
    _blink_ms = 3000;
    setMode(Mode::Offline);
    clearChatMessages();
    _tick = lv_timer_create(tickCallback, TICK_MS, this);
    return true;
}

void XiaozhiUi::destroy()
{
    if (_cat_visible) emote_face_stop();
    _cat_visible = false;
    _switch_label = nullptr;
    if (_tick) lv_timer_delete(_tick);
    if (_root) lv_obj_delete(_root);
    heap_caps_free(_pixels);
    if (_fonts_acquired) app_fonts_release();
    _fonts_acquired = false;
    _pixels = nullptr;
    _tick = nullptr;
    _root = _orb = _ring = _chip = _network = _status_label = _chip_dot = nullptr;
    _user_box = _user_label = _reply_box = _reply_label = _code_label = nullptr;
    _action = _action_icon = _action_label = nullptr;
    _mode_valid = _face_valid = _activation_visible = false;
    _status[0] = _hint[0] = _user_text[0] = _reply_text[0] = _activation_message[0] = 0;
    _toast_until = 0;
    _level = _level_target = 0;
    _eyes = Eyes::Open;
}

void XiaozhiUi::setNetworkReady(bool ready)
{
    if (!_network || _network_ready == ready) return;
    _network_ready = ready;
    setLabelTextIfChanged(_network, LV_SYMBOL_WIFI);
    lv_obj_set_style_text_color(_network, lv_color_hex(ready ? 0x62E7BC : 0x65708F), 0);
}

void XiaozhiUi::setStatus(const char *status)
{
    copyText(_status, sizeof(_status), status);
    if (_toast_until == 0) {
        setLabelTextIfChanged(_status_label, _status);
    }
}

void XiaozhiUi::showToast(const char *text)
{
    if (!_status_label) {
        return;
    }
    setLabelTextIfChanged(_status_label, text);
    lv_obj_set_style_text_color(_status_label, lv_color_white(), LV_PART_MAIN);
    _toast_until = lv_tick_get() + TOAST_MS;
    if (_toast_until == 0) {
        _toast_until = 1;
    }
}

void XiaozhiUi::setMode(Mode mode)
{
    if (_mode_valid && _mode == mode) {
        return;
    }
    _mode = mode;
    _mode_valid = true;
    applyMode();
}

void XiaozhiUi::applyMode()
{
    if (!_root) {
        return;
    }
    const uint32_t color = modeColor(_mode);
    // Level samples arrive every 100 ms. Avoid scheduling multiple costly
    // spoke redraws per sample while WakeNet and Opus share the S3.
    if (_tick) {
        const bool voice = _mode == Mode::Speaking || _mode == Mode::Listening;
        lv_timer_set_period(_tick, voice ? 85 : TICK_MS);
    }
    if (_cat_visible) emote_face_stop();
    _cat_visible = false;
    const auto tint = lv_color_lighten(lv_color_hex(color), LV_OPA_30);
    lv_obj_set_style_bg_color(_action, tint, 0);
    lv_obj_set_style_bg_color(_action, lv_color_darken(tint, LV_OPA_20), LV_STATE_PRESSED);
    lv_obj_set_style_text_color(_action, lv_color_hex(NAVY), 0);
    const char *symbol = LV_SYMBOL_PLAY;
    const char *label = "Talk";
    switch (_mode) {
    case Mode::Offline: symbol = LV_SYMBOL_WIFI; label = "Connect Wi-Fi"; break;
    case Mode::Busy: symbol = LV_SYMBOL_REFRESH; label = "Connecting"; break;
    case Mode::Activation: symbol = LV_SYMBOL_VOLUME_MAX; label = "Replay code"; break;
    case Mode::Ready: break;
    case Mode::Thinking:
    case Mode::Listening: symbol = LV_SYMBOL_STOP; label = "Stop"; break;
    case Mode::Speaking: symbol = LV_SYMBOL_PAUSE; label = "Interrupt"; break;
    case Mode::Error: symbol = LV_SYMBOL_REFRESH; label = "Retry"; break;
    }
    setLabelTextIfChanged(_action_label, label);
    setLabelTextIfChanged(_action_icon, symbol);
    memset(_bars, 0, sizeof(_bars));
    lv_obj_invalidate(_ring);
    lv_obj_set_style_bg_color(_chip_dot, lv_color_hex(color), LV_PART_MAIN);
    _level = _level_target = 0;
    _face_valid = false;
    applyFace();
    if (!_cat_visible) renderOrb(color);
    updateSubtitle();
}

void XiaozhiUi::setLevel(float level)
{
    _level_target = clamp01(level);
}

void XiaozhiUi::setChatMessage(const char *role, const char *text)
{
    const bool user = role && strcmp(role, "user") == 0;
    const char *value = text ? text : "";
    if (user) {
        if (strcmp(_user_text, value) != 0) {
            copyText(_user_text, sizeof(_user_text), value);
            _reply_text[0] = '\0';      // A new question: the old answer goes
        }
    } else if (role && strcmp(role, "assistant") == 0) {
        copyText(_reply_text, sizeof(_reply_text), value);
    } else if (!value[0]) {
        _user_text[0] = '\0';
        _reply_text[0] = '\0';
    }
    updateSubtitle();
}

void XiaozhiUi::clearChatMessages()
{
    setChatMessage("system", "");
}

void XiaozhiUi::setHint(const char *hint)
{
    if (strcmp(_hint, hint ? hint : "") == 0) {
        return;
    }
    copyText(_hint, sizeof(_hint), hint);
    updateSubtitle();
}

void XiaozhiUi::updateSubtitle()
{
    if (!_reply_label) {
        return;
    }
    const bool chat = !_activation_visible && _mode != Mode::Offline && _mode != Mode::Error &&
                      (_user_text[0] || _reply_text[0]);
    const char *reply = chat ? _reply_text : _activation_visible ? _activation_message : _hint;
    const char *user = chat ? _user_text : "";
    const bool question = user[0] != 0;
    setHidden(_user_box, !question);
    if (strcmp(lv_label_get_text(_user_label), user)) {
        setLabelTextIfChanged(_user_label, user);
        lv_obj_scroll_to_y(_user_box, 0, LV_ANIM_OFF);
    }
    const int top = question ? 329 : (_activation_visible || chat) ? 299 : 326;
    if (lv_obj_get_style_y(_reply_box, LV_PART_MAIN) != top) {
        lv_obj_align(_reply_box, LV_ALIGN_TOP_MID, 0, top);
        lv_obj_set_height(_reply_box, 385 - top);
    }
    if (strcmp(lv_label_get_text(_reply_label), reply)) {
        setLabelTextIfChanged(_reply_label, reply);
        lv_obj_set_style_text_color(_reply_label, lv_color_hex(chat ? 0xFFFFFF : TEXT_DIM), 0);
        lv_obj_scroll_to_y(_reply_box, 0, LV_ANIM_OFF);
    }
}

XiaozhiUi::Eyes XiaozhiUi::eyesForEmotion(const char *emotion)
{
    static constexpr struct {
        const char *name;
        Eyes eyes;
    } EMOTIONS[] = {
        {"happy", Eyes::Happy}, {"laughing", Eyes::Happy}, {"funny", Eyes::Happy}, {"loving", Eyes::Happy},
        {"kissy", Eyes::Happy}, {"delicious", Eyes::Happy}, {"relaxed", Eyes::Happy}, {"confident", Eyes::Happy},
        {"cool", Eyes::Happy}, {"silly", Eyes::Wink}, {"winking", Eyes::Wink}, {"surprised", Eyes::Round},
        {"shocked", Eyes::Round}, {"sad", Eyes::Sad}, {"crying", Eyes::Sad}, {"angry", Eyes::Squint},
        {"embarrassed", Eyes::Squint}, {"thinking", Eyes::Squint}, {"confused", Eyes::Squint},
        {"sleepy", Eyes::Closed},
    };
    for (const auto &entry : EMOTIONS) {
        if (emotion && strcmp(emotion, entry.name) == 0) {
            return entry.eyes;
        }
    }
    return Eyes::Open;
}

void XiaozhiUi::setEmotion(const char *emotion)
{
    const Eyes eyes = eyesForEmotion(emotion);
    const bool angry = emotion && !strcmp(emotion, "angry");
    if (_face_valid && eyes == _eyes && angry == _angry) {
        return;
    }
    _eyes = eyes;
    _angry = angry;
    _face_valid = false;
    applyFace();
}

void XiaozhiUi::setForeground(bool foreground)
{
    _foreground = foreground;
    if (!_tick) return;
    if (foreground) {
        lv_timer_resume(_tick);
        _face_valid = false;
        applyFace();
    } else {
        lv_timer_pause(_tick);
        if (_cat_visible) emote_face_stop();
    }
}

const char *XiaozhiUi::expression() const
{
    if (_mode == Mode::Offline) return "sleepy";
    if (_mode == Mode::Busy || _mode == Mode::Thinking) return "thinking";
    if (_mode == Mode::Listening) return "listening";
    if (_mode == Mode::Error) return "sad";
    if (_angry) return "angry";
    switch (_eyes) {
    case Eyes::Happy: case Eyes::Wink: return "happy";
    case Eyes::Round: return "surprised";
    case Eyes::Sad: return "sad";
    case Eyes::Closed: return "sleepy";
    default: return _mode == Mode::Speaking ? "speaking" : "idle";
    }
}

void XiaozhiUi::switchStyle()
{
    if (_activation_visible) {
        showToast("Finish activation first");
        return;
    }
    _cat = !_cat;
    _face_valid = false;
    applyFace();
}

void XiaozhiUi::applyFace()
{
    if (!_root || _face_valid) {
        return;
    }
    _face_valid = true;
    const bool use_cat = _cat && !_activation_visible && _foreground;
    if (use_cat && (!_pixels || !emote_face_play(expression()))) {
        _cat = false;
        showToast("Using orb");
    }
    const bool visible = _cat && use_cat;
    if (_cat_visible != visible) {
        if (!visible) emote_face_stop();
        _cat_visible = visible;
        renderOrb(modeColor(_mode));
    }
    setLabelTextIfChanged(_switch_label, _cat ? LV_SYMBOL_REFRESH "  Orb" : LV_SYMBOL_REFRESH "  Cat");
    // Offline the face sleeps; while thinking it squints
    Eyes eyes = _eyes;
    if (_mode == Mode::Offline) {
        eyes = Eyes::Closed;
    } else if (_mode == Mode::Thinking && eyes == Eyes::Open) {
        eyes = Eyes::Squint;
    }
    const bool hide_face = _activation_visible || _cat_visible;
    for (int i = 0; i < 2; i++) {
        bool pill = !hide_face;
        bool arc = false;
        int w = EYE_W;
        int h = EYE_H;
        int y = EYE_Y;
        switch (eyes) {
        case Eyes::Happy:
            pill = false;
            arc = !hide_face;
            lv_arc_set_angles(_eye_arcs[i], 200, 340);
            break;
        case Eyes::Round:
            w = h = 28;
            break;
        case Eyes::Sad:
            h = 24;
            y = EYE_Y + 6;
            break;
        case Eyes::Squint:
            h = i == 0 ? 12 : 28;
            break;
        case Eyes::Wink:
            if (i == 1) {
                pill = false;
                arc = !hide_face;
                lv_arc_set_angles(_eye_arcs[i], 200, 340);
            }
            break;
        case Eyes::Closed:
            pill = false;
            arc = !hide_face;
            lv_arc_set_angles(_eye_arcs[i], 30, 150);
            break;
        case Eyes::Open:
        default:
            break;
        }
        lv_obj_set_size(_eye_pills[i], w, h);
        lv_obj_align(_eye_pills[i], LV_ALIGN_CENTER, i == 0 ? -EYE_GAP : EYE_GAP, y);
        lv_obj_set_style_bg_opa(_eye_pills[i], eyes == Eyes::Sad ? LV_OPA_70 : LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_align(_eye_arcs[i], LV_ALIGN_CENTER, i == 0 ? -EYE_GAP : EYE_GAP,
                     eyes == Eyes::Closed ? EYE_Y - 8 : EYE_Y + 6);
        setHidden(_eye_pills[i], !pill);
        setHidden(_eye_arcs[i], !arc);
    }

    // The mouth: open with the voice while speaking, round while listening, a smile at rest
    enum class Mouth { None, Smile, Open, Oval, Flat, Frown };
    Mouth mouth = Mouth::Smile;
    if (hide_face || _mode == Mode::Offline) {
        mouth = Mouth::None;
    } else if (_mode == Mode::Speaking) {
        mouth = Mouth::Open;
    } else if (_mode == Mode::Listening) {
        mouth = Mouth::Oval;
    } else if (_mode == Mode::Thinking || _mode == Mode::Busy) {
        mouth = Mouth::Flat;
    } else if (eyes == Eyes::Sad || _mode == Mode::Error) {
        mouth = Mouth::Frown;
    }
    setHidden(_mouth, !(mouth == Mouth::Open || mouth == Mouth::Oval || mouth == Mouth::Flat));
    setHidden(_mouth_arc, !(mouth == Mouth::Smile || mouth == Mouth::Frown));
    if (mouth == Mouth::Oval) {
        lv_obj_set_size(_mouth, 14, 14);
    } else if (mouth == Mouth::Flat) {
        lv_obj_set_size(_mouth, 18, 5);
    } else if (mouth == Mouth::Open) {
        lv_obj_set_size(_mouth, 24, 6);
    } else if (mouth == Mouth::Smile) {
        lv_arc_set_angles(_mouth_arc, 35, 145);
        lv_obj_align(_mouth_arc, LV_ALIGN_CENTER, 0, MOUTH_Y - 12);
    } else if (mouth == Mouth::Frown) {
        lv_arc_set_angles(_mouth_arc, 215, 325);
        lv_obj_align(_mouth_arc, LV_ALIGN_CENTER, 0, MOUTH_Y + 12);
    }
    setHidden(_code_label, !_activation_visible);
}

void XiaozhiUi::setActivation(const char *code, const char *message, bool visible)
{
    if (!_root) {
        return;
    }
    visible = visible && code && code[0];
    copyText(_activation_message, sizeof(_activation_message), visible ? message : "");
    setLabelTextIfChanged(_code_label, visible ? code : "");
    if (visible != _activation_visible) {
        _activation_visible = visible;
        _face_valid = false;
        applyFace();
    }
    updateSubtitle();
}

void XiaozhiUi::drawRing(lv_layer_t *layer)
{
    lv_area_t area;
    lv_obj_get_coords(_ring, &area);
    const float cx = (area.x1 + area.x2 + 1) / 2.0f;
    const float cy = (area.y1 + area.y2 + 1) / 2.0f;
    const lv_color_t color = lv_color_lighten(lv_color_hex(modeColor(_mode)), LV_OPA_20);

    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = color;
    line.width = 4;
    line.round_start = 1;
    line.round_end = 1;
    static_assert(RING_BARS == RingGeometry::COUNT);
    const auto &clip = layer->_clip_area;
    for (int i = 0; i < RING_BARS; i++) {
        const auto [c, s] = ring.direction[i];
        const int length = 2 + _bars[i];
        const float mid = RING_INNER + 0.5f * length;
        const int span = (length + 1) / 2 + 4;
        const float x = cx + c * mid, y = cy + s * mid;
        if (x + span < clip.x1 || x - span > clip.x2 || y + span < clip.y1 || y - span > clip.y2) continue;
        line.opa = static_cast<lv_opa_t>(68 + 7 * _bars[i]);
        line.p1.x = cx + c * RING_INNER;
        line.p1.y = cy + s * RING_INNER;
        line.p2.x = cx + c * (RING_INNER + length);
        line.p2.y = cy + s * (RING_INNER + length);
        lv_draw_line(layer, &line);
    }
}

void XiaozhiUi::animate()
{
    if (_toast_until && static_cast<int32_t>(lv_tick_get() - _toast_until) >= 0) {
        _toast_until = 0;
        lv_obj_set_style_text_color(_status_label, lv_color_hex(TEXT_CHIP), LV_PART_MAIN);
        setLabelTextIfChanged(_status_label, _status);
    }
    const bool voice = _mode == Mode::Listening || _mode == Mode::Speaking;
    const bool moving = _mode == Mode::Thinking || _mode == Mode::Busy;
    _level += (_level_target - _level) * (_level_target > _level ? 0.62f : 0.23f);
    _phase += 0.31f;
    _orbit = (_orbit + 1) % RING_BARS;
    // Update only the sectors where the quantized bar lengths changed.
    // Opposite sides of the orbit never invalidate the face in between.
    lv_area_t bounds;
    lv_obj_get_coords(_ring, &bounds);
    for (int sector = 0; sector < 12; ++sector) {
        lv_area_t area = {bounds.x2, bounds.y2, bounds.x1, bounds.y1};
        for (int i = sector * 4; i < sector * 4 + 4; ++i) {
            int value = 0;
            if (moving) {
                int distance = (_orbit + RING_BARS - i) % (RING_BARS / 2);
                value = distance < 7 ? 21 - 3 * distance : 0;
            } else if (voice) {
                float wave = 0.65f + 0.35f * sinf(_phase + i * 1.72f);
                value = static_cast<int>(RING_REACH * _level * wave + 0.5f);
            } else if (_mode == Mode::Ready) {
                value = static_cast<int>(2.5f + 2.4f * cosf(i * 0.52f - _phase * 0.45f));
            }
            if (value == _bars[i]) continue;
            // Include both endpoints of the longer bar to erase its old tail.
            const int outer = RING_INNER + 2 + std::max<int>(value, _bars[i]);
            const auto [c, s] = ring.direction[i];
            for (int r : {RING_INNER, outer}) {
                const int32_t x = bounds.x1 + SCENE / 2 + static_cast<int>(r * c);
                const int32_t y = bounds.y1 + SCENE / 2 + static_cast<int>(r * s);
                area.x1 = std::min<int32_t>(area.x1, x - 5);
                area.y1 = std::min<int32_t>(area.y1, y - 5);
                area.x2 = std::max<int32_t>(area.x2, x + 5);
                area.y2 = std::max<int32_t>(area.y2, y + 5);
            }
            _bars[i] = value;
        }
        if (area.x1 <= area.x2) lv_obj_invalidate_area(_ring, &area);
    }

    if (_cat_visible) {
        emote_face_present(_orb, _pixels, SCENE);
        return;
    }

    // Speaking, the mouth opens with the voice
    if (_mode == Mode::Speaking && !_activation_visible) {
        const int h = 6 + static_cast<int>(16 * _level);
        if (lv_obj_get_height(_mouth) != h) {
            lv_obj_set_height(_mouth, h);
        }
    }

    // Blink now and then while the eyes are open pills
    const bool can_blink = !_activation_visible && _mode != Mode::Offline &&
                           (_eyes == Eyes::Open || _eyes == Eyes::Round || _eyes == Eyes::Sad);
    if (!can_blink) return;
    const uint32_t interval = voice ? 85 : TICK_MS;
    if (_blink_ms > interval) {
        _blink_ms -= interval;
    } else {
        // The blink is over: back to the open eyes
        _blink_ms = 2500 + esp_random() % 3500 + BLINK_MS;
        _face_valid = false;
        applyFace();
    }
    if (_blink_ms <= BLINK_MS) {
        const float closed = blinkClosure(BLINK_MS - _blink_ms);
        for (auto *pill : _eye_pills) {
            const int open_h = _eyes == Eyes::Round ? 28 : (_eyes == Eyes::Sad ? 24 : EYE_H);
            lv_obj_set_height(pill, LV_MAX(4, static_cast<int>(open_h * (1 - closed))));
        }
    }
}

void XiaozhiUi::tickCallback(lv_timer_t *timer)
{
    auto *ui = static_cast<XiaozhiUi *>(lv_timer_get_user_data(timer));
    if (ui && ui->_root && lv_obj_get_screen(ui->_root) == lv_screen_active()) {
        ui->animate();
    }
}

void XiaozhiUi::clickCallback(lv_event_t *event)
{
    auto *ui = static_cast<XiaozhiUi *>(lv_event_get_user_data(event));
    if (ui && ui->_mode != Mode::Busy && ui->_action_callback) {
        ui->_action_callback(ui->_action_context);
    }
}

void XiaozhiUi::ringDrawCallback(lv_event_t *event)
{
    auto *ui = static_cast<XiaozhiUi *>(lv_event_get_user_data(event));
    if (ui && ui->_ring) {
        ui->drawRing(lv_event_get_layer(event));
    }
}

} // namespace esp_brookesia::apps
