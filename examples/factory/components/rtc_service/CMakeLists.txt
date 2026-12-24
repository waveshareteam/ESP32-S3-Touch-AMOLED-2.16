idf_component_register(
    SRCS "rtc_service.c"
    INCLUDE_DIRS "include"
    REQUIRES
        factory_io
        waveshare__pcf85063a
)
