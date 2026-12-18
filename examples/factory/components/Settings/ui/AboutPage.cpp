#include "AboutPage.hpp"
#include "SettingsUI.hpp"
#include <cstdio>
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "../Settings.hpp"

#define ESP_UTILS_LOG_TAG "BS:AboutPage"
#include "esp_lib_utils.h"

LV_IMG_DECLARE(logo);

namespace esp_brookesia::apps
{
    AboutPage *AboutPage::_instance = nullptr;

    AboutPage *AboutPage::requestInstance(bool use_status_bar, bool use_navigation_bar)
    {
        if (_instance == nullptr)
        {
            _instance = new AboutPage(use_status_bar, use_navigation_bar);
        }
        return _instance;
    }

    AboutPage::AboutPage(bool use_status_bar, bool use_navigation_bar)
        : App("About", nullptr, true, use_status_bar, use_navigation_bar),
          page_root(nullptr), label(nullptr), list1(nullptr)
    {
    }

    AboutPage::~AboutPage()
    {
    }

    bool AboutPage::run()
    {
        ESP_UTILS_LOGD("AboutPage Run");
        lv_obj_clean(lv_scr_act());

        page_root = settings_ui::create_page(lv_scr_act());
        settings_ui::create_header(page_root, "About", [](lv_event_t *e) {
            (void)e;
            lv_async_call([](void *param) {
                (void)param;
                Settings::requestInstance()->showRootPage();
            }, nullptr);
        });

        settings_ui::init_list_styles(style_list, style_list_btn, style_list_text, style_list_btn_pressed);
        list1 = settings_ui::create_content_list(page_root);
        lv_obj_add_style(list1, &style_list, LV_PART_MAIN);

        // Fit the normal build details in one view. Long release tags can wrap
        // onto a second line without clipping the value or covering the next row.
        lv_style_set_height(&style_list_btn, LV_SIZE_CONTENT);
        lv_style_set_pad_ver(&style_list_btn, 8);
        lv_style_set_text_font(&style_list_btn, &lv_font_montserrat_20);
        auto add_detail = [this](const char *name, const char *value, const void *icon = nullptr) {
            lv_obj_t *row = lv_list_add_button(list1, icon, nullptr);
            lv_obj_add_style(row, &style_list_btn, LV_PART_MAIN);
            lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            if (name != nullptr) {
                lv_obj_t *caption = lv_label_create(row);
                lv_label_set_text(caption, name);
                lv_obj_set_style_text_color(caption, lv_color_hex(settings_ui::COLOR_SECONDARY_TEXT), LV_PART_MAIN);
            }
            lv_obj_t *text = lv_label_create(row);
            lv_obj_set_flex_grow(text, 1);
            lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_WRAP);
            lv_obj_set_style_text_align(text, name ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
            lv_label_set_text(text, value);
        };

        add_detail(nullptr, "Waveshare\nESP32-S3-Touch-AMOLED-2.16", &logo);
        const esp_app_desc_t *app = esp_app_get_description();
        add_detail("Firmware", app->version);
        if (app->date[0] != '\0') {
            add_detail("Built", app->date);
        }

        esp_chip_info_t chip = {};
        esp_chip_info(&chip);
        char text[48];
        std::snprintf(text, sizeof(text), "ESP32-S3 v%d.%d", chip.revision / 100, chip.revision % 100);
        add_detail("Chip", text);

        uint32_t flash_bytes = 0;
        char flash[16] = "--";
        if (esp_flash_get_physical_size(esp_flash_default_chip, &flash_bytes) == ESP_OK) {
            std::snprintf(flash, sizeof(flash), "%u MB", static_cast<unsigned>(flash_bytes >> 20));
        }
        std::snprintf(text, sizeof(text), "%s / %u MB", flash, static_cast<unsigned>(esp_psram_get_size() >> 20));
        add_detail("Flash / PSRAM", text);
        add_detail("ESP-IDF", app->idf_ver);
        add_detail("Interface", "ESP-Brookesia");
        return true;
    }

    bool AboutPage::back()
    {
        ESP_UTILS_LOGD("AboutPage Back");
        Settings::requestInstance()->showRootPage();
        return true;
    }

    bool AboutPage::close()
    {
        ESP_UTILS_LOGD("AboutPage Close");
        if (page_root != nullptr)
        {
            lv_obj_del(page_root);
            page_root = nullptr;
            label = nullptr;
            list1 = nullptr;
            settings_ui::reset_list_styles(style_list, style_list_btn, style_list_text, style_list_btn_pressed);
        }
        return true;
    }

} // namespace esp_brookesia::apps
