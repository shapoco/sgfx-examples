# The benchmark (../../app/, ../../port/) with the main.cpp of starter/m5cores3,
# which connects it to the board component of that starter. config.hpp is the
# one of this project (..), not the starter's.
set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../..")
set(BENCH "${CMAKE_CURRENT_LIST_DIR}/../..")
file(GLOB APP_SRCS "${BENCH}/app/*.cpp")

idf_component_register(
    SRCS "${ROOT}/starter/m5cores3/main/main.cpp" "${BENCH}/port/port_esp.cpp" ${APP_SRCS}
    INCLUDE_DIRS ".." "${BENCH}/app" "${ROOT}/starter/common/app"
    PRIV_REQUIRES board shapo-gfx esp_timer esp_partition esp_mm spi_flash
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra)

# The code comes from flash through a cache of 32 KB that the two cores
# share: the scanline loop of the renderer goes to internal RAM, as in the demos
# (demo/demo3d/m5cores3).
idf_component_get_property(SHAPOGFX_LIB shapo-gfx COMPONENT_LIB)
target_compile_definitions(${SHAPOGFX_LIB} PRIVATE
    "SHAPOGFX3D_HOT_ATTR=__attribute__((section(\".iram1.gfx3d\")))")
