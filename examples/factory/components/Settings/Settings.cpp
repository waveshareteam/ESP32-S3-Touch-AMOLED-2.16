/*
 * SPDX-FileCopyrightText: 2023-2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "Settings.hpp"
#include "ui/SettingsUI.hpp"
#include "system_status.hpp"
#include "lvgl.h"
#include "esp_brookesia.hpp"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_sntp.h"
#include "esp_wifi.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>
#ifdef ESP_UTILS_LOG_TAG
#undef ESP_UTILS_LOG_TAG
#endif
#define ESP_UTILS_LOG_TAG "BS:Settings"
#include "esp_lib_utils.h"

// Settings page icons.
LV_IMG_DECLARE(WIFI);
LV_IMG_DECLARE(sound);
LV_IMG_DECLARE(info);
LV_IMG_DECLARE(backlights);
LV_IMG_DECLARE(battery);
LV_IMG_DECLARE(img_app_settings);

namespace esp_brookesia::apps
{
    static bool s_time_sync_started = false;
    static bool s_time_synced = false;
    static std::atomic_bool s_wlan_start_requested{false};
    static std::atomic_bool s_wlan_return_pending{false};
    static std::atomic_int s_wlan_return_app{-1};

    static void time_sync_notification_cb(struct timeval *tv)
    {
        (void)tv;
        setenv("TZ", "CST-8", 1);
        tzset();
        s_time_synced = true;
        ESP_UTILS_LOGI("SNTP time synced, timezone CST-8 applied");
    }

    static void start_time_sync_once()
    {
        if (s_time_sync_started || esp_sntp_enabled()) {
            return;
        }

        // Start SNTP only after the network stack has obtained an address.
        // This avoids retries while Wi-Fi is still connecting.
        esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
        esp_sntp_setservername(0, "ntp.aliyun.com");
        esp_sntp_set_time_sync_notification_cb(time_sync_notification_cb);
        esp_sntp_init();
        s_time_sync_started = true;
        ESP_UTILS_LOGI("SNTP time sync started");
    }

    static void wifi_time_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
    {
        (void)arg;
        (void)event_data;

        if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
            start_time_sync_once();
            // This callback runs outside LVGL.  It only records completion;
            // the Settings timer performs the navigation on LVGL's owner.
            if (s_wlan_return_app.load() >= 0) {
                s_wlan_return_pending.store(true);
            }
        }
    }

    Settings *Settings::_instance = nullptr;

    Settings *Settings::requestInstance(bool use_status_bar, bool use_navigation_bar)
    {
        if (_instance == nullptr)
        {
            _instance = new Settings(use_status_bar, use_navigation_bar);
        }
        return _instance;
    }

    Settings::Settings(bool use_status_bar, bool use_navigation_bar)
        : App("Settings", &img_app_settings, true, use_status_bar, use_navigation_bar),
          page_root(nullptr), active_page(ActivePage::None)
    {
    }

    Settings::~Settings()
    {
    }

    bool Settings::openWlan(int return_app_id)
    {
        Settings *settings = requestInstance();
        systems::base::Context *context = settings->getSystemContext();
        if (return_app_id < systems::base::App::APP_ID_MIN || context == nullptr) {
            return false;
        }

        s_wlan_return_pending.store(false);
        s_wlan_return_app.store(return_app_id);
        s_wlan_start_requested.store(true);
        const systems::base::Context::AppEventData event = {
            .id = settings->getId(),
            .type = systems::base::Context::AppEventType::START,
            .data = nullptr,
        };
        if (!context->sendAppEvent(&event)) {
            cancelWlan(return_app_id);
            return false;
        }
        return true;
    }

    void Settings::cancelWlan(int return_app_id)
    {
        const int requester = s_wlan_return_app.load();
        if (return_app_id >= systems::base::App::APP_ID_MIN && requester != return_app_id) {
            return;
        }
        s_wlan_start_requested.store(false);
        s_wlan_return_pending.store(false);
        s_wlan_return_app.store(-1);
        if (_instance != nullptr) {
            _instance->wlan_redirect_active = false;
        }
    }

    void Settings::create_settings_ui()
    {
        destroy_settings_ui();
        lv_obj_clean(lv_scr_act());

        page_root = settings_ui::create_page(lv_screen_active());
        settings_ui::create_header(page_root, "Settings");

        int index = 0;
        auto add = [&](ActivePage page, const void *icon, const char *title, const char *summary,
                       lv_obj_t **value = nullptr) {
            lv_obj_t *card = settings_ui::add_home_card(page_root, index++, icon, title, summary, value);
            lv_obj_set_user_data(card, reinterpret_cast<void *>(static_cast<uintptr_t>(page)));
            lv_obj_add_event_cb(card, event_handler_cb, LV_EVENT_CLICKED, this);
        };
        add(ActivePage::Wlan, &WIFI, "WLAN", "--", &wifi_value);
        add(ActivePage::Sound, &sound, "Sound", "--", &sound_value);
        add(ActivePage::Display, &backlights, "Display", "--", &display_value);
        add(ActivePage::Power, &battery, "Power", "--", &power_value);
        add(ActivePage::Storage, LV_SYMBOL_SD_CARD, "Storage", "microSD card");
        add(ActivePage::About, &info, "About", "ESP32-S3");
        refresh_summaries();
    }

    void Settings::refresh_summaries()
    {
        last_refresh = lv_tick_get();
        auto update = [](lv_obj_t *label, const char *text) {
            if (strcmp(lv_label_get_text(label), text) != 0) {
                lv_label_set_text(label, text);
            }
        };
        char text[32];
        snprintf(text, sizeof(text), "%d%% volume", session_codec_volume_get());
        update(sound_value, text);
        snprintf(text, sizeof(text), "%d%% brightness", factory_display_brightness_get());
        update(display_value, text);

        brookesia::system_status::Snapshot status = {};
        if (!brookesia::system_status::get_snapshot(status)) {
            update(wifi_value, "Unavailable");
            update(power_value, "Unavailable");
            return;
        }
        update(wifi_value, !status.wifi_enabled ? "Off" : status.wifi_connected ? "Connected" : "Disconnected");
        if (!status.battery_valid) {
            update(power_value, "Measuring...");
        } else if (!status.battery_present) {
            update(power_value, "No battery");
        } else {
            snprintf(text, sizeof(text), "%d%% %s", status.battery_percent, status.charging ? "charging" : "battery");
            update(power_value, text);
        }
    }

    void Settings::destroy_settings_ui()
    {
        if (page_root != nullptr) {
            lv_async_call_cancel(open_page_async_cb, this);
            pending_page = ActivePage::None;
            lv_obj_delete(page_root);
            page_root = nullptr;
            wifi_value = sound_value = display_value = power_value = nullptr;
        }
    }

    void Settings::event_handler_cb(lv_event_t *event)
    {
        auto *self = static_cast<Settings *>(lv_event_get_user_data(event));
        if (self->pending_page != ActivePage::None) {
            return;
        }
        const auto id = reinterpret_cast<uintptr_t>(lv_obj_get_user_data(lv_event_get_current_target_obj(event)));
        self->pending_page = static_cast<ActivePage>(id);
        if (lv_async_call(open_page_async_cb, self) != LV_RESULT_OK) {
            self->pending_page = ActivePage::None;
        }
    }

    void Settings::open_page_async_cb(void *user_data)
    {
        auto *self = static_cast<Settings *>(user_data);
        if (self->page_root && lv_obj_get_screen(self->page_root) == lv_screen_active()) {
            self->open_page(self->pending_page);
        }
        self->pending_page = ActivePage::None;
    }

    void Settings::open_page(ActivePage page)
    {
        destroy_settings_ui();
        active_page = page;
        switch (page) {
        case ActivePage::Wlan:
            WlanPage::requestInstance(false, false)->run();
            break;
        case ActivePage::Sound:
            SoundPage::requestInstance(false, false)->run();
            break;
        case ActivePage::Display:
            DisplayPage::requestInstance(false, false)->run();
            break;
        case ActivePage::Power:
            PowerPage::requestInstance(false, false)->run();
            break;
        case ActivePage::Storage:
            StoragePage::requestInstance(false, false)->run();
            break;
        case ActivePage::About:
            AboutPage::requestInstance(false, false)->run();
            break;
        case ActivePage::None:
            create_settings_ui();
            break;
        }
    }

    void Settings::close_active_page()
    {
        switch (active_page)
        {
        case ActivePage::Wlan:
            WlanPage::requestInstance(false, false)->close();
            break;
        case ActivePage::Sound:
            SoundPage::requestInstance(false, false)->close();
            break;
        case ActivePage::Display:
            DisplayPage::requestInstance(false, false)->close();
            break;
        case ActivePage::Power:
            PowerPage::requestInstance(false, false)->close();
            break;
        case ActivePage::Storage:
            StoragePage::requestInstance(false, false)->close();
            break;
        case ActivePage::About:
            AboutPage::requestInstance(false, false)->close();
            break;
        case ActivePage::None:
        default:
            break;
        }
        active_page = ActivePage::None;
    }

    void Settings::showRootPage()
    {
        if (active_page == ActivePage::Wlan && wlan_redirect_active) {
            cancelWlan();
        }
        close_active_page();
        create_settings_ui();
    }

    bool Settings::run(void)
    {
        ESP_UTILS_LOGD("Run");
        active_page = ActivePage::None;
        if (page_root == nullptr)
        {
            create_settings_ui();
        }
        consumeWlanStartRequest();
        ensureWlanRedirectTimer();
        return true;
    }

    bool Settings::back(void)
    {
        ESP_UTILS_LOGD("Back");
        if (active_page == ActivePage::Wlan) {
            return WlanPage::requestInstance()->back();
        }
        if (active_page == ActivePage::Storage) {
            return StoragePage::requestInstance()->back();
        }
        if (active_page != ActivePage::None)
        {
            showRootPage();
            return true;
        }
        return notifyCoreClosed();
    }

    bool Settings::close(void)
    {
        ESP_UTILS_LOGD("Close");
        cancelWlan();
        if (wlan_redirect_timer != nullptr) {
            lv_timer_delete(wlan_redirect_timer);
            wlan_redirect_timer = nullptr;
        }
        close_active_page();
        destroy_settings_ui();
        return true;
    }

    bool Settings::init()
    {
        ESP_UTILS_LOGD("Init");
        return initWifi() == ESP_OK;
    }

    bool Settings::deinit()
    {
        ESP_UTILS_LOGD("Deinit");
        return true;
    }

    bool Settings::pause()
    {
        ESP_UTILS_LOGD("Pause");
        // A user left the Settings flow, so an old network completion may not
        // take over the app they opened next.
        if (wlan_redirect_active) {
            cancelWlan();
        }
        return true;
    }

    bool Settings::resume()
    {
        ESP_UTILS_LOGD("Resume");
        consumeWlanStartRequest();
        ensureWlanRedirectTimer();
        return true;
    }

    void Settings::consumeWlanStartRequest()
    {
        if (!s_wlan_start_requested.exchange(false)) {
            return;
        }
        wlan_redirect_active = true;
        // A paused Settings instance can still show any old child page.
        // Replace it before opening WLAN for this distinct requester session.
        if (active_page != ActivePage::None) {
            close_active_page();
        }
        open_page(ActivePage::Wlan);
    }

    void Settings::ensureWlanRedirectTimer()
    {
        if (wlan_redirect_timer == nullptr) {
            wlan_redirect_timer = lv_timer_create(wlanRedirectTimerCallback, 100, this);
        }
    }

    void Settings::wlanRedirectTimerCallback(lv_timer_t *timer)
    {
        auto *settings = static_cast<Settings *>(lv_timer_get_user_data(timer));
        if (settings != nullptr) {
            if (settings->page_root && lv_tick_elaps(settings->last_refresh) >= 1000 &&
                    lv_obj_get_screen(settings->page_root) == lv_screen_active()) {
                settings->refresh_summaries();
            }
            settings->processWlanRedirect();
        }
    }

    void Settings::processWlanRedirect()
    {
        if (!wlan_redirect_active || !s_wlan_return_pending.exchange(false)) {
            return;
        }
        systems::base::Context *context = getSystemContext();
        if (context == nullptr || context->getManager().getActiveApp() != this ||
                active_page != ActivePage::Wlan) {
            cancelWlan();
            return;
        }
        const int return_app_id = s_wlan_return_app.exchange(-1);
        wlan_redirect_active = false;
        if (return_app_id < systems::base::App::APP_ID_MIN) {
            return;
        }
        const systems::base::Context::AppEventData event = {
            .id = return_app_id,
            .type = systems::base::Context::AppEventType::START,
            .data = nullptr,
        };
        (void)context->sendAppEvent(&event);
    }

    esp_err_t Settings::initWifi()
    {
        static bool netif_initialized = false;
        static bool event_loop_initialized = false;
        static bool wifi_initialized = false;
        static bool time_event_handler_registered = false;
        static esp_netif_t *sta_netif = nullptr;

        if (!netif_initialized) {
            esp_err_t ret = esp_netif_init();
            if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
                ESP_UTILS_LOGE("esp_netif_init failed: %s", esp_err_to_name(ret));
                return ret;
            }
            netif_initialized = true;
        }

        if (!event_loop_initialized) {
            esp_err_t ret = esp_event_loop_create_default();
            if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
                ESP_UTILS_LOGE("esp_event_loop_create_default failed: %s", esp_err_to_name(ret));
                return ret;
            }
            event_loop_initialized = true;
        }

        if (!sta_netif) {
            sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
            if (!sta_netif) {
                sta_netif = esp_netif_create_default_wifi_sta();
            }
            if (!sta_netif) {
                ESP_UTILS_LOGE("esp_netif_create_default_wifi_sta failed");
                return ESP_FAIL;
            }
        }

        if (!wifi_initialized) {
            wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
            esp_err_t ret = esp_wifi_init(&cfg);
            if (ret != ESP_OK && ret != ESP_ERR_WIFI_INIT_STATE) {
                ESP_UTILS_LOGE("esp_wifi_init failed: %s", esp_err_to_name(ret));
                return ret;
            }
            wifi_initialized = true;
        }

        if (!time_event_handler_registered) {
            esp_err_t ret = esp_event_handler_register(
                IP_EVENT,
                IP_EVENT_STA_GOT_IP,
                &wifi_time_event_handler,
                nullptr);
            if (ret != ESP_OK) {
                ESP_UTILS_LOGE("Register time sync event handler failed: %s", esp_err_to_name(ret));
                return ret;
            }
            time_event_handler_registered = true;
        }

        esp_err_t ret = esp_wifi_set_mode(WIFI_MODE_STA);
        if (ret != ESP_OK) {
            ESP_UTILS_LOGW("esp_wifi_set_mode returned: %s", esp_err_to_name(ret));
        }

        return ESP_OK;
    }
} // namespace esp_brookesia::apps
