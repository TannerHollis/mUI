# SPDX-License-Identifier: Apache-2.0
# Fails if the examples page and the example files differ. Each file in
# examples/runtime/snippets must appear in docs/RUNTIME_EXAMPLES.md, in a block
# that starts with `<!-- snippet:NAME -->` and a ```html fence, and the text must
# match the file. The page can't name a snippet that has no file.
#
# Run with -P and these variables:
#   ROOT   the repository folder
#   WRITE  set it to ON to rewrite the blocks in the page from the files
# For example:
#   cmake -DROOT=. -DWRITE=ON -P tests/check_snippets.cmake
get_filename_component(ROOT "${ROOT}" ABSOLUTE)
set(page ${ROOT}/docs/RUNTIME_EXAMPLES.md)
file(READ ${page} doc)
set(crlf OFF)
if(doc MATCHES "\r\n")
    set(crlf ON)
    string(REPLACE "\r\n" "\n" doc "${doc}")
endif()

file(GLOB files ${ROOT}/examples/runtime/snippets/*.screen)
set(problems "")
set(known "")
foreach(file ${files})
    get_filename_component(name ${file} NAME_WE)
    string(APPEND known "${name},")
    file(READ ${file} text)
    string(REPLACE "\r\n" "\n" text "${text}")
    set(marker "<!-- snippet:${name} -->\n```html\n")
    string(FIND "${doc}" "${marker}" at)
    if(at EQUAL -1)
        string(APPEND problems "  ${name}: the page has no block for it\n")
        continue()
    endif()
    string(LENGTH "${marker}" marker_length)
    math(EXPR from "${at} + ${marker_length}")
    string(SUBSTRING "${doc}" ${from} -1 rest)
    string(FIND "${rest}" "```\n" to)
    if(to EQUAL -1)
        string(APPEND problems "  ${name}: the block has no closing fence\n")
        continue()
    endif()
    string(SUBSTRING "${rest}" 0 ${to} shown)
    if(NOT shown STREQUAL text)
        if(WRITE)
            string(SUBSTRING "${doc}" 0 ${from} before)
            math(EXPR after "${to}")
            string(SUBSTRING "${rest}" ${after} -1 tail)
            set(doc "${before}${text}${tail}")
            message(STATUS "check_snippets: rewrote ${name}")
        else()
            string(APPEND problems "  ${name}: the page differs from the file\n")
        endif()
    endif()
endforeach()

string(REGEX MATCHALL "<!-- snippet:[a-z0-9-]+ -->" marks "${doc}")
foreach(mark ${marks})
    string(REGEX REPLACE "<!-- snippet:([a-z0-9-]+) -->" "\\1" name "${mark}")
    string(FIND "${known}" "${name}," found)
    if(found EQUAL -1)
        string(APPEND problems "  ${name}: the page shows a snippet that has no file\n")
    endif()
endforeach()

if(WRITE)
    if(crlf)
        string(REPLACE "\n" "\r\n" doc "${doc}")
    endif()
    file(WRITE ${page} "${doc}")
endif()
if(problems)
    message(FATAL_ERROR "check_snippets: docs/RUNTIME_EXAMPLES.md\n${problems}Run: cmake -DROOT=. -DWRITE=ON -P tests/check_snippets.cmake")
endif()
