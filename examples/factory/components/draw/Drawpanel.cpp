/*
 * SPDX-FileCopyrightText: 2023-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <algorithm>
#include <cstdlib>
#include <iterator>

#include "lvgl.h"
#include "esp_brookesia.hpp"
#ifdef ESP_UTILS_LOG_TAG
#   undef ESP_UTILS_LOG_TAG
#endif
#define ESP_UTILS_LOG_TAG "BS:Drawpanel"
#include "esp_lib_utils.h"
#include "Drawpanel.hpp"

#define APP_NAME "Draw"

LV_IMG_DECLARE(img_app_drawpanel);

namespace esp_brookesia::apps {
namespace {

constexpr int TOOLBAR_HEIGHT = 128;
constexpr int SWATCH_SIZE = 32;
constexpr uint32_t BACKGROUND = 0x111722;
constexpr uint32_t CONTROL = 0x253142;
constexpr uint32_t ACCENT = 0x61D7EA;
constexpr uint32_t COLORS[] = {0x000000, 0xE53935, 0xFB8C00, 0x43A047, 0x1E88E5, 0x8E24AA};
constexpr int RAINBOW = std::size(COLORS);
constexpr int ERASER = RAINBOW + 1;
constexpr int RADII[] = {1, 3, 7};

// Brookesia may keep a paused screen or defer deleting it until after close().
// Give each canvas its own buffer for exactly the lifetime of that object.
lv_obj_t *createCanvas(lv_obj_t *parent, int width, int height)
{
    auto *buf = lv_draw_buf_create(width, height, LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
    if (!buf) {
        return nullptr;
    }
    auto *canvas = lv_canvas_create(parent);
    if (!canvas) {
        lv_draw_buf_destroy(buf);
        return nullptr;
    }
    lv_obj_remove_style_all(canvas);
    lv_obj_set_size(canvas, width, height);
    lv_canvas_set_draw_buf(canvas, buf);
    lv_obj_add_event_cb(canvas, [](lv_event_t *e) {
        lv_draw_buf_destroy(static_cast<lv_draw_buf_t *>(lv_event_get_user_data(e)));
    }, LV_EVENT_DELETE, buf);
    return canvas;
}

lv_obj_t *createWheel(lv_obj_t *parent)
{
    auto *wheel = createCanvas(parent, SWATCH_SIZE, SWATCH_SIZE);
    if (!wheel) {
        return nullptr;
    }
    auto *buf = lv_canvas_get_draw_buf(wheel);
    const auto bg = lv_color_to_u16(lv_color_hex(BACKGROUND));
    for (int y = 0; y < SWATCH_SIZE; ++y) {
        auto *row = static_cast<uint16_t *>(lv_draw_buf_goto_xy(buf, 0, y));
        for (int x = 0; x < SWATCH_SIZE; ++x) {
            // Half-pixel centre keeps the wheel symmetric and atan2 away from (0,0).
            const int dx = 2 * x + 1 - SWATCH_SIZE;
            const int dy = 2 * y + 1 - SWATCH_SIZE;
            const int distance2 = dx * dx + dy * dy;
            row[x] = distance2 <= SWATCH_SIZE * SWATCH_SIZE ?
                lv_color_to_u16(lv_color_hsv_to_rgb(lv_atan2(dx, dy), 82, 100)) : bg;
        }
    }
    lv_draw_buf_flush_cache(buf, nullptr);
    return wheel;
}

lv_obj_t *control(lv_obj_t *parent, int x, int width, const char *text)
{
    auto *btn = lv_button_create(parent);
    lv_obj_remove_style_all(btn);
    lv_obj_set_pos(btn, x, 54);
    lv_obj_set_size(btn, width, 48);
    lv_obj_set_style_bg_color(btn, lv_color_hex(CONTROL), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(ACCENT), LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x42556B), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, 14, 0);
    lv_obj_set_style_text_color(btn, lv_color_white(), 0);
    lv_obj_set_style_text_color(btn, lv_color_hex(BACKGROUND), LV_STATE_CHECKED);
    lv_obj_set_style_text_font(btn, &lv_font_montserrat_18, 0);
    if (text) {
        auto *label = lv_label_create(btn);
        lv_label_set_text_static(label, text);
        lv_obj_center(label);
    }
    return btn;
}

// Round tip with a one-pixel antialiased rim. Both the stamp and the
// invalidation rectangle are clipped to the paper, even with press lock.
void stamp(lv_draw_buf_t *buf, int cx, int cy, int radius, uint16_t color)
{
    const int inner = radius * radius;
    const int outer = (radius + 1) * (radius + 1);
    const int left = std::max(0, cx - radius);
    const int right = std::min(int(buf->header.w) - 1, cx + radius);
    const int bottom = std::min(int(buf->header.h) - 1, cy + radius);
    for (int y = std::max(0, cy - radius); y <= bottom; ++y) {
        auto *row = static_cast<uint16_t *>(lv_draw_buf_goto_xy(buf, 0, y));
        const int dy2 = (y - cy) * (y - cy);
        for (int x = left; x <= right; ++x) {
            const int d2 = (x - cx) * (x - cx) + dy2;
            if (d2 <= inner) {
                row[x] = color;
            } else if (d2 < outer) {
                row[x] = lv_color_16_16_mix(color, row[x], 255 * (outer - d2) / (outer - inner));
            }
        }
    }
}

} // namespace

Drawpanel *Drawpanel::_instance = nullptr;

Drawpanel *Drawpanel::requestInstance(bool use_status_bar, bool use_navigation_bar)
{
    if (_instance == nullptr) {
        _instance = new Drawpanel(use_status_bar, use_navigation_bar);
    }
    return _instance;
}

Drawpanel::Drawpanel(bool use_status_bar, bool use_navigation_bar) :
    App(APP_NAME, &img_app_drawpanel, true, use_status_bar, use_navigation_bar)
{
}

bool Drawpanel::run(void)
{
    const lv_area_t area = getVisualArea();
    const int width = lv_area_get_width(&area);
    const int height = lv_area_get_height(&area) - TOOLBAR_HEIGHT;
    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(BACKGROUND), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    _canvas = createCanvas(screen, width, height);
    ESP_UTILS_CHECK_NULL_RETURN(_canvas, false, "Create canvas buffer failed");
    lv_obj_set_pos(_canvas, area.x1, area.y1);
    lv_obj_remove_flag(_canvas, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(_canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(_canvas, LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(_canvas, canvas_event_cb, LV_EVENT_ALL, this);
    clearCanvas();
    createToolbar(area);
    return true;
}

bool Drawpanel::back(void)
{
    return notifyCoreClosed();
}

bool Drawpanel::close(void)
{
    _canvas = nullptr;
    _selected_swatch = nullptr;
    _selected_size = nullptr;
    _stroke_active = false;
    return true;
}

bool Drawpanel::init(void)
{
    return true;
}

bool Drawpanel::deinit(void)
{
    return true;
}

bool Drawpanel::pause(void)
{
    _stroke_active = false;
    return true;
}

bool Drawpanel::resume(void)
{
    return true;
}

void Drawpanel::createToolbar(const lv_area_t &area)
{
    // The lower 26 pixels stay free for the system's swipe-up gesture.
    auto *bar = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, lv_area_get_width(&area), TOOLBAR_HEIGHT);
    lv_obj_set_pos(bar, area.x1, area.y2 + 1 - TOOLBAR_HEIGHT);
    lv_obj_remove_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    for (int i = 0; i <= ERASER; ++i) {
        auto *swatch = i == RAINBOW ? createWheel(bar) : lv_obj_create(bar);
        if (!swatch) {
            continue;
        }
        if (i != RAINBOW) {
            lv_obj_remove_style_all(swatch);
            lv_obj_set_style_bg_color(swatch, i == ERASER ? lv_color_white() : lv_color_hex(COLORS[i]), 0);
            lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, 0);
        }
        const int width = i == ERASER ? 52 : SWATCH_SIZE;
        lv_obj_set_size(swatch, width, SWATCH_SIZE);
        lv_obj_set_pos(swatch, 44 + i * 56 - width / 2, 12);
        lv_obj_set_style_radius(swatch, i == ERASER ? 10 : LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_outline_color(swatch, lv_color_hex(ACCENT), LV_STATE_CHECKED);
        lv_obj_set_style_outline_pad(swatch, 3, 0);
        lv_obj_set_style_outline_width(swatch, 2, LV_STATE_CHECKED);
        lv_obj_add_flag(swatch, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_remove_flag(swatch, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_ext_click_area(swatch, 6);
        lv_obj_set_user_data(swatch, reinterpret_cast<void *>(static_cast<uintptr_t>(i)));
        lv_obj_add_event_cb(swatch, swatch_event_cb, LV_EVENT_CLICKED, this);
        if (i == ERASER) {
            auto *label = lv_label_create(swatch);
            lv_obj_set_style_text_font(label, &lv_font_montserrat_16, 0);
            lv_obj_set_style_text_color(label, lv_color_hex(BACKGROUND), 0);
            lv_label_set_text_static(label, "Erase");
            lv_obj_center(label);
        }
        if (i == _ink) {
            lv_obj_add_state(swatch, LV_STATE_CHECKED);
            _selected_swatch = swatch;
        }
    }

    for (int i = 0; i < int(std::size(RADII)); ++i) {
        auto *btn = control(bar, 19 + i * 56, 50, nullptr);
        auto *tip = lv_obj_create(btn);
        lv_obj_remove_style_all(tip);
        lv_obj_set_size(tip, 2 * RADII[i] + 1, 2 * RADII[i] + 1);
        lv_obj_set_style_bg_color(tip, RADII[i] == _radius ? lv_color_hex(BACKGROUND) : lv_color_white(), 0);
        lv_obj_set_style_bg_opa(tip, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(tip, LV_RADIUS_CIRCLE, 0);
        lv_obj_remove_flag(tip, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_center(tip);
        lv_obj_set_user_data(btn, reinterpret_cast<void *>(static_cast<uintptr_t>(RADII[i])));
        lv_obj_add_event_cb(btn, size_event_cb, LV_EVENT_CLICKED, this);
        if (RADII[i] == _radius) {
            lv_obj_add_state(btn, LV_STATE_CHECKED);
            _selected_size = btn;
        }
    }

    auto *mirror = control(bar, 192, 136, LV_SYMBOL_LEFT LV_SYMBOL_RIGHT "  Mirror");
    lv_obj_add_flag(mirror, LV_OBJ_FLAG_CHECKABLE);
    if (_mirror) {
        lv_obj_add_state(mirror, LV_STATE_CHECKED);
    }
    lv_obj_add_event_cb(mirror, [](lv_event_t *event) {
        auto *app = static_cast<Drawpanel *>(lv_event_get_user_data(event));
        app->_mirror = lv_obj_has_state(lv_event_get_current_target_obj(event), LV_STATE_CHECKED);
    }, LV_EVENT_VALUE_CHANGED, this);

    auto *clear = control(bar, 338, 124, LV_SYMBOL_TRASH "  Clear");
    lv_obj_set_style_text_color(clear, lv_color_hex(0xFFAD9E), 0);
    lv_obj_add_event_cb(clear, [](lv_event_t *event) {
        static_cast<Drawpanel *>(lv_event_get_user_data(event))->clearCanvas();
    }, LV_EVENT_CLICKED, this);
}

void Drawpanel::clearCanvas(void)
{
    _stroke_active = false;
    _hue = 0;
    lv_canvas_fill_bg(_canvas, lv_color_white(), LV_OPA_COVER);
}

void Drawpanel::drawSegment(const lv_point_t &from, const lv_point_t &to)
{
    // lv_canvas_finish_layer invalidates the entire canvas. Write the stroke
    // directly and submit small dirty rectangles along its path instead.
    auto *buf = lv_canvas_get_draw_buf(_canvas);
    lv_area_t bounds;
    lv_obj_get_coords(_canvas, &bounds);
    const int width = buf->header.w;
    const int height = buf->header.h;
    const int dx = to.x - from.x;
    const int dy = to.y - from.y;
    const int steps = std::max(std::abs(dx), std::abs(dy));
    const auto ink = _ink < RAINBOW ? lv_color_hex(COLORS[_ink]) : lv_color_white();
    uint16_t color = lv_color_to_u16(ink);
    lv_point_t start = from;

    // A tap produces one dot. Walk the dominant axis to avoid gaps when
    // QSPI transfers delay touch samples. Hue follows distance, not time.
    for (int i = steps ? 1 : 0; i <= steps; ++i) {
        const int x = steps ? from.x + dx * i / steps : from.x;
        const int y = steps ? from.y + dy * i / steps : from.y;
        if (_ink == RAINBOW) {
            color = lv_color_to_u16(lv_color_hsv_to_rgb(_hue, 85, 96));
            _hue = (_hue + 1) % 360;
        }
        stamp(buf, x, y, _radius, color);
        if (_mirror) {
            stamp(buf, width - 1 - x, y, _radius, color);
        }
        if (i % 48 != 0 && i != steps) {
            continue;
        }

        lv_area_t dirty = {
            std::max(0, std::min<int>(start.x, x) - _radius),
            std::max(0, std::min<int>(start.y, y) - _radius),
            std::min(width - 1, std::max<int>(start.x, x) + _radius),
            std::min(height - 1, std::max<int>(start.y, y) + _radius),
        };
        const auto invalidate = [&](lv_area_t rect) {
            lv_draw_buf_flush_cache(buf, &rect);
            lv_area_move(&rect, bounds.x1, bounds.y1);
            lv_obj_invalidate_area(_canvas, &rect);
        };
        invalidate(dirty);
        if (_mirror) {
            invalidate({width - 1 - dirty.x2, dirty.y1, width - 1 - dirty.x1, dirty.y2});
        }
        start = {x, y};
    }
}

void Drawpanel::canvas_event_cb(lv_event_t *event)
{
    auto *app = static_cast<Drawpanel *>(lv_event_get_user_data(event));
    const lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        app->_stroke_active = false;
        return;
    }
    if (code != LV_EVENT_PRESSED && code != LV_EVENT_PRESSING) {
        return;
    }

    auto *indev = lv_indev_active();
    if (!indev || app->_canvas != lv_event_get_current_target_obj(event)) {
        return;
    }
    lv_point_t point;
    lv_indev_get_point(indev, &point);
    lv_area_t coords;
    lv_obj_get_coords(app->_canvas, &coords);
    point.x -= coords.x1;
    point.y -= coords.y1;
    if (point.x < 0 || point.y < 0 || point.x >= lv_area_get_width(&coords) ||
            point.y >= lv_area_get_height(&coords)) {
        app->_stroke_active = false;
        return;
    }

    if (code == LV_EVENT_PRESSED || !app->_stroke_active) {
        app->drawSegment(point, point);
        app->_stroke_active = true;
    } else if (point.x != app->_last_point.x || point.y != app->_last_point.y) {
        app->drawSegment(app->_last_point, point);
    }
    app->_last_point = point;
}

void Drawpanel::swatch_event_cb(lv_event_t *event)
{
    auto *app = static_cast<Drawpanel *>(lv_event_get_user_data(event));
    auto *swatch = lv_event_get_current_target_obj(event);
    if (app->_selected_swatch) {
        lv_obj_remove_state(app->_selected_swatch, LV_STATE_CHECKED);
    }
    lv_obj_add_state(swatch, LV_STATE_CHECKED);
    app->_selected_swatch = swatch;
    app->_ink = reinterpret_cast<uintptr_t>(lv_obj_get_user_data(swatch));
}

void Drawpanel::size_event_cb(lv_event_t *event)
{
    auto *app = static_cast<Drawpanel *>(lv_event_get_user_data(event));
    auto *btn = lv_event_get_current_target_obj(event);
    lv_obj_remove_state(app->_selected_size, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(lv_obj_get_child(app->_selected_size, 0), lv_color_white(), 0);
    lv_obj_add_state(btn, LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(lv_obj_get_child(btn, 0), lv_color_hex(BACKGROUND), 0);
    app->_selected_size = btn;
    app->_radius = reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn));
}

} // namespace esp_brookesia::apps
