idf_component_register(
    SRCS "now_playing_view.cpp"
    INCLUDE_DIRS "include"
    REQUIRES lvgl app_fonts factory_io
    PRIV_REQUIRES esp_new_jpeg heap)
