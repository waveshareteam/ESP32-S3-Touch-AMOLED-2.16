# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.5)

# set(EXTRA_COMPONENT_DIRS ../../../XPowersLib)

include("${CMAKE_CURRENT_LIST_DIR}/../common/board_defaults.cmake")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(XPowersLib_Example)
