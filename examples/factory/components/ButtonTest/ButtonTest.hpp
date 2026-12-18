/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once

#include <array>
#include <cstdint>

#include "driver/gpio.h"
#include "lvgl.h"
#include "systems/phone/esp_brookesia_phone_app.hpp"

namespace esp_brookesia::apps {

class ButtonTest final : public systems::phone::App {
public:
    static ButtonTest *requestInstance();
    ~ButtonTest() override;

    using systems::phone::App::endRecordResource;
    using systems::phone::App::startRecordResource;

protected:
    ButtonTest();

    bool init() override;
    bool deinit() override;
    bool run() override;
    bool back() override;
    bool close() override;
    bool pause() override;
    bool resume() override;

private:
    enum class Phase : uint8_t { WAIT_IDLE, WAIT_PRESS, WAIT_RELEASE, PASSED };

    struct Button {
        const char *name;
        gpio_num_t pin;
        bool active_high;

        bool available = false;
        int candidate = -1;
        int samples = 0;
        int level = -1;
        Phase phase = Phase::WAIT_IDLE;

        lv_obj_t *raw = nullptr;
        lv_obj_t *state = nullptr;
        lv_obj_t *result = nullptr;
    };

    static ButtonTest *_instance;
    static void sampleTimer(lv_timer_t *timer);
    void createRow(lv_obj_t *screen, Button &button, int width, int top, int height);
    void sampleButtons();
    void updateRow(Button &button);
    void updateCount();

    std::array<Button, 3> _buttons = {{
        {"IO18", GPIO_NUM_18, false},
        {"PWR", GPIO_NUM_16, true},
        {"BOOT", GPIO_NUM_0, false},
    }};
    lv_obj_t *_summary = nullptr;
    lv_timer_t *_timer = nullptr;
};

} // namespace esp_brookesia::apps
