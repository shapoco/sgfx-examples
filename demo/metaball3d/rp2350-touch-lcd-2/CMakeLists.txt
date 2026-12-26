# metaball3d on the Waveshare RP2350-Touch-LCD-2 (240x320 upright, two cores,
# touch).
# The application is ../app/, the board glue and main.cpp are those of the
# starter (../../../starter/rp2350-touch-lcd-2/), used in place; config.hpp of
# this directory holds the application's choices for this board.
#
#   ./build.sh          # build/metaball3d.uf2 (and metaball3d.elf)
#   ./run.sh            # build and flash (picotool)
#   ./monitor.sh [PORT] # log over USB
#
# Options (./build.sh -D...):
#   -DMETABALL3D_CODE_IN_RAM=OFF  the shaders' code in flash
#   -DBOARD_CODE_IN_RAM=OFF     the renderer's code in flash too

cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED ENV{SHAPOGFX_PATH})
    message(FATAL_ERROR
        "SHAPOGFX_PATH is not set: clone https://github.com/shapoco/shapo-gfx and point SHAPOGFX_PATH at it")
endif()

set(STARTER ${CMAKE_CURRENT_LIST_DIR}/../../../starter/rp2350-touch-lcd-2)
# The board and the Pico SDK ($PICO_SDK_PATH, default ~/pico/pico-sdk)
include(${STARTER}/board/pico_import.cmake)

project(metaball3d C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

# The code of the renderer (the board's BOARD_CODE_IN_RAM) and of the
# shaders in RAM: every pixel runs a shader and the noise, and through the
# 16 KB XIP cache they would push each other and the rasterizer out
option(METABALL3D_CODE_IN_RAM "Run the shaders' code from RAM" ON)

# The custom shaders of gfx3d (off by default)
set(SHAPOGFX3D_SHADER 1 CACHE STRING "" FORCE)
add_subdirectory($ENV{SHAPOGFX_PATH} shapo-gfx)
add_subdirectory(${STARTER}/board board)

file(GLOB APP_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/../app/*.cpp)
add_executable(metaball3d ${STARTER}/main/main.cpp ${APP_SOURCES})
# config.hpp of this directory, then the application
target_include_directories(metaball3d PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_LIST_DIR}/../app)
target_link_libraries(metaball3d PRIVATE board)
if(METABALL3D_CODE_IN_RAM)
    set(BOARD_CODE_IN_RAM_FILES *app/materials.cpp.o)
endif()
board_setup(metaball3d)
