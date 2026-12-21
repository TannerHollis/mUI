# SPDX-License-Identifier: Apache-2.0
# Draws the same random calls and random screens with this library and with an older
# commit of it, the baseline, and compares every picture. The baseline comes from the
# Git history, so the repository holds no copy of it. baseline.txt names the commit.

set(MUI_BASELINE "" CACHE STRING "The commit to compare the drawing with. Empty: the one in tests/compare/baseline.txt")
set(MUI_COMPARE_SEEDS 4 CACHE STRING "How many random runs to compare for each program and pixel format")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/baseline.txt)
set(ref "${MUI_BASELINE}")
if(NOT ref)
    file(STRINGS baseline.txt ref LIMIT_COUNT 1)
endif()

find_package(Git QUIET)
set(sha "")
if(GIT_FOUND)
    execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --verify --quiet ${ref}^{commit} WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
                    OUTPUT_VARIABLE sha OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
endif()
if(NOT sha)
    message(WARNING "The commit ${ref} isn't here, so the tests that compare the drawing with it don't run. "
                    "They need Git and a clone with the whole history.")
    add_test(NAME compare_no_baseline COMMAND ${CMAKE_COMMAND} -E true)
    set_tests_properties(compare_no_baseline PROPERTIES DISABLED TRUE)
    return()
endif()

set(old ${CMAKE_CURRENT_BINARY_DIR}/${sha})
if(NOT EXISTS ${old}/include/mui/mui.h)
    file(MAKE_DIRECTORY ${old})
    execute_process(COMMAND ${GIT_EXECUTABLE} archive --format=tar -o ${old}/source.tar ${sha} src include
                    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR} RESULT_VARIABLE failed)
    if(NOT failed)
        execute_process(COMMAND ${CMAKE_COMMAND} -E tar xf source.tar WORKING_DIRECTORY ${old} RESULT_VARIABLE failed)
    endif()
    if(failed)
        message(FATAL_ERROR "Can't export ${sha} from Git")
    endif()
endif()
file(GLOB old_sources ${old}/src/*.c ${old}/src/widgets/*.c)

foreach(FMT MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888)
    string(TOLOWER ${FMT} fmt)
    set(assets "")
    foreach(a font wide image rle alpha pal4 pal8r argb mask)
        list(APPEND assets ${CMAKE_CURRENT_BINARY_DIR}/../${fmt}/test_${a}_all.c)
    endforeach()
    set_source_files_properties(${assets} PROPERTIES GENERATED TRUE)

    add_library(mui_baseline_${fmt} STATIC EXCLUDE_FROM_ALL ${old_sources})
    target_include_directories(mui_baseline_${fmt} PUBLIC ${old}/include)
    target_compile_definitions(mui_baseline_${fmt} PUBLIC MUI_FORMAT=MUI_FMT_${FMT})

    foreach(version new old)
        add_executable(compare_draw_${version}_${fmt} draw.c ${assets})
        add_executable(compare_widgets_${version}_${fmt} ../fuzz.c ${assets})
        foreach(program compare_draw_${version}_${fmt} compare_widgets_${version}_${fmt})
            add_dependencies(${program} test_${fmt})        # which bakes the assets
            if(version STREQUAL "new")
                target_link_libraries(${program} mui_${fmt})
                target_include_directories(${program} PRIVATE ${PROJECT_SOURCE_DIR}/src)
            else()
                target_link_libraries(${program} mui_baseline_${fmt})
                target_include_directories(${program} PRIVATE ${old}/src)
            endif()
        endforeach()
    endforeach()

    foreach(run "draw|draw|20000|500|" "widgets|widgets|2000|100|compare" "widgets_no_memory|widgets|2000|100|compare-no-memory")
        string(REPLACE "|" ";" run "${run}")
        list(GET run 0 name)
        list(GET run 1 program)
        list(GET run 2 count)
        list(GET run 3 every)
        list(GET run 4 mode)
        add_test(NAME compare_${name}_${fmt} COMMAND ${CMAKE_COMMAND} -DNEW=$<TARGET_FILE:compare_${program}_new_${fmt}>
                 -DOLD=$<TARGET_FILE:compare_${program}_old_${fmt}> -DSEEDS=${MUI_COMPARE_SEEDS} -DCOUNT=${count} -DEVERY=${every}
                 -DMODE=${mode} -P ${CMAKE_CURRENT_SOURCE_DIR}/run.cmake)
    endforeach()
endforeach()
