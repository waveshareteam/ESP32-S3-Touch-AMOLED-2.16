idf_component_register(
    SRCS "Pomodoro.cpp" "pomodoro_timer.c" "assets/img_app_pomodoro.c" "assets/timer_digits.c"
    INCLUDE_DIRS "."
    REQUIRES brookesia_core esp_timer nvs_flash
)
