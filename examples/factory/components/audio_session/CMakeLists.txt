idf_component_register(
    SRCS "src/audio_session.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_board_manager esp_codec_dev esp_driver_i2s
    PRIV_REQUIRES fatfs
)
