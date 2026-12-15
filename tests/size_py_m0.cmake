# Builds a firmware with the runtime and MicroPython for a Cortex-M0+ with the
# GNU Arm Embedded toolchain, links it with garbage collection, and fails if
# it is bigger than the budgets. Run with -P and these variables:
#   GCC, SIZE_TOOL, ROOT, WORK, FLASH_BUDGET, RAM_BUDGET
set(pkg ${ROOT}/rt/py/micropython_embed)
file(MAKE_DIRECTORY ${WORK})
file(GLOB sources ${ROOT}/src/*.c ${ROOT}/src/widgets/*.c ${ROOT}/rt/src/*.c ${pkg}/py/*.c)
list(APPEND sources ${ROOT}/rt/py/mg_rt_py.c ${pkg}/shared/runtime/gchelper_generic.c
     ${pkg}/port/embed_util.c ${pkg}/port/mphalport.c ${ROOT}/tests/arm_py/main.c
     ${ROOT}/tests/test_font_all.c)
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
                -ffunction-sections -fdata-sections
                -I${ROOT}/include -I${ROOT}/rt/include -I${ROOT}/rt/py -I${pkg}
                -c ${src} -o ${obj}
        RESULT_VARIABLE rc ERROR_VARIABLE err)
    if(rc)
        message(FATAL_ERROR "Cortex-M0+ compile failed for ${src}\n${err}")
    endif()
    list(APPEND objects ${obj})
endforeach()
execute_process(
    COMMAND ${GCC} -mcpu=cortex-m0plus -mthumb -Wl,--gc-sections --specs=nosys.specs --specs=nano.specs
            ${objects} -lm -o ${WORK}/firmware.elf
    RESULT_VARIABLE rc ERROR_VARIABLE err)
if(rc)
    message(FATAL_ERROR "Cortex-M0+ link failed\n${err}")
endif()
execute_process(COMMAND ${SIZE_TOOL} ${WORK}/firmware.elf OUTPUT_VARIABLE out)
string(REGEX MATCH "\n[ \t]*([0-9]+)[ \t]+([0-9]+)[ \t]+([0-9]+)" m "${out}")
math(EXPR flash "${CMAKE_MATCH_1} + ${CMAKE_MATCH_2}")
math(EXPR ram "${CMAKE_MATCH_2} + ${CMAKE_MATCH_3}")
message(STATUS "Cortex-M0+ with MicroPython: ${flash} bytes of flash (budget ${FLASH_BUDGET}), "
               "${ram} bytes of RAM (budget ${RAM_BUDGET})")
if(flash GREATER FLASH_BUDGET)
    message(FATAL_ERROR "The firmware is over the flash budget of ${FLASH_BUDGET} bytes.")
endif()
if(ram GREATER RAM_BUDGET)
    message(FATAL_ERROR "The firmware is over the RAM budget of ${RAM_BUDGET} bytes.")
endif()
