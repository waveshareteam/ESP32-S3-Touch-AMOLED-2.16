set(PROJ_SRC ${CMAKE_CURRENT_LIST_DIR})

file(GLOB_RECURSE PROJ_SRCS_CPP ${PROJ_SRC}/*.cpp)
file(GLOB_RECURSE PROJ_SRCS_C ${PROJ_SRC}/*.c)

idf_component_register(
    SRCS ${PROJ_SRCS_C} ${PROJ_SRCS_CPP}
    INCLUDE_DIRS ${PROJ_SRC}
    REQUIRES
        esp_extractor
        esp_audio_codec
        brookesia_core
        factory_io
        audio_session
        esp_new_jpeg
        storage_service
)

set_source_files_properties(
    ${PROJ_SRCS_CPP}
    PROPERTIES COMPILE_FLAGS "-Wno-missing-field-initializers"
)
