# SgfxBench for the Cheap Yellow Display (ESP32-2432S028R). ESP-IDF 5.5.
#
#   ./build.sh          # or: source $IDF_PATH/export.sh; idf.py build
#   ./run.sh [PORT]     # build and flash, with the partition of the texture
#   ./monitor.sh [PORT] # serial log: the results
#
# The benchmark is ../app/ and ../port/port_esp.cpp; the board glue and main.cpp
# are those of starter/cyd, used in place (main/CMakeLists.txt). The large
# texture goes to a partition of its own (../partitions.csv).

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
project(sgfxbench)

# The large texture, flashed with the program
idf_build_get_property(PYTHON PYTHON)
set(TEXTURE ${CMAKE_BINARY_DIR}/texture.bin)
execute_process(COMMAND ${PYTHON} ${CMAKE_CURRENT_LIST_DIR}/../tools/make_texture.py ${TEXTURE} COMMAND_ERROR_IS_FATAL ANY)
esptool_py_flash_to_partition(flash texture ${TEXTURE})
