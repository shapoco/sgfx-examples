# rig3d on the Waveshare RP2350-Touch-LCD-2 (320x240 landscape, two cores,
# touch).
# The application is ../app/, the board glue and main.cpp are those of the
# starter (../../../starter/rp2350-touch-lcd-2/), used in place; config.hpp of
# this directory holds the application's choices for this board.
#
#   ./build.sh          # build/rig3d.uf2 (and rig3d.elf)
#   ./run.sh            # build and flash (picotool)
#   ./monitor.sh [PORT] # log over USB
#
# Options (./build.sh -D...):
#   -DRIG3D_MODEL_IN_RAM=OFF  the cat's mesh, texture and motions in flash
#   -DBOARD_CODE_IN_RAM=OFF   the renderer's code in flash

cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED ENV{SHAPOGFX_PATH})
    message(FATAL_ERROR
        "SHAPOGFX_PATH is not set: clone https://github.com/shapoco/shapo-gfx and point SHAPOGFX_PATH at it")
endif()

set(STARTER ${CMAKE_CURRENT_LIST_DIR}/../../../starter/rp2350-touch-lcd-2)
# The board and the Pico SDK ($PICO_SDK_PATH, default ~/pico/pico-sdk)
include(${STARTER}/board/pico_import.cmake)

project(rig3d C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

# The cat (constant data made for flash, 92 KB, most of it the texture) in
# RAM: the texture is read for every pixel of the cat, through the 16 KB XIP
# cache that the renderer's code also goes through
option(RIG3D_MODEL_IN_RAM "Keep the cat's model in RAM" ON)

# Skinning in the vertex stage (off by default)
set(SHAPOGFX3D_SKIN 1 CACHE STRING "" FORCE)
add_subdirectory($ENV{SHAPOGFX_PATH} shapo-gfx)
add_subdirectory(${STARTER}/board board)

file(GLOB APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../app/*.cpp)
add_executable(rig3d ${STARTER}/main/main.cpp ${APP_SOURCES})
# config.hpp of this directory, then the application
target_include_directories(rig3d PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_LIST_DIR}/../app)
target_link_libraries(rig3d PRIVATE board)
if(RIG3D_MODEL_IN_RAM)
    set(BOARD_RODATA_IN_RAM_FILES *app/rig3d.cpp.o)
endif()
board_setup(rig3d)
