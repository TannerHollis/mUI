cmake_minimum_required(VERSION 3.16)
project(mui VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 11)

set(MUI_FORMAT "RGB565" CACHE STRING "MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888")
option(MUI_BUILD_TOOLS "Build the mui_bake asset converter (host)" ON)
option(MUI_BUILD_SIM "Build the SDL desktop simulator" ON)
option(MUI_BUILD_TESTS "Build tests" ON)
# A program on a PC takes its memory from malloc(). Firmware gives the library a
# pool or an allocator, so a cross-compiled build leaves the C library's out.
if(CMAKE_CROSSCOMPILING)
    set(MUI_STDLIB_ALLOC_DEFAULT OFF)
else()
    set(MUI_STDLIB_ALLOC_DEFAULT ON)
endif()
option(MUI_STDLIB_ALLOC "Use malloc() and free() unless the program sets an allocator" ${MUI_STDLIB_ALLOC_DEFAULT})

file(GLOB MUI_SOURCES CONFIGURE_DEPENDS src/*.c src/widgets/*.c)

function(mui_add_library name format)
    add_library(${name} STATIC ${MUI_SOURCES})
    target_include_directories(${name} PUBLIC ${PROJECT_SOURCE_DIR}/include)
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
file(GLOB MUI_RT_SOURCES CONFIGURE_DEPENDS rt/src/*.c)
function(mui_add_rt name core)
    add_library(${name} STATIC ${MUI_RT_SOURCES})
    target_include_directories(${name} PUBLIC ${PROJECT_SOURCE_DIR}/rt/include)
    target_link_libraries(${name} PUBLIC ${core})
    if(MSVC)
        target_compile_options(${name} PRIVATE /W4 /WX)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Werror)
    endif()
endfunction()
mui_add_rt(mui_rt mui)

# The script engine for the runtime runs `muis` scripts that a PC compiled.
# The compiler (rt/sc/mui_sc_compile.c) is a host tool and isn't part of it.
function(mui_add_rt_sc name rt)
    add_library(${name} STATIC ${PROJECT_SOURCE_DIR}/rt/sc/mui_rt_sc.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_vm.c)
    target_include_directories(${name} PUBLIC ${PROJECT_SOURCE_DIR}/rt/include ${PROJECT_SOURCE_DIR}/rt/sc)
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
