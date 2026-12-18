/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ButtonTest.hpp"


#include "esp_brookesia.hpp"
#include "esp_err.h"
#include "esp_lib_utils.h"

#ifdef ESP_UTILS_LOG_TAG
#undef ESP_UTILS_LOG_TAG
#endif
#define ESP_UTILS_LOG_TAG "BS:ButtonTest"

LV_IMG_DECLARE(img_app_button_test);

namespace esp_brookesia::apps {

namespace {

constexpr char APP_NAME[] = "Buttons";
constexpr uint32_t COLOR_CARD = 0x171D26;
constexpr uint32_t COLOR_TEXT = 0xF4F7FF;
constexpr uint32_t COLOR_MUTED = 0xAAB8D1;
constexpr uint32_t COLOR_RELEASED = 0x34435D;
constexpr uint32_t COLOR_PRESSED = 0x0A7865;
constexpr uint32_t COLOR_ERROR = 0xAE3345;
constexpr uint32_t COLOR_PASS = 0x66E0B5;
constexpr uint32_t COLOR_WARNING = 0xF3BA63;
constexpr int MARGIN = 20;
constexpr int ROW_TOP = 96;
constexpr int ROW_GAP = 10;
constexpr int FOOTER_HEIGHT = 86;
constexpr int SAMPLE_PERIOD_MS = 20;
constexpr int REQUIRED_STABLE_SAMPLES = 3;

lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *font, uint32_t color)
{
    auto *obj = lv_label_create(parent);
    lv_label_set_text(obj, text);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    return obj;
}

} // namespace

ButtonTest *ButtonTest::_instance = nullptr;

ButtonTest *ButtonTest::requestInstance()
{
    if (_instance == nullptr) {
        _instance = new ButtonTest();
    }
    return _instance;
}

ButtonTest::ButtonTest()
    : App(APP_NAME, &img_app_button_test, true, false, false)
{
}

ButtonTest::~ButtonTest()
{
    close();
}

bool ButtonTest::init()
{
    return true;
}

bool ButtonTest::deinit()
{
    return close();
}

bool ButtonTest::run()
{
    const auto area = getVisualArea();
    const int width = lv_area_get_width(&area);
    const int height = lv_area_get_height(&area);
    ESP_UTILS_CHECK_FALSE_RETURN(width >= 400 && height >= 400, false, "Visual area is too small");
    ESP_UTILS_CHECK_FALSE_RETURN(!_timer, false, "Button test already running");

    auto *screen = lv_screen_active();
    ESP_UTILS_CHECK_NULL_RETURN(screen, false, "No active screen");
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_style_border_width(screen, 0, 0);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    auto *title = label(screen, APP_NAME, &lv_font_montserrat_28, COLOR_TEXT);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, MARGIN, 20);
    _summary = label(screen, "", &lv_font_montserrat_18, COLOR_MUTED);
    lv_obj_align(_summary, LV_ALIGN_TOP_RIGHT, -MARGIN, 27);
    auto *hint = label(screen, "Press and release each button once.", &lv_font_montserrat_18, COLOR_MUTED);
    lv_obj_align(hint, LV_ALIGN_TOP_LEFT, MARGIN, 60);

    const int rows = static_cast<int>(_buttons.size());
    const int row_height = (height - ROW_TOP - FOOTER_HEIGHT - (rows - 1) * ROW_GAP) / rows;
    int top = ROW_TOP;
    for (auto &button : _buttons) {
        // R18 and R9 pull IO18 and BOOT high. T1 inverts PWRON onto SYS_OUT,
        // pulled high by R8. Only enable the input buffers; leave the pin mux,
        // pulls, interrupt configuration and the AXP2101 power key intact.
        button.available = gpio_input_enable(button.pin) == ESP_OK;
        button.phase = Phase::WAIT_IDLE;
        button.candidate = button.level = -1;
        button.samples = 0;
        createRow(screen, button, width - 2 * MARGIN, top, row_height);
        top += row_height + ROW_GAP;
    }
    updateCount();

    auto *warning = label(screen, "Press PWR briefly.\nHolding it can turn the board off.",
                          &lv_font_montserrat_16, COLOR_WARNING);
    lv_obj_set_style_text_align(warning, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(warning, LV_ALIGN_BOTTOM_MID, 0, -28);

    // GPIO reads are non-blocking. Sample on the LVGL thread so the timer and
    // all row objects share one lifetime, including when an app is suspended.
    _timer = lv_timer_create(sampleTimer, SAMPLE_PERIOD_MS, this);
    return _timer != nullptr;
}

bool ButtonTest::back()
{
    return notifyCoreClosed();
}

bool ButtonTest::close()
{
    if (_timer) {
        lv_timer_delete(_timer);
        _timer = nullptr;
    }
    // Brookesia owns the screen and its children.
    _summary = nullptr;
    for (auto &button : _buttons) {
        button.raw = button.state = button.result = nullptr;
    }
    return true;
}

