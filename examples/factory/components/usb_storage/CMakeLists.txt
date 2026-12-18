idf_component_register(
    SRCS "usb_storage.c" "usb_msc.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "."
    PRIV_REQUIRES storage_service esp_board_manager esp_driver_sdmmc sdmmc
                  esp_hal_usb esp_hw_support esp_lvgl_adapter tinyusb
)

# This image only enumerates an MSC interface. TinyUSB and the callbacks must
# agree on the endpoint buffer size, port and enabled classes.
idf_component_get_property(tusb_lib espressif__tinyusb COMPONENT_LIB)
target_include_directories(${tusb_lib} PRIVATE "${CMAKE_CURRENT_LIST_DIR}")
