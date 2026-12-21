# SPDX-License-Identifier: Apache-2.0
# Compiles the library for a Cortex-M0 with clang, and fails if the code is
# bigger than the budget. Run with -P and these variables:
#   CLANG, SIZE_TOOL, ROOT, WORK, BUDGET
# and optionally DEFINES, a list of extra compiler options such as -DMUI_CFG_AA=0.
file(MAKE_DIRECTORY ${WORK})
file(GLOB sources ${ROOT}/src/*.c ${ROOT}/src/widgets/*.c)
set(objects "")
foreach(src ${sources})
    get_filename_component(name ${src} NAME_WE)
    execute_process(
        COMMAND ${CLANG} --target=thumbv6m-none-eabi -mcpu=cortex-m0 -Os -std=c99 -ffreestanding
                -ffunction-sections -fdata-sections -Wall -Wextra -Werror
                -DMUI_CFG_STDLIB_ALLOC=0 -DMUI_CFG_FORMAT=MUI_FMT_RGB565 ${DEFINES}
                -I${ROOT}/tests/arm_stub -I${ROOT}/include -c ${src} -o ${WORK}/${name}.o
        RESULT_VARIABLE rc ERROR_VARIABLE err)
    if(rc)
        message(FATAL_ERROR "Cortex-M0 compile failed for ${src}\n${err}")
    endif()
    list(APPEND objects ${WORK}/${name}.o)
endforeach()
execute_process(COMMAND ${SIZE_TOOL} -t ${objects} OUTPUT_VARIABLE out)
string(REGEX MATCH "([0-9]+)[ \t]+([0-9]+)[ \t]+([0-9]+)[ \t]+[0-9]+[ \t]+[0-9a-f]+[ \t]+\\(TOTALS\\)" m "${out}")
set(text ${CMAKE_MATCH_1})
math(EXPR flash "${CMAKE_MATCH_1} + ${CMAKE_MATCH_2}")
math(EXPR ram "${CMAKE_MATCH_2} + ${CMAKE_MATCH_3}")
message(STATUS "Cortex-M0${LABEL}: ${flash} bytes of flash, ${ram} bytes of static RAM (budget ${BUDGET})")
if(BUDGET GREATER 0 AND flash GREATER BUDGET)
    message(FATAL_ERROR "The library is over the flash budget of ${BUDGET} bytes.")
endif()