bool ButtonTest::pause()
{
    if (_timer) {
        lv_timer_pause(_timer);
    }
    return true;
}

bool ButtonTest::resume()
{
    if (_timer) {
        // A partial press before suspension must not count as a full test.
        for (auto &button : _buttons) {
            if (button.phase != Phase::PASSED) {
                button.phase = Phase::WAIT_IDLE;
            }
            button.candidate = button.level = -1;
            button.samples = 0;
        }
        lv_timer_reset(_timer);
        lv_timer_resume(_timer);
    }
    return true;
}

void ButtonTest::createRow(lv_obj_t *screen, Button &button, int width, int top, int height)
{
    auto *card = lv_obj_create(screen);
    lv_obj_remove_style_all(card);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(card, width, height);
    lv_obj_align(card, LV_ALIGN_TOP_MID, 0, top);
    lv_obj_set_style_radius(card, 18, 0);
    lv_obj_set_style_bg_color(card, lv_color_hex(COLOR_CARD), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);

    auto *name = label(card, button.name, &lv_font_montserrat_22, COLOR_TEXT);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 16, -12);
    button.raw = label(card, "", &lv_font_montserrat_14, COLOR_MUTED);
    lv_obj_align(button.raw, LV_ALIGN_LEFT_MID, 16, 14);

    button.state = label(card, "", &lv_font_montserrat_16, COLOR_TEXT);
    lv_obj_set_width(button.state, 110);
    lv_obj_set_style_text_align(button.state, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_ver(button.state, 9, 0);
    lv_obj_set_style_radius(button.state, 12, 0);
    lv_obj_set_style_bg_opa(button.state, LV_OPA_COVER, 0);
    lv_obj_align(button.state, LV_ALIGN_CENTER, 10, 0);

    button.result = label(card, "", &lv_font_montserrat_18, COLOR_MUTED);
    lv_obj_align(button.result, LV_ALIGN_RIGHT_MID, -16, 0);
    updateRow(button);
}

void ButtonTest::sampleTimer(lv_timer_t *timer)
{
    static_cast<ButtonTest *>(lv_timer_get_user_data(timer))->sampleButtons();
}

void ButtonTest::sampleButtons()
{
    for (auto &button : _buttons) {
        if (!button.available) {
            continue;
        }
        const int level = gpio_get_level(button.pin);
        if (level != button.candidate) {
            button.candidate = level;
            button.samples = 0;
        }
        if (level == button.level || ++button.samples < REQUIRED_STABLE_SAMPLES) {
            continue;
        }
        button.level = level;
        ESP_UTILS_LOGI("%s GPIO%d level changed: %d", button.name, static_cast<int>(button.pin), level);

        // A stuck contact or a button held when the app opens cannot pass.
        const bool pressed = level == static_cast<int>(button.active_high);
        if (button.phase == Phase::WAIT_IDLE && !pressed) {
            button.phase = Phase::WAIT_PRESS;
        } else if (button.phase == Phase::WAIT_PRESS && pressed) {
            button.phase = Phase::WAIT_RELEASE;
        } else if (button.phase == Phase::WAIT_RELEASE && !pressed) {
            button.phase = Phase::PASSED;
            updateCount();
        }
        updateRow(button);
    }
}

void ButtonTest::updateRow(Button &button)
{
    const bool pressed = button.level == static_cast<int>(button.active_high);
    const bool passed = button.phase == Phase::PASSED;
    const char *level = button.level < 0 ? "--" : (button.level ? "High" : "Low");
    lv_label_set_text_fmt(button.raw, "GPIO%d  %s", static_cast<int>(button.pin), level);
    const char *state = !button.available ? "Error" : button.level < 0 ? "Checking" :
                        pressed ? "Pressed" : "Released";
    lv_label_set_text(button.state, state);
    const uint32_t color = !button.available ? COLOR_ERROR : pressed ? COLOR_PRESSED : COLOR_RELEASED;
    lv_obj_set_style_bg_color(button.state, lv_color_hex(color), 0);
    lv_label_set_text(button.result, !button.available ? "Failed" : passed ? "Passed" : "Waiting");
    lv_obj_set_style_text_color(button.result, lv_color_hex(passed ? COLOR_PASS : COLOR_MUTED), 0);
}

void ButtonTest::updateCount()
{
    int passed = 0;
    for (const auto &button : _buttons) {
        passed += button.phase == Phase::PASSED;
    }
    const int total = static_cast<int>(_buttons.size());
    lv_label_set_text_fmt(_summary, "%d / %d passed", passed, total);
    lv_obj_set_style_text_color(_summary, lv_color_hex(passed == total ? COLOR_PASS : COLOR_MUTED), 0);
}

} // namespace esp_brookesia::apps
