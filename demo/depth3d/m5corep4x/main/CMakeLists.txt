# The application (../../app/, every .cpp file there) with the main.cpp of
# starter/m5corep4x, which connects it to the board component of that starter.
# config.hpp is the one of this project (..), not the starter's.
set(STARTER "${CMAKE_CURRENT_LIST_DIR}/../../../../starter/m5corep4x")
file(GLOB APP_SRCS "${CMAKE_CURRENT_LIST_DIR}/../../app/*.cpp")

idf_component_register(
    SRCS "${STARTER}/main/main.cpp" ${APP_SRCS}
    INCLUDE_DIRS ".." "../../app"
    PRIV_REQUIRES board shapo-gfx
)

# The span shaders without the strict rules of IEEE 754 they do not need (no
# NaN, infinity or errno is looked at): the comparisons and clamps become
# fmax.s / fmin.s instead of branches, and sums may be regrouped. Measured on
# 2026-12-20: water 12.2 -> 13.6 fps, grass 7.8 -> 8.5 fps; a few pixels of a
# picture change by a step.
set_source_files_properties("${CMAKE_CURRENT_LIST_DIR}/../../app/shaders.cpp" PROPERTIES COMPILE_OPTIONS "-ffast-math")
