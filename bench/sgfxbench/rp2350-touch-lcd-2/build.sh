#!/bin/bash
# Build the firmware: build/sgfxbench.uf2 and build/sgfxbench.elf. Arguments go to
# the cmake configure step, e.g. ./build.sh -DBOARD_LCD_FLIP=ON
# The Pico SDK (2.3 or later) comes from $PICO_SDK_PATH, default
# ~/pico/pico-sdk; the compiler is arm-none-eabi-gcc from the PATH.
set -eu
cd "$(dirname "$0")"
: "${SHAPOGFX_PATH:?set SHAPOGFX_PATH to a clone of https://github.com/shapoco/shapo-gfx}"
cmake -S . -B build -G Ninja "$@"
cmake --build build
