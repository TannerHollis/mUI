# SPDX-License-Identifier: Apache-2.0
# Builds a firmware with the runtime and a script engine for a Cortex-M0+ with
# the GNU Arm Embedded toolchain, links it with garbage collection, and fails
# if it is bigger than the budgets. Run with -P and these variables:
#   GCC, SIZE_TOOL, ROOT, WORK, FLASH_BUDGET, RAM_BUDGET
#   ENGINE        The name to report, for example Elk.
#   ENGINE_FILES  The engine sources, as a list of paths below ROOT.
#   ENGINE_INC    The engine's include directory, below ROOT.
#   FIRMWARE      The firmware's main, below ROOT.
#   ENGINE_DEFS   Optional. Compiler definitions, such as -DTS_BIND=0.
#   LTO           Optional. ON compiles and links with -flto.
file(MAKE_DIRECTORY ${WORK})
if(LTO)
    set(lto -flto)
endif()
file(GLOB sources ${ROOT}/src/*.c ${ROOT}/src/widgets/*.c ${ROOT}/rt/src/*.c)
foreach(file ${ENGINE_FILES})
    list(APPEND sources ${ROOT}/${file})
endforeach()
list(APPEND sources ${ROOT}/${FIRMWARE} ${ROOT}/tests/test_font_all.c)
set(objects "")
set(index 0)
foreach(src ${sources})
    if(NOT EXISTS ${src})
        continue()
    endif()
    math(EXPR index "${index} + 1")
    set(obj ${WORK}/${index}.o)
    execute_process(
        COMMAND ${GCC} -mcpu=cortex-m0plus -mthumb -Os -std=gnu11 -w
                -ffunction-sections -fdata-sections ${lto} -DMUI_CFG_STDLIB_ALLOC=0
                ${ENGINE_DEFS} -I${ROOT}/include -I${ROOT}/rt/include -I${ROOT}/${ENGINE_INC}
                -c ${src} -o ${obj}
        RESULT_VARIABLE rc ERROR_VARIABLE err)
    if(rc)
        message(FATAL_ERROR "Cortex-M0+ compile failed for ${src}\n${err}")
    endif()
    list(APPEND objects ${obj})
endforeach()
execute_process(
    COMMAND ${GCC} -mcpu=cortex-m0plus -mthumb -Os ${lto} -Wl,--gc-sections --specs=nosys.specs --specs=nano.specs
            ${objects} -lm -o ${WORK}/firmware.elf
    RESULT_VARIABLE rc ERROR_VARIABLE err)
if(rc)
    message(FATAL_ERROR "Cortex-M0+ link failed\n${err}")
endif()
execute_process(COMMAND ${SIZE_TOOL} ${WORK}/firmware.elf OUTPUT_VARIABLE out)
string(REGEX MATCH "\n[ \t]*([0-9]+)[ \t]+([0-9]+)[ \t]+([0-9]+)" m "${out}")
math(EXPR flash "${CMAKE_MATCH_1} + ${CMAKE_MATCH_2}")
math(EXPR ram "${CMAKE_MATCH_2} + ${CMAKE_MATCH_3}")
# The features' static blocks (`g_mui_screen` and the others) and the firmware's
# heap (`g_mui_pool`) are the memory that the library takes. The implementer
# sizes them, so the RAM leaves them out and the check reports them apart.
string(REGEX REPLACE "size(\\.exe)?$" "nm\\1" NM_TOOL "${SIZE_TOOL}")
execute_process(COMMAND ${NM_TOOL} -S ${WORK}/firmware.elf OUTPUT_VARIABLE symbols)
set(pool 0)
foreach(name g_mui_pool g_mui_screen g_mui_image g_mui_display g_mui_storage g_mui_script)    # the firmware's heap, or a feature's static block
    if(symbols MATCHES "[0-9a-f]+ ([0-9a-f]+) [bBdD] ${name}")
        math(EXPR pool "${pool} + 0x${CMAKE_MATCH_1}")
    endif()
endforeach()
math(EXPR ram "${ram} - ${pool}")
message(STATUS "Cortex-M0+ with ${ENGINE}: ${flash} bytes of flash (budget ${FLASH_BUDGET}), "
               "${ram} bytes of RAM (budget ${RAM_BUDGET}), and a pool of ${pool} bytes")
if(FLASH_BUDGET AND flash GREATER FLASH_BUDGET)
    message(FATAL_ERROR "The firmware is over the flash budget of ${FLASH_BUDGET} bytes.")
endif()
if(RAM_BUDGET AND ram GREATER RAM_BUDGET)
    message(FATAL_ERROR "The firmware is over the RAM budget of ${RAM_BUDGET} bytes.")
endif()
