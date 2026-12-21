# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.16)
project(mui VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 11)

# Another project can add this one, such as with FetchContent. Then only the
# library and the runtime are defined, nothing builds until that project links
# it, and ${mui_SOURCE_DIR} is this folder.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(MUI_TOP ON)
else()
    set(MUI_TOP OFF)
endif()

set(MUI_FORMAT "RGB565" CACHE STRING "MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888")
option(MUI_BUILD_TOOLS "Build the mui_bake asset converter (host)" ${MUI_TOP})
option(MUI_BUILD_SIM "Build the SDL desktop simulator" ${MUI_TOP})
option(MUI_BUILD_TESTS "Build tests" ${MUI_TOP})
# A program on a PC takes its memory from malloc(). Firmware gives the library a
# pool or an allocator, so a cross-compiled build leaves the C library's out.
if(CMAKE_CROSSCOMPILING)
    set(MUI_STDLIB_ALLOC_DEFAULT OFF)
else()
    set(MUI_STDLIB_ALLOC_DEFAULT ON)
endif()
option(MUI_STDLIB_ALLOC "Use malloc() and free() unless the program sets an allocator" ${MUI_STDLIB_ALLOC_DEFAULT})

# Functions run in the folder of the project that calls them, so they find this
# one through mui_SOURCE_DIR, which project() stores in the cache.
function(mui_add_library name format)
    file(GLOB MUI_SOURCES CONFIGURE_DEPENDS ${mui_SOURCE_DIR}/src/*.c ${mui_SOURCE_DIR}/src/widgets/*.c)
    add_library(${name} STATIC ${MUI_SOURCES})
    target_include_directories(${name} PUBLIC ${mui_SOURCE_DIR}/include)
    target_compile_definitions(${name} PUBLIC MUI_CFG_FORMAT=MUI_FMT_${format})
    if(MUI_STDLIB_ALLOC)
        target_compile_definitions(${name} PUBLIC MUI_CFG_STDLIB_ALLOC=1)
    endif()
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /WX)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
    endif()
endfunction()

mui_add_library(mui ${MUI_FORMAT})

# The runtime layer: builds widgets from screens at run time, on top of the core.
# Link it only into products that load screens.
function(mui_add_rt name core)
    file(GLOB MUI_RT_SOURCES CONFIGURE_DEPENDS ${mui_SOURCE_DIR}/rt/src/*.c)
    add_library(${name} STATIC ${MUI_RT_SOURCES})
    target_include_directories(${name} PUBLIC ${mui_SOURCE_DIR}/rt/include)
    target_link_libraries(${name} PUBLIC ${core})
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /WX)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
    endif()
endfunction()
mui_add_rt(mui_rt mui)
if(NOT MUI_TOP)
    set_target_properties(mui mui_rt PROPERTIES EXCLUDE_FROM_ALL ON)
endif()

# The script engine for the runtime runs `muis` scripts that a PC compiled.
# The compiler (rt/sc/mui_sc_compile.c) is a host tool and isn't part of it.
function(mui_add_rt_sc name rt)
    add_library(${name} STATIC ${mui_SOURCE_DIR}/rt/sc/mui_rt_sc.c ${mui_SOURCE_DIR}/rt/sc/mui_sc_vm.c)
    target_include_directories(${name} PUBLIC ${mui_SOURCE_DIR}/rt/include ${mui_SOURCE_DIR}/rt/sc)
    target_link_libraries(${name} PUBLIC ${rt})
    if(WIN32)
        target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /WX)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
    endif()
endfunction()

# The tools run on the build machine; turn them off when cross compiling and
# bake assets with a separate host build.
if(MUI_BUILD_TOOLS)
    add_executable(mui_bake tools/mui_bake.c tools/lodepng_c.c third_party/libschrift/schrift.c)
    target_include_directories(mui_bake PRIVATE third_party/lodepng third_party/libschrift)
    if(NOT MSVC AND NOT WIN32)
        target_link_libraries(mui_bake m)
    endif()

    set(FONT ${PROJECT_SOURCE_DIR}/resources/fonts/Ubuntu-Regular.ttf)
    set(PNG ${PROJECT_SOURCE_DIR}/resources/test_image.png)

    # bake(<out.c> <mui_bake arguments>...)
    function(bake out)
        add_custom_command(OUTPUT ${out} ${ARGN_OUTPUT}
            COMMAND mui_bake ${ARGN} ${out}
            DEPENDS mui_bake ${FONT} ${PNG} VERBATIM)
    endfunction()
endif()

if(MUI_BUILD_TESTS AND MUI_BUILD_TOOLS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(MUI_BUILD_SIM AND MUI_BUILD_TOOLS)
    add_subdirectory(third_party/SDL)
    add_subdirectory(sim)
endif()
