# The application (../../app/, every .cpp file there) with the main.cpp of
# starter/m5cores3, which connects it to the board component of that starter.
# config.hpp is the one of this project (..), not the starter's.
set(STARTER "${CMAKE_CURRENT_LIST_DIR}/../../../../starter/m5cores3")
file(GLOB APP_SRCS "${CMAKE_CURRENT_LIST_DIR}/../../app/*.cpp")

idf_component_register(
    SRCS "${STARTER}/main/main.cpp" ${APP_SRCS}
    INCLUDE_DIRS ".." "../../app"
    PRIV_REQUIRES board shapo-gfx
    LDFRAGMENTS "linker.lf"
)

# The code comes from flash through a cache of 32 KB that the two cores
# share: the scanline loop of the renderer goes to internal RAM, and so do the
# noise and the tables of the shaders (linker.lf, the same as the CYD's;
# 2 to 8% faster in demo/shader3d, which has the same noise).
idf_component_get_property(SHAPOGFX_LIB shapo-gfx COMPONENT_LIB)
target_compile_definitions(${SHAPOGFX_LIB} PRIVATE
    "SHAPOGFX3D_HOT_ATTR=__attribute__((section(\".iram1.gfx3d\")))")
