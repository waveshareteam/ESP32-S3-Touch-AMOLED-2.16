cmake_minimum_required(VERSION 3.16)

# Use the same Brookesia runtime as the standalone launcher example.
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/../esp-idf/03_esp-brookesia/components/brookesia_core"
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(amoled_216_factory)

# IDF already remaps __FILE__ in the project directory. Brookesia lives
# outside that directory, so give its log messages a stable relative path.
idf_component_get_property(core_dir brookesia_core COMPONENT_DIR)
idf_component_get_property(core_target brookesia_core COMPONENT_LIB)
target_compile_options(${core_target} PRIVATE "-fmacro-prefix-map=${core_dir}=brookesia_core")

# mcp-c-sdk 2.0.1 uses bounded strncpy calls that GCC 14 cannot prove are
# terminated. Keep the Registry component unchanged and relax only this
# warning for its own target; all other warnings remain errors.
if(TARGET __idf_espressif__mcp-c-sdk AND CMAKE_C_COMPILER_ID STREQUAL "GNU")
    target_compile_options(__idf_espressif__mcp-c-sdk PRIVATE
        -Wno-error=stringop-truncation
    )
endif()

# esp-boost 0.3.x Proto sources require C++23 on the IDF 6.1 compiler.
if(TARGET __idf_espressif__esp-boost)
    target_compile_options(__idf_espressif__esp-boost PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:-std=gnu++23>")
endif()

# The player maps this small pack from the tail of the running application.
# Leave the partition layout, Wi-Fi settings and SPIFFS contents unchanged.
set(emote_generator "${CMAKE_CURRENT_SOURCE_DIR}/components/XiaozhiApp/assets/generate_emotes.py")
set(emote_dir "${CMAKE_BINARY_DIR}/xiaozhi_emotes")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${emote_generator}")
idf_build_get_property(python_exe PYTHON)
execute_process(COMMAND "${python_exe}" "${emote_generator}" "${emote_dir}"
                RESULT_VARIABLE emote_result)
if(NOT emote_result EQUAL 0)
    message(FATAL_ERROR "Cannot generate the Xiaozhi expression pack")
endif()
spiffs_create_partition_assets(factory "${emote_dir}"
    FLASH_IN_PROJECT FLASH_APPEND_APP
    COPY_PREBUILT_BIN "${emote_dir}/emote_assets.bin")
