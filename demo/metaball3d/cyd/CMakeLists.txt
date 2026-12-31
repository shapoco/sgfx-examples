# metaball3d for the Cheap Yellow Display (ESP32-2432S028R: ESP32, 4 MB flash,
# no PSRAM, 240x320 upright, resistive touch). ESP-IDF 6.1.
#
#   ./build.sh          # or: source $IDF_PATH/export.sh; idf.py build
#   ./run.sh [PORT]     # build and flash (the CH340 is /dev/ttyUSB0 on most Linux machines)
#   ./monitor.sh [PORT] # serial log, and the console of the demo's commands
#
# The first start asks to calibrate screen and touch; keep a finger on the
# screen during a reset to do it again.
#
# The demo is ../app/ (shared with the preview on the PC and the browser);
# the board layer and the entry point are those of the starter,
# ../../../starter/cyd/ (components/board/, main/main.cpp), used in place.
# What this directory adds: config.hpp (the demo's choices for this board),
# sdkconfig.defaults and main/linker.lf (the shaders, their noise and
# their tables in internal RAM; the renderer is in IRAM by the board component's
# fragment).

cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED ENV{SHAPOGFX_PATH})
    message(FATAL_ERROR
        "SHAPOGFX_PATH is not set: clone https://github.com/shapoco/shapo-gfx and point SHAPOGFX_PATH at it")
endif()
set(EXTRA_COMPONENT_DIRS
    ${CMAKE_CURRENT_LIST_DIR}/../../../starter/cyd/components
    $ENV{SHAPOGFX_PATH})
# (only what main requires is built)
set(COMPONENTS main)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(metaball3d)
