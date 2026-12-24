#pragma once

#include "driver/i2c_master.h"
#include "driver/sdmmc_host.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_touch.h"
#include "esp_lv_adapter.h"
#include "sdmmc_cmd.h"

#define FACTORY_LCD_H_RES 480
#define FACTORY_LCD_V_RES 480
#define FACTORY_SPIFFS_MOUNT_POINT "/spiffs"

#ifdef __cplusplus
extern "C" {
#endif

i2c_master_bus_handle_t factory_i2c_get_handle(void);
esp_err_t factory_display_get_handles(esp_lcd_panel_handle_t *panel, esp_lcd_panel_io_handle_t *io);
esp_err_t factory_touch_get_handle(esp_lcd_touch_handle_t *touch);
esp_err_t factory_display_brightness_set(int brightness_percent);
int factory_display_brightness_get(void);
esp_err_t factory_display_backlight_on(void);
esp_err_t factory_display_backlight_off(void);
esp_err_t factory_spiffs_mount(void);

extern sdmmc_card_t *factory_sdcard;
esp_err_t factory_sdcard_mount(void);
esp_err_t factory_sdcard_unmount(void);

#ifdef __cplusplus
}
#endif
