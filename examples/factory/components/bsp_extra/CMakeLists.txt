idf_component_register(
    SRCS "src/bsp_board_extra.c"
    INCLUDE_DIRS "include"
    REQUIRES esp32_s3_touch_amoled_2_16 esp_board_manager esp_codec_dev esp_driver_i2s
    PRIV_REQUIRES fatfs
)
