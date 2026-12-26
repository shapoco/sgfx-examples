# The demo (../../app/, every .cpp file there) with the entry point of the
# starter (starter/cyd/main/main.cpp), which connects it to the starter's
# board component. The include path finds ../config.hpp, the demo's choices
# for this board, before anything else.
#
# linker.lf names this component's archive (libmain.a) and the object files
# of the shaders: a renamed source file needs its entry renamed too, or it
# silently stays in flash.
set(STARTER ${CMAKE_CURRENT_LIST_DIR}/../../../../starter/cyd)
set(APP ${CMAKE_CURRENT_LIST_DIR}/../../app)
file(GLOB APP_SRCS "${APP}/*.cpp")
idf_component_register(
    SRCS "${STARTER}/main/main.cpp" ${APP_SRCS}
    INCLUDE_DIRS ".." "${APP}"
    PRIV_REQUIRES board shapo-gfx
    LDFRAGMENTS "linker.lf"
)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra)
