idf_component_register(
    SRCS "MusicPlayer.cpp" "music_audio.c" "music_meta.cpp" "assets/img_app_musicplayer.c"
    INCLUDE_DIRS "."
    REQUIRES brookesia_core audio_session storage_service player_ui text_codec app_fonts esp_new_jpeg heap esp_audio_codec factory_io
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-missing-field-initializers)
