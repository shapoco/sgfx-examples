# grassland3d for the M5Stack CoreP4X (ESP32-P4, 480x480 MIPI-DSI, touch). ESP-IDF 6.1.
#
#   ./build.sh          # or: source $IDF_PATH/export.sh; idf.py build
#   ./run.sh [PORT]     # build and flash
#   ./monitor.sh [PORT] # serial log (the frame rate and the timings)
#
# The application is ../app/ (shared with the preview on the PC and the web
# build); the board glue and main.cpp are those of starter/m5corep4x, used in
# place (main/CMakeLists.txt). What this directory adds is config.hpp (the
# application's choices for this board) and sdkconfig.defaults.
#
# ShapoGFX is an ESP-IDF component itself (named shapo-gfx): the clone that
# SHAPOGFX_PATH points at is added to the component directories.

cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED ENV{SHAPOGFX_PATH})
    message(FATAL_ERROR
        "SHAPOGFX_PATH is not set: clone https://github.com/shapoco/shapo-gfx and point SHAPOGFX_PATH at it")
endif()
set(EXTRA_COMPONENT_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/../../../starter/m5corep4x/components
    $ENV{SHAPOGFX_PATH})

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(grassland3d)
