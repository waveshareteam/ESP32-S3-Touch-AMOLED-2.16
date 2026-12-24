# A repeated set-target replaces sdkconfig after the Board Manager preflight.
# In that case the extension does not inject its generated defaults.
if(NOT SDKCONFIG_DEFAULTS AND "$ENV{SDKCONFIG_DEFAULTS}" STREQUAL ""
   AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/components/gen_bmgr_codes/board_manager.defaults")
    set(SDKCONFIG_DEFAULTS "sdkconfig.defaults;components/gen_bmgr_codes/board_manager.defaults")
endif()
