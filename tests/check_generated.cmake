# SPDX-License-Identifier: Apache-2.0
# Checks the first line of the files that the tools write. A generated header or
# C file names Apache-2.0. Baked data keeps the license of its font or image, so
# it says that and names no license.
#
#   cmake -DWORK=<folder> -DTESTS=<tests folder> -DEXAMPLES=<examples/runtime>
#         -DSCREEN=<mui_screen> -DEXPORT=<mui_sc_export> -DBOARD=<mui_board_api>
#         -DBAKE=<mui_bake> -DFONT=<file.ttf> -DPNG=<file.png>
#         -P tests/check_generated.cmake
foreach(v WORK TESTS EXAMPLES SCREEN EXPORT BOARD BAKE FONT PNG)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "check_generated: set ${v}")
    endif()
endforeach()
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

function(run)
    execute_process(COMMAND ${ARGN} WORKING_DIRECTORY "${WORK}" RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "check_generated: ${ARGN} failed: ${out}${err}")
    endif()
endfunction()

run("${SCREEN}" "${EXAMPLES}/home.screen" home_screen.h home_screen)
run("${SCREEN}" --conf mui_conf.h "${EXAMPLES}/home.screen")
run("${BOARD}" "${TESTS}/sc_export/board.muis" "${WORK}")
run("${EXPORT}" "${WORK}" "${TESTS}/sc_export/board.muis" "${TESTS}/sc_export/global.muis" "${TESTS}/sc_export/home.muis"
    "${TESTS}/sc_export/home.screen" "Row=${TESTS}/sc_export/row.screen,${TESTS}/sc_export/row.muis")
run("${BAKE}" font "${FONT}" 14 4 font_a font_a.c font_a.bin)
run("${BAKE}" image "${PNG}" a8 rgb565 image_a image_a.c)
file(WRITE "${WORK}/assets.txt" "font_a font_a.bin\n")
run("${BAKE}" pack assets.txt assets.bin assets.h)

foreach(name home_screen.h mui_conf.h board_api.h board_api.c muis_scripts.h muis_scripts.c assets.h)
    file(STRINGS "${WORK}/${name}" line LIMIT_COUNT 1)
    if(NOT line STREQUAL "/* SPDX-License-Identifier: Apache-2.0 */")
        message(FATAL_ERROR "check_generated: the first line of ${name} is: ${line}")
    endif()
endforeach()
foreach(name font_a.c image_a.c)
    file(STRINGS "${WORK}/${name}" line LIMIT_COUNT 1)
    if(line MATCHES "SPDX" OR NOT line MATCHES "keeps the license of the font or image")
        message(FATAL_ERROR "check_generated: the first line of ${name} is: ${line}")
    endif()
endforeach()
message(STATUS "check_generated: 7 generated files name Apache-2.0, and 2 baked files keep their source's license")
