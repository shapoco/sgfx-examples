# The benchmark (../../app/, ../../port/) with the main.cpp of starter/m5corep4x,
# which connects it to the board component of that starter. config.hpp is the
# one of this project (..), not the starter's.
set(ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../..")
set(BENCH "${CMAKE_CURRENT_LIST_DIR}/../..")
file(GLOB APP_SRCS "${BENCH}/app/*.cpp")

idf_component_register(
    SRCS "${ROOT}/starter/m5corep4x/main/main.cpp" "${BENCH}/port/port_esp.cpp" ${APP_SRCS}
    INCLUDE_DIRS ".." "${BENCH}/app" "${ROOT}/starter/common/app"
    PRIV_REQUIRES board shapo-gfx esp_timer esp_partition esp_mm spi_flash
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra)
