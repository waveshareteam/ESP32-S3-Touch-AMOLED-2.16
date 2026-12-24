idf_component_register(
    SRCS "Motion.cpp" "assets/img_app_motion.c"
    INCLUDE_DIRS "."
    REQUIRES brookesia_core factory_io qmi8658 nvs_flash esp_timer
)

target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-missing-field-initializers)
