idf_component_register(
    SRCS "src/analyzer_audio.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_board_manager esp_codec_dev esp_driver_gpio esp_driver_i2s
    PRIV_REQUIRES fatfs
)
