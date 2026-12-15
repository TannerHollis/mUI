cmake_minimum_required(VERSION 3.16)
project(mgui VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 11)

set(MGUI_FORMAT "RGB565" CACHE STRING "MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888")
option(MGUI_BUILD_TOOLS "Build the mg_bake asset converter (host)" ON)
option(MGUI_BUILD_SIM "Build the SDL desktop simulator" ON)
option(MGUI_BUILD_TESTS "Build tests" ON)

file(GLOB MGUI_SOURCES CONFIGURE_DEPENDS src/*.c src/widgets/*.c)

function(mgui_add_library name format)
    add_library(${name} STATIC ${MGUI_SOURCES})
    target_include_directories(${name} PUBLIC ${PROJECT_SOURCE_DIR}/include)
    target_compile_definitions(${name} PUBLIC MG_CFG_FORMAT=MG_FMT_${format})
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /WX)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
    endif()
endfunction()

mgui_add_library(mgui ${MGUI_FORMAT})

# The runtime layer: an XML parser and a widget builder on top of the core. Link
# it only into products that serve documents.
file(GLOB MGUI_RT_SOURCES CONFIGURE_DEPENDS rt/src/*.c)
function(mgui_add_rt name core)
    add_library(${name} STATIC ${MGUI_RT_SOURCES})
    target_include_directories(${name} PUBLIC ${PROJECT_SOURCE_DIR}/rt/include)
    target_link_libraries(${name} PUBLIC ${core})
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /WX)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
    endif()
endfunction()
mgui_add_rt(mgui_rt mgui)

# MicroPython for the runtime. Generate its package first, with
# rt/py/generate.sh or rt/py/generate.bat, then configure with -DMGUI_RT_PYTHON=ON.
option(MGUI_RT_PYTHON "Build the MicroPython binding for the runtime" OFF)
set(MGUI_PY_PACKAGE ${PROJECT_SOURCE_DIR}/rt/py/micropython_embed)
if(MGUI_RT_PYTHON AND NOT EXISTS ${MGUI_PY_PACKAGE}/py)
    message(FATAL_ERROR "MGUI_RT_PYTHON is on, but ${MGUI_PY_PACKAGE} doesn't exist. Run rt/py/generate.sh or generate.bat.")
endif()

# mgui_add_rt_py(<name> <rt library>): the interpreter plus the binding
function(mgui_add_rt_py name rt)
    file(GLOB py_sources ${MGUI_PY_PACKAGE}/py/*.c)
    add_library(${name} STATIC ${py_sources} ${MGUI_PY_PACKAGE}/shared/runtime/gchelper_generic.c
                ${MGUI_PY_PACKAGE}/port/embed_util.c ${MGUI_PY_PACKAGE}/port/mphalport.c
                ${PROJECT_SOURCE_DIR}/rt/py/mg_rt_py.c)
    target_include_directories(${name} PUBLIC ${PROJECT_SOURCE_DIR}/rt/py ${MGUI_PY_PACKAGE})
    target_link_libraries(${name} PUBLIC ${rt})
    if(WIN32)
        # Windows has no <unistd.h>, and MSVC itself cannot compile MicroPython: use clang.
        target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/rt/py/msvc)
        target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    if(MSVC)
        target_compile_options(${name} PRIVATE /W1 /wd4996)
    else()
        target_compile_options(${name} PRIVATE -w)
    endif()
endfunction()

# The tools run on the build machine; turn them off when cross compiling and
# bake assets with a separate host build.
if(MGUI_BUILD_TOOLS)
    add_executable(mg_bake tools/mg_bake.c tools/lodepng_c.c third_party/libschrift/schrift.c)
    target_include_directories(mg_bake PRIVATE third_party/lodepng third_party/libschrift)
    if(NOT MSVC AND NOT WIN32)
        target_link_libraries(mg_bake m)
    endif()

    set(FONT ${PROJECT_SOURCE_DIR}/resources/fonts/Ubuntu-Regular.ttf)
    set(PNG ${PROJECT_SOURCE_DIR}/resources/test_image.png)

    # bake(<out.c> <mg_bake arguments>...)
    function(bake out)
        add_custom_command(OUTPUT ${out} ${ARGN_OUTPUT}
            COMMAND mg_bake ${ARGN} ${out}
            DEPENDS mg_bake ${FONT} ${PNG} VERBATIM)
    endfunction()
endif()

if(MGUI_BUILD_TESTS AND MGUI_BUILD_TOOLS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(MGUI_BUILD_SIM AND MGUI_BUILD_TOOLS)
    add_subdirectory(third_party/SDL)
    add_subdirectory(sim)
endif()
