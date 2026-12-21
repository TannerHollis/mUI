# SPDX-License-Identifier: Apache-2.0
# Fails if a source file outside third_party doesn't name its license, or names
# one other than Apache-2.0. REUSE.toml covers the files that can't: images,
# screens, Markdown, and the stored hashes.
#
#   cmake -DROOT=<repository> -P tests/check_spdx.cmake
set(missing "")
set(count 0)
foreach(dir include src rt tools sim examples tests scripts docs)
    foreach(ext c h cpp hpp py cmake muis svg css js html bat)
        file(GLOB_RECURSE found ${ROOT}/${dir}/*.${ext})
        list(APPEND files ${found})
    endforeach()
    file(GLOB_RECURSE found ${ROOT}/${dir}/CMakeLists.txt)
    list(APPEND files ${found})
endforeach()
file(GLOB found ${ROOT}/.github/workflows/*.yml)
list(APPEND files ${found} ${ROOT}/CMakeLists.txt)
foreach(file ${files})
    if(file MATCHES "/docs/guide/mUI-Guide\\.html$")
        continue()                      # docs/guide/build.py writes it
    endif()
    file(STRINGS ${file} line REGEX "SPDX-License-Identifier: Apache-2\\.0" LIMIT_COUNT 1)
    math(EXPR count "${count} + 1")
    if(NOT line)
        string(APPEND missing "\n  ${file}")
    endif()
endforeach()
if(missing)
    message(FATAL_ERROR "No \"SPDX-License-Identifier: Apache-2.0\" line in:${missing}")
endif()
message(STATUS "check_spdx: ${count} files name their license")
