idf_component_register(
    SRCS "factory_io.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_board_manager esp_lcd esp_lcd_touch esp_lvgl_adapter
             esp_driver_i2c esp_driver_sdmmc sdmmc
    PRIV_REQUIRES spiffs fatfs
)
