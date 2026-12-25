# SgfxBench on the Waveshare RP2350-Touch-LCD-2. The benchmark is ../app/ and
# ../port/port_rp2.cpp, the board glue and main.cpp are those of the starter
# (../../../starter/rp2350-touch-lcd-2/), used in place.
#
#   ./build.sh          # build/sgfxbench.uf2 (and sgfxbench.elf)
#   ./run.sh            # build and flash (picotool)
#   ./monitor.sh [PORT] # log over USB: the results

cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED ENV{SHAPOGFX_PATH})
    message(FATAL_ERROR
        "SHAPOGFX_PATH is not set: clone https://github.com/shapoco/shapo-gfx and point SHAPOGFX_PATH at it")
endif()

set(STARTER ${CMAKE_CURRENT_LIST_DIR}/../../../starter/rp2350-touch-lcd-2)
# The board and the Pico SDK ($PICO_SDK_PATH, default ~/pico/pico-sdk)
include(${STARTER}/board/pico_import.cmake)

project(sgfxbench C CXX ASM)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

# One of the conditions is a span shader (off by default)
set(SHAPOGFX3D_SHADER 1 CACHE STRING "" FORCE)
add_subdirectory($ENV{SHAPOGFX_PATH} shapo-gfx)
add_subdirectory(${STARTER}/board board)

set(BENCH ${CMAKE_CURRENT_LIST_DIR}/..)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(TEXTURE ${CMAKE_CURRENT_BINARY_DIR}/texture.bin)
execute_process(COMMAND ${Python3_EXECUTABLE} ${BENCH}/tools/make_texture.py ${TEXTURE} COMMAND_ERROR_IS_FATAL ANY)

file(GLOB APP_SOURCES CONFIGURE_DEPENDS ${BENCH}/app/*.cpp)
add_executable(sgfxbench ${STARTER}/main/main.cpp ${BENCH}/port/port_rp2.cpp ${BENCH}/port/texture.S ${APP_SOURCES})
target_include_directories(sgfxbench PRIVATE ${CMAKE_CURRENT_LIST_DIR} ${BENCH}/app ${STARTER}/../common/app)
set_source_files_properties(${BENCH}/port/texture.S PROPERTIES
    COMPILE_DEFINITIONS BENCH_TEXTURE_FILE="${TEXTURE}"
    OBJECT_DEPENDS ${TEXTURE})
target_link_libraries(sgfxbench PRIVATE board)
board_setup(sgfxbench)
