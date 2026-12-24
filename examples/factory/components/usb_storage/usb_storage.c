/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdatomic.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_attr.h"
#include "esp_board_manager.h"
#include "esp_board_manager_defs.h"
#include "esp_check.h"
#include "esp_lv_adapter.h"
#include "esp_private/usb_phy.h"
#include "esp_system.h"
#include "hal/usb_serial_jtag_hal.h"
#include "factory_io.h"
#include "dev_fs_fat.h"
#include "lvgl.h"
#include "storage_service.h"
#include "tusb.h"
#include "usb_msc.h"
#include "usb_storage.h"

#define MSC_ONCE 0x4d534331U
#define MSC_ACTIVE 0x4d534332U
static const char *TAG = "usb_storage";
static RTC_NOINIT_ATTR volatile uint32_t s_request;
static atomic_bool s_exit;
static lv_obj_t *s_status;
static lv_obj_t *s_hint;
static sdmmc_card_t s_card;

esp_err_t usb_storage_request(void)
{
    // A successful safe eject also prevents new leases from background apps.
    ESP_RETURN_ON_ERROR(storage_service_mount(), TAG, "No usable microSD card");
    ESP_RETURN_ON_ERROR(storage_service_safe_eject(), TAG, "Card in use");
    s_request = MSC_ONCE;
    esp_restart();
}

// Board Manager leaves the optional SD device uninitialised. Use only its
// pin configuration here. No VFS, FatFs mount or format runs in reader mode.
static esp_err_t start_card(void)
{
    dev_fs_fat_config_t *config = NULL;
    ESP_RETURN_ON_ERROR(esp_board_manager_get_device_config(ESP_BOARD_DEVICE_NAME_FS_SDCARD,
                        (void **)&config), TAG, "Missing microSD configuration");
    ESP_RETURN_ON_FALSE(config && !factory_sdcard, ESP_ERR_INVALID_STATE, TAG, "Card already mounted");
    const dev_fs_fat_sdmmc_sub_config_t *sd = &config->sub_cfg.sdmmc;
    ESP_RETURN_ON_FALSE(sd->bus_width == 1, ESP_ERR_NOT_SUPPORTED, TAG, "Expected 1-bit SDMMC");

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.slot = sd->slot;
    const sdmmc_slot_config_t slot = {
        .clk = sd->pins.clk, .cmd = sd->pins.cmd, .d0 = sd->pins.d0,
        .d1 = GPIO_NUM_NC, .d2 = GPIO_NUM_NC, .d3 = GPIO_NUM_NC, .d4 = GPIO_NUM_NC,
        .d5 = GPIO_NUM_NC, .d6 = GPIO_NUM_NC, .d7 = GPIO_NUM_NC,
        .cd = sd->pins.cd, .wp = sd->pins.wp,
        .width = sd->bus_width, .flags = sd->slot_flags,
    };
    ESP_RETURN_ON_ERROR(sdmmc_host_init(), TAG, "SDMMC init failed");
    esp_err_t err = sdmmc_host_init_slot(host.slot, &slot);
    if (err == ESP_OK) {
        err = sdmmc_card_init(&host, &s_card);
    }
    if (err == ESP_OK && (s_card.csd.sector_size != 512 || s_card.csd.capacity <= 0)) {
        err = ESP_ERR_NOT_SUPPORTED;
    }
    if (err != ESP_OK) {
        sdmmc_host_deinit();
    }
    return err;
}

static void exit_requested(lv_event_t *event)
{
    (void)event;
    atomic_store(&s_exit, true);
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int y, const char *text)
{
    lv_obj_t *obj = lv_label_create(parent);
    lv_obj_set_width(obj, 412);
    lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_label_set_text(obj, text);
    lv_obj_align(obj, LV_ALIGN_TOP_MID, 0, y);
    return obj;
}

static esp_err_t show_screen(void)
{
    ESP_RETURN_ON_ERROR(esp_lv_adapter_lock(-1), TAG, "Cannot lock display");
    lv_obj_t *screen = lv_screen_active();
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x080D13), 0);
    label(screen, &lv_font_montserrat_22, 0x54D9C0, 54, LV_SYMBOL_USB "   USB STORAGE");
    s_status = label(screen, &lv_font_montserrat_30, 0xFFFFFF, 138, "Checking microSD...");
    s_hint = label(screen, &lv_font_montserrat_20, 0xB5C7D3, 216,
                   "Eject the drive on your computer\nbefore returning to the desktop.");

    lv_obj_t *button = lv_button_create(screen);
    lv_obj_set_size(button, 350, 68);
    lv_obj_align(button, LV_ALIGN_BOTTOM_MID, 0, -56);
    lv_obj_set_style_radius(button, 20, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x145C58), 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_add_event_cb(button, exit_requested, LV_EVENT_LONG_PRESSED, NULL);
    lv_obj_t *text = lv_label_create(button);
    lv_label_set_text(text, LV_SYMBOL_HOME "   Hold to return");
    lv_obj_set_style_text_font(text, &lv_font_montserrat_22, 0);
    lv_obj_center(text);

    lv_refr_now(NULL);
    esp_lv_adapter_unlock();
    return factory_display_brightness_set(45);
}

