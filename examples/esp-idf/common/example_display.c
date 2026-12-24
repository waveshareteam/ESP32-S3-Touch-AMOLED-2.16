#include "example_display.h"
#include "dev_display_lcd.h"
#include "dev_lcd_touch.h"
#include "esp_board_device.h"
#include "esp_board_entry.h"
#include "esp_board_manager.h"
#include "esp_board_manager_defs.h"
#include "esp_check.h"

static const char *TAG = "example_display";

// CO5300 updates start on even pixels and end on odd pixels.
static void align_area(lv_event_t *event)
{
    lv_area_t *area = lv_event_get_param(event);
    area->x1 &= ~1;
    area->y1 &= ~1;
    area->x2 |= 1;
    area->y2 |= 1;
}

esp_err_t example_display_start(void)
{
    const esp_lv_adapter_config_t adapter = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    ESP_RETURN_ON_ERROR(esp_lv_adapter_init(&adapter), TAG, "LVGL adapter");

    // Start only the devices used here. The analyzer opens its codecs later.
    const char *lcd_name = ESP_BOARD_DEVICE_NAME_DISPLAY_LCD;
    dev_display_lcd_handles_t *lcd = NULL;
    dev_display_lcd_config_t *config = NULL;
    ESP_RETURN_ON_ERROR(esp_board_manager_get_device_config(lcd_name, (void **)&config), TAG, "LCD config");

    // The board's SPI factory already resets, initializes and enables the CO5300.
    // The generic LCD post-init would replay the delays and clear MADCTL 0xA0.
    const esp_board_entry_desc_t *spi = esp_board_entry_find_subtype_desc(
        ESP_BOARD_DEVICE_TYPE_DISPLAY_LCD, config->sub_type);
    ESP_RETURN_ON_FALSE(spi && spi->init_func && spi->deinit_func, ESP_ERR_NOT_FOUND, TAG, "LCD driver");
    ESP_RETURN_ON_ERROR(esp_board_device_set_ops(lcd_name, spi->init_func, spi->deinit_func), TAG, "LCD ops");
    ESP_RETURN_ON_ERROR(esp_board_manager_init_device_by_name(lcd_name), TAG, "LCD");
    ESP_RETURN_ON_ERROR(esp_board_manager_get_device_handle(lcd_name, (void **)&lcd), TAG, "LCD handles");

    const esp_lv_adapter_display_config_t display = {
        .panel = lcd->panel_handle,
        .panel_io = lcd->io_handle,
        .profile = {
            .interface = ESP_LV_ADAPTER_PANEL_IF_OTHER,
            .rotation = ESP_LV_ADAPTER_ROTATE_0,
            .hor_res = config->lcd_width,
            .ver_res = config->lcd_height,
            .buffer_height = 50,
            .use_psram = true,
            .require_double_buffer = true,
        },
        .tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_NONE,
    };
    lv_display_t *screen = esp_lv_adapter_register_display(&display);
    ESP_RETURN_ON_FALSE(screen, ESP_FAIL, TAG, "LVGL display");
    lv_display_add_event_cb(screen, align_area, LV_EVENT_INVALIDATE_AREA, NULL);

    const char *touch_name = ESP_BOARD_DEVICE_NAME_LCD_TOUCH;
    dev_lcd_touch_handles_t *touch = NULL;
    ESP_RETURN_ON_ERROR(esp_board_manager_init_device_by_name(touch_name), TAG, "Touch");
    ESP_RETURN_ON_ERROR(esp_board_manager_get_device_handle(touch_name, (void **)&touch), TAG, "Touch handle");
    const esp_lv_adapter_touch_config_t input = ESP_LV_ADAPTER_TOUCH_DEFAULT_CONFIG(screen, touch->touch_handle);
    ESP_RETURN_ON_FALSE(esp_lv_adapter_register_touch(&input), ESP_FAIL, TAG, "LVGL input");

    const uint8_t brightness = 0xff;
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(lcd->io_handle, 0x02005100, &brightness, 1),
                        TAG, "CO5300 brightness");
    return esp_lv_adapter_start();
}
