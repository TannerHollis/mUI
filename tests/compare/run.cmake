# SPDX-License-Identifier: Apache-2.0
# Runs a program that was built with two versions of the library, and compares what
# they print: cmake -DNEW=.. -DOLD=.. -DSEEDS=.. -DCOUNT=.. -DEVERY=.. [-DMODE=..] -P run.cmake
# EVERY is how many steps one line covers. On a difference, both run again with a line
# for each step, to find the first step that differs.

function(output var program seed every)
    execute_process(COMMAND ${program} ${seed} ${COUNT} ${every} ${MODE} OUTPUT_VARIABLE text RESULT_VARIABLE result)
    if(NOT result EQUAL 0 OR text STREQUAL "")
        message(FATAL_ERROR "${program} ${seed} ${COUNT} ${every} ${MODE} failed (${result}):\n${text}")
    endif()
    string(REGEX REPLACE "\r?\n" ";" text "${text}")
    set(${var} "${text}" PARENT_SCOPE)
endfunction()

foreach(seed RANGE 1 ${SEEDS})
    output(new ${NEW} ${seed} ${EVERY})
    output(old ${OLD} ${seed} ${EVERY})
    if(NOT new STREQUAL old)
        output(new ${NEW} ${seed} 1)
        output(old ${OLD} ${seed} 1)
        list(APPEND old "nothing")
        foreach(a IN LISTS new)
            list(GET old 0 b)
            list(REMOVE_AT old 0)
            if(NOT a STREQUAL b)
                message(FATAL_ERROR "The library draws differently from the baseline. First difference with seed ${seed}:\n"
                        "  new: ${a}\n  old: ${b}\n"
                        "To run it again: ${NEW} ${seed} ${COUNT} 1 ${MODE}\n"
                        "If you meant to change the picture, see \"Compare with an older version\" in docs/guide/14-build-test-extend.md.")
            endif()
        endforeach()
        message(FATAL_ERROR "The outputs differ in their length, with seed ${seed}")
    endif()
endforeach()
message(STATUS "${SEEDS} seeds draw the same")