static void update_screen(const char *status, const char *hint)
{
    if (esp_lv_adapter_lock(-1) == ESP_OK) {
        lv_label_set_text(s_status, status);
        lv_label_set_text(s_hint, hint);
        esp_lv_adapter_unlock();
    }
}

static void reader_loop(void)
{
    static const char *const status[] = {
        [MSC_WAITING] = "Waiting for USB",
        [MSC_CONNECTED] = "microSD connected",
        [MSC_EJECTED] = "Drive ejected",
        [MSC_IO_ERROR] = "Card error",
    };
    static const char *const hints[] = {
        [MSC_WAITING] = "Connect the board to your computer\nwith a USB data cable.",
        [MSC_CONNECTED] = "Eject the drive on your computer\nbefore returning to the desktop.",
        [MSC_EJECTED] = "You can now return to the desktop.",
        [MSC_IO_ERROR] = "Eject the drive on your computer.\nCheck the card before trying again.",
    };
    bool confirm = false;
    bool busy = false;
    int previous = -1;
    for (;;) {
        // Run TinyUSB on the main task. Never tear down another task in the
        // middle of a sector transfer, even when the user holds the button.
        tud_task_ext(50, false);
        const int current = msc_status();
        const bool idle = msc_idle();
        if (current != previous || (confirm && !idle) || (busy && idle)) {
            update_screen(status[current], hints[current]);
            previous = current;
            confirm = false;
            busy = false;
        }
        if (atomic_exchange(&s_exit, false)) {
            if (current == MSC_EJECTED || (idle && (current == MSC_WAITING || confirm))) {
                break;
            }
            // Some hosts unmount without issuing SCSI START STOP UNIT. Ask
            // for an explicit confirmation and cancel it on any further I/O.
            confirm = idle;
            busy = !idle;
            update_screen(idle ? "Drive safely ejected?" : "Transfer in progress",
                          "Eject the drive on your computer,\nthen hold the button again.");
        }
    }
}

static void show_failure(const char *message)
{
    update_screen(message, "Return to the desktop and try again.");
    while (!atomic_load(&s_exit)) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

bool usb_storage_boot(void)
{
    const bool requested = esp_reset_reason() == ESP_RST_SW && s_request == MSC_ONCE;
    if (s_request == MSC_ACTIVE) {
        // A watchdog or reset interrupted the previous session before cleanup.
        usb_serial_jtag_hal_phy_set_external(NULL, false);
    }
    s_request = 0;
    if (!requested) {
        return false;
    }
    if (show_screen() != ESP_OK) {
        esp_restart();
    }
    if (start_card() != ESP_OK) {
        show_failure("microSD unavailable");
        esp_restart();
    }
    msc_set_card(&s_card);

    // Only now detach the console. The S3 uses the same internal PHY for
    // USB Serial/JTAG and full-speed USB OTG on the board's single USB port.
    s_request = MSC_ACTIVE;
    usb_serial_jtag_ll_phy_enable_pad(false);
    vTaskDelay(pdMS_TO_TICKS(120));
    const usb_phy_config_t cfg = {
        .controller = USB_PHY_CTRL_OTG,
        .target = USB_PHY_TARGET_INT,
        .otg_mode = USB_OTG_MODE_DEVICE,
        .otg_speed = USB_PHY_SPEED_FULL,
    };
    const tusb_rhport_init_t device = {.role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL};
    usb_phy_handle_t phy = NULL;
    bool started = usb_new_phy(&cfg, &phy) == ESP_OK && tusb_init(0, &device);
    if (started) {
        reader_loop();
        tud_disconnect();
        tusb_deinit(0);
    }
    if (phy) {
        usb_del_phy(phy);
    }
    sdmmc_host_deinit();
    vTaskDelay(pdMS_TO_TICKS(120));
    // The mux lives in the RTC domain and can survive a software reset.
    usb_serial_jtag_hal_phy_set_external(NULL, false);
    s_request = 0;
    if (!started) {
        show_failure("USB unavailable");
    }
    esp_restart();
}
