# SPDX-License-Identifier: Apache-2.0
# Checks that mui_bake reads and writes files in a folder whose name has a
# space, and that "mui_bake pack" accepts quoted paths in its manifest.
#
#   cmake -DBAKE=<mui_bake> -DFONT=<file.ttf> -DPNG=<file.png> -DWORK=<folder>
#         -P tests/bake_paths.cmake
#
# The script fails when a bake fails, when the packed header misses an asset,
# or when the baker accepts a malformed manifest line.

foreach(v BAKE FONT PNG WORK)
    if(NOT DEFINED ${v})
        message(FATAL_ERROR "bake_paths: set ${v}")
    endif()
endforeach()

set(DIR "${WORK}/my assets")
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${DIR}")

# Runs the baker in WORK and stops the test when it fails.
function(run)
    execute_process(COMMAND "${BAKE}" ${ARGN} WORKING_DIRECTORY "${WORK}"
        RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "bake_paths: mui_bake ${ARGN} failed: ${err}")
    endif()
endfunction()

# Packs a manifest that must be rejected, and checks the error text.
function(expect_error text expected)
    file(WRITE "${WORK}/bad.txt" "${text}")
    execute_process(COMMAND "${BAKE}" pack bad.txt bad.bin bad.h WORKING_DIRECTORY "${WORK}"
        RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(rc EQUAL 0)
        message(FATAL_ERROR "bake_paths: the baker accepted this manifest:\n${text}")
    endif()
    string(FIND "${err}" "${expected}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "bake_paths: expected \"${expected}\" in the error, got: ${err}")
    endif()
endfunction()

# Bake a font and an image from the folder with a space, and into it.
file(COPY "${FONT}" "${PNG}" DESTINATION "${DIR}")
get_filename_component(font_name "${FONT}" NAME)
get_filename_component(png_name "${PNG}" NAME)
run(font "${DIR}/${font_name}" 16 4 font_a "${DIR}/font a.c" "${DIR}/font a.bin")
run(image "${DIR}/${png_name}" a8 rgb565 image_a "${DIR}/image a.c" "${DIR}/image a.bin")
file(COPY "${DIR}/image a.bin" DESTINATION "${WORK}/plain")
file(RENAME "${WORK}/plain/image a.bin" "${WORK}/plain/image.bin")

# A quoted absolute path, a quoted relative path with a # in a comment after
# it, and the unquoted form.
file(WRITE "${WORK}/assets.txt"
"# test manifest
font_a  \"${DIR}/font a.bin\"
image_a \"my assets/image a.bin\"   # quoted, relative

image_b plain/image.bin  # unquoted
")
run(pack assets.txt "${DIR}/assets.bin" "${DIR}/assets.h")

file(READ "${DIR}/assets.h" header)
foreach(name FONT_A IMAGE_A IMAGE_B)
    if(NOT header MATCHES "#define MUI_ASSET_${name}_ADDR")
        message(FATAL_ERROR "bake_paths: assets.h has no entry for ${name}:\n${header}")
    endif()
endforeach()

file(SIZE "${DIR}/font a.bin" font_size)
file(SIZE "${DIR}/image a.bin" image_size)
file(SIZE "${DIR}/assets.bin" total)
math(EXPR least "${font_size} + 2 * ${image_size}")
if(total LESS least)
    message(FATAL_ERROR "bake_paths: assets.bin holds ${total} bytes, expected at least ${least}")
endif()

# Malformed lines name the manifest line and the problem.
expect_error("image_a my assets/image a.bin\n" "bad.txt line 1: unexpected text after the path")
expect_error("# comment\nimage_a \"my assets/image a.bin\n" "bad.txt line 2: a quoted path has no closing quote")
expect_error("image_a\n" "bad.txt line 1: expected a name and then a file path")
expect_error("image-a plain/image.bin\n" "bad.txt line 1: a name can hold only")
expect_error("image_a \"plain/image.bin\" extra\n" "bad.txt line 1: unexpected text after the path")

message(STATUS "bake_paths: font ${font_size} bytes, image ${image_size} bytes, pack ${total} bytes, 5 malformed lines rejected")
