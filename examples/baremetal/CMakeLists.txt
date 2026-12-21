# SPDX-License-Identifier: Apache-2.0
# Builds mUI into a firmware image for a Cortex-M0+. From the repository root:
#
#   cmake -S examples/baremetal -B out/baremetal -G Ninja ^
#         -DCMAKE_TOOLCHAIN_FILE=examples/baremetal/arm-none-eabi.cmake
#   cmake --build out/baremetal
#
# The result links without a startup file or linker script, because those
# belong to your chip. Add them to `firmware` before you flash it.
cmake_minimum_required(VERSION 3.16)
project(mui_baremetal C)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
file(GLOB MUI_SOURCES ${ROOT}/src/*.c ${ROOT}/src/widgets/*.c)

add_library(mui STATIC ${MUI_SOURCES})
target_include_directories(mui PUBLIC ${ROOT}/include)
target_compile_definitions(mui PUBLIC MUI_CFG_FORMAT=MUI_FMT_RGB565 MUI_CFG_STDLIB_ALLOC=0)
target_compile_options(mui PRIVATE -std=c99 -Os -Wall -Wextra -Werror -Wconversion -Wshadow)

add_executable(firmware main.c)
target_link_libraries(firmware mui)
target_link_options(firmware PRIVATE -Wl,-Map=firmware.map)
