# SPDX-License-Identifier: Apache-2.0
# One library and one test binary for each pixel format.

# sized(<dir> <name>) writes <dir>/<name>_all.c: the baked file plus <name>_size.
function(sized dir name)
    add_custom_command(OUTPUT ${dir}/${name}_all.c
        COMMAND ${CMAKE_COMMAND} -DIN=${dir}/${name}.c -DNAME=${name} -DOUT=${dir}/${name}_all.c
                -P ${PROJECT_SOURCE_DIR}/tools/with_size.cmake
        DEPENDS ${dir}/${name}.c ${PROJECT_SOURCE_DIR}/tools/with_size.cmake VERBATIM)
endfunction()

find_package(Threads REQUIRED)

foreach(FMT MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888)
    string(TOLOWER ${FMT} fmt)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${fmt})
    file(MAKE_DIRECTORY ${dir})

    # A format that differs from this build's, to test that it is refused
    if(FMT STREQUAL "RGB888")
        set(other gray8)
    else()
        set(other rgb888)
    endif()

    bake(${dir}/test_font.c font ${FONT} 14 4 test_font)
    bake(${dir}/test_wide.c font ${FONT} 14 4 test_wide --ranges ascii,latin1 --kern)
    bake(${dir}/test_image.c image ${PNG} native ${fmt} test_image)
    bake(${dir}/test_rle.c image ${PNG} native ${fmt} test_rle --rle)
    bake(${dir}/test_alpha.c image ${PNG} native-alpha ${fmt} test_alpha)
    bake(${dir}/test_pal4.c image ${PNG} p4 ${fmt} test_pal4)
    bake(${dir}/test_pal8r.c image ${PNG} p8 ${fmt} test_pal8r --rle)
    bake(${dir}/test_argb.c image ${PNG} argb ${fmt} test_argb)
    bake(${dir}/test_mask.c image ${PNG} a4 ${fmt} test_mask --rle)
    bake(${dir}/test_other.c image ${PNG} native ${other} test_other)
    set(assets test_font test_wide test_image test_rle test_alpha test_pal4 test_pal8r test_argb test_mask test_other)
    if(FMT STREQUAL "RGB565")
        # the opposite byte order from the build's
        bake(${dir}/test_swap.c image ${PNG} native rgb565swap test_swap)
        list(APPEND assets test_swap)
    endif()

    set(sources test_main.c)
    foreach(a ${assets})
        sized(${dir} ${a})
        list(APPEND sources ${dir}/${a}_all.c)
    endforeach()

    mui_add_library(mui_${fmt} ${FMT})
    add_executable(test_${fmt} ${sources})
    target_link_libraries(test_${fmt} mui_${fmt})
    mui_add_rt(mui_rt_${fmt} mui_${fmt})
    add_executable(test_rt_${fmt} test_rt.c ${dir}/test_font_all.c)
    target_link_libraries(test_rt_${fmt} mui_rt_${fmt})
    target_compile_definitions(test_rt_${fmt} PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
    add_test(NAME rt_${fmt} COMMAND test_rt_${fmt})
    add_test(NAME ${fmt} COMMAND test_${fmt})
    set(golden ${CMAKE_CURRENT_SOURCE_DIR}/golden/${fmt}.txt)
    if(EXISTS ${golden})
        file(STRINGS ${golden} golden_hash LIMIT_COUNT 1)
        target_compile_definitions(test_${fmt} PRIVATE GOLDEN_HASH=${golden_hash}u)
    endif()
    # Drawing lines on request: the same tests, then its own test, and a benchmark
    mui_add_library(mui_scan_${fmt} ${FMT})
    target_compile_definitions(mui_scan_${fmt} PUBLIC MUI_USE_SCAN=1)
    add_executable(test_scan_main_${fmt} ${sources})
    target_link_libraries(test_scan_main_${fmt} mui_scan_${fmt})
    target_compile_definitions(test_scan_main_${fmt} PRIVATE GOLDEN_HASH=${golden_hash}u)
    add_test(NAME scan_main_${fmt} COMMAND test_scan_main_${fmt})
    list(REMOVE_ITEM sources test_main.c)
    foreach(program test_scan bench_scan)
        add_executable(${program}_${fmt} ${program}.c ${sources})
        target_link_libraries(${program}_${fmt} mui_scan_${fmt} Threads::Threads)
    endforeach()
    list(PREPEND sources test_main.c)
    add_test(NAME scan_${fmt} COMMAND test_scan_${fmt})
    if(FMT STREQUAL "RGB565")         # the same tests without the touch options
        mui_add_library(mui_touch_off ${FMT})
        target_compile_definitions(mui_touch_off PUBLIC MUI_USE_TOUCH_EXTRAS=0 MUI_USE_FLICK=0)
        add_executable(test_touch_off ${sources})
        target_link_libraries(test_touch_off mui_touch_off)
        target_compile_definitions(test_touch_off PRIVATE GOLDEN_HASH=${golden_hash}u)
        add_test(NAME touch_off COMMAND test_touch_off)
    endif()
endforeach()

# ---------------------------------------------------------------- extra tests

# The out-of-memory test, for each format: every widget, with each allocation
# failing in turn. Build with a sanitizer to get the most out of it.
foreach(FMT MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888)
    string(TOLOWER ${FMT} fmt)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${fmt})
    add_executable(alloc_${fmt} test_alloc.c ${dir}/test_font_all.c ${dir}/test_image_all.c ${dir}/test_rle_all.c
        ${dir}/test_alpha_all.c ${dir}/test_pal4_all.c ${dir}/test_argb_all.c ${dir}/test_mask_all.c)
    target_link_libraries(alloc_${fmt} mui_${fmt})
    add_test(NAME alloc_${fmt} COMMAND alloc_${fmt})
endforeach()

# Text in every band height and from every row and column, for each format
foreach(FMT MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888)
    string(TOLOWER ${FMT} fmt)
    add_executable(test_text_bands_${fmt} test_text_bands.c ${CMAKE_CURRENT_BINARY_DIR}/${fmt}/test_wide_all.c)
    target_link_libraries(test_text_bands_${fmt} mui_${fmt})
    add_test(NAME text_bands_${fmt} COMMAND test_text_bands_${fmt})
endforeach()

# Starting with buffers, with an allocator, and with both. The library is built
# without malloc(), as a firmware is.
file(GLOB MUI_CORE_SOURCES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/src/*.c ${PROJECT_SOURCE_DIR}/src/widgets/*.c)
foreach(FMT MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888)
    string(TOLOWER ${FMT} fmt)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${fmt})
    add_executable(test_begin_${fmt} test_begin.c ${MUI_CORE_SOURCES} ${dir}/test_font_all.c ${dir}/test_rle_all.c)
    target_include_directories(test_begin_${fmt} PRIVATE ${PROJECT_SOURCE_DIR}/include)
    target_compile_definitions(test_begin_${fmt} PRIVATE MUI_FORMAT=MUI_FMT_${FMT})
    if(FMT STREQUAL "RGB888")
        target_compile_definitions(test_begin_${fmt} PRIVATE MUI_USE_SCAN=1)
    endif()
    add_test(NAME begin_${fmt} COMMAND test_begin_${fmt})
endforeach()

# The random API fuzzer, for each format. Some of its allocations fail, and it
# checks that nothing leaks. Build with a sanitizer to get the most out of it.
# Every 5 steps it also checks that the picture equals a redraw of the whole screen.
option(MUI_FUZZ_LONG "The fuzz tests compare the picture with a full redraw after every step" OFF)
if(MUI_FUZZ_LONG)
    set(fuzz_check 1)
else()
    set(fuzz_check 5)
endif()
foreach(FMT MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888)
    string(TOLOWER ${FMT} fmt)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${fmt})
    add_executable(fuzz_${fmt} fuzz.c ${dir}/test_font_all.c ${dir}/test_image_all.c)
    target_link_libraries(fuzz_${fmt} mui_${fmt})
    target_include_directories(fuzz_${fmt} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    foreach(seed 1 2 3)
        add_test(NAME fuzz_${fmt}_${seed} COMMAND fuzz_${fmt} ${seed} 4000 ${fuzz_check})
    endforeach()
endforeach()

# The drawing against an older version of the library
add_subdirectory(compare)

# Turning off any one widget must still build and link. This compiles the library
# once for each widget, so it is off by default: -DMUI_BUILD_MATRIX=ON
option(MUI_BUILD_MATRIX "Build the library once with each widget turned off" OFF)
if(MUI_BUILD_MATRIX)
    file(GLOB MUI_SOURCES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/src/*.c ${PROJECT_SOURCE_DIR}/src/widgets/*.c)
    foreach(W NONE LABEL BUTTON IMAGE PANEL SEPARATOR PROGRESS SLIDER TOGGLE CHECKBOX RADIO
              TEXTFIELD LISTBOX COMBOBOX SCROLLBAR TOOLTIP GRID SCROLLVIEW FLEX TEXTAREA ARC SPINNER ROLLER CHART DIALOG TABVIEW KEYBOARD)
        add_library(mui_no_${W} STATIC ${MUI_SOURCES})
        target_include_directories(mui_no_${W} PUBLIC ${PROJECT_SOURCE_DIR}/include)
        target_compile_definitions(mui_no_${W} PUBLIC MUI_FORMAT=MUI_FMT_RGB565 MUI_USE_${W}=0)
        add_executable(matrix_${W} matrix_main.c)
        target_link_libraries(matrix_${W} mui_no_${W})
        add_test(NAME matrix_${W} COMMAND matrix_${W})
    endforeach()
endif()

# The files that the feature table makes match it
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    add_test(NAME features_current COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/gen_features.py --check)
endif()

# The rules of the feature switches: <name>|<list box, combo box, pages, scripts, timers>|<switches>
foreach(case "default|11111|" "need_off|00111|MUI_USE_LISTBOX=0" "chain_off|11000|MUI_USE_PAGES=0" "all_off|00000|MUI_USE_ALL=0"
        "list|11111|MUI_USE_ALL=0,MUI_USE_COMBOBOX=1,MUI_USE_TIMERS=1" "listbox_only|10000|MUI_USE_ALL=0,MUI_USE_LISTBOX=1")
    string(REPLACE "|" ";" parts "${case}")
    list(GET parts 0 name)
    list(GET parts 1 want)
    list(GET parts 2 defs)
    string(REPLACE "," ";" defs "${defs}")
    add_executable(test_features_${name} test_features.c)
    target_include_directories(test_features_${name} PRIVATE ${PROJECT_SOURCE_DIR}/include)
    target_compile_definitions(test_features_${name} PRIVATE WANT=1${want} ${defs})
    add_test(NAME features_${name} COMMAND test_features_${name})
endforeach()
# Two switches that contradict each other stop the build, with their names
add_test(NAME features_contradiction COMMAND ${CMAKE_C_COMPILER} -I${PROJECT_SOURCE_DIR}/include -DWANT=0
    -DMUI_USE_LISTBOX=0 -DMUI_USE_COMBOBOX=1 -c ${CMAKE_CURRENT_SOURCE_DIR}/test_features.c)
set_tests_properties(features_contradiction PROPERTIES
    PASS_REGULAR_EXPRESSION "MUI_USE_COMBOBOX needs MUI_USE_LISTBOX, which you set to 0")

# The Cortex-M0 size check needs clang and llvm-size. It adds a ctest test.
find_program(MUI_CLANG clang HINTS "$ENV{VCINSTALLDIR}/Tools/Llvm/x64/bin" "$ENV{ProgramFiles}/LLVM/bin")
find_program(MUI_LLVM_SIZE llvm-size HINTS "$ENV{VCINSTALLDIR}/Tools/Llvm/x64/bin" "$ENV{ProgramFiles}/LLVM/bin")
# The budgets hold for clang 22.1, because other versions make code of another size. Without a
# budget, the tests print the size, and CTest lists them as skipped.
set(clang_budgets 0 0)
if(MUI_CLANG)
    execute_process(COMMAND ${MUI_CLANG} --version OUTPUT_VARIABLE clang_version ERROR_QUIET)
    if(clang_version MATCHES "clang version 22\\.1\\.")
        set(clang_budgets 49800 29050)
    endif()
endif()
list(GET clang_budgets 0 budget)
set(MUI_M0_BUDGET ${budget} CACHE STRING "Largest allowed flash use, in bytes, with every feature on. 0 only reports the size.")
if(MUI_CLANG AND MUI_LLVM_SIZE)
    add_test(NAME size_m0 COMMAND ${CMAKE_COMMAND}
        -DCLANG=${MUI_CLANG} -DSIZE_TOOL=${MUI_LLVM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/m0 -DBUDGET=${MUI_M0_BUDGET}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/size_m0.cmake)
    set_tests_properties(size_m0 PROPERTIES SKIP_REGULAR_EXPRESSION "\\(budget 0\\)")
    # The same library with every modern feature turned off, to keep the small build small.
    list(GET clang_budgets 1 budget)
    set(MUI_M0_LEAN_BUDGET ${budget} CACHE STRING "Largest allowed flash use, in bytes, for the lean Cortex-M0 build")
    set(lean "")
    foreach(F AA STYLES SHADOW OPACITY ANIM FLICK GESTURES MULTITOUCH TOUCH_EXTRAS IMG_SCALE IMG_NINE PAGES
              FLEX TEXTAREA ARC SPINNER ROLLER CHART DIALOG TABVIEW KEYBOARD)
        list(APPEND lean -DMUI_USE_${F}=0)
    endforeach()
    add_test(NAME size_m0_lean COMMAND ${CMAKE_COMMAND}
        -DCLANG=${MUI_CLANG} -DSIZE_TOOL=${MUI_LLVM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        "-DDEFINES=${lean}" -DLABEL=" (lean)"
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/m0_lean -DBUDGET=${MUI_M0_LEAN_BUDGET}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/size_m0.cmake)
    set_tests_properties(size_m0_lean PROPERTIES SKIP_REGULAR_EXPRESSION "\\(budget 0\\)")
endif()

# A mutation fuzzer for the parser, the screen compiler, and the runtime.
foreach(FMT MONO1 RGB565 ARGB8888)
    string(TOLOWER ${FMT} fmt)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${fmt})
    add_executable(fuzz_rt_${fmt} fuzz_rt.c ${dir}/test_font_all.c)
    target_link_libraries(fuzz_rt_${fmt} mui_rt_${fmt})
    foreach(seed 1 2 3)
        add_test(NAME fuzz_rt_${fmt}_${seed} COMMAND fuzz_rt_${fmt} ${seed} 3000)
    endforeach()
endforeach()


# The examples of docs/RUNTIME_EXAMPLES.md: each file in examples/runtime/snippets runs.
add_executable(test_rt_examples test_rt_examples.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c)
target_link_libraries(test_rt_examples mui_rt_rgb565)
target_compile_definitions(test_rt_examples PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
add_test(NAME rt_examples COMMAND test_rt_examples)

# The same examples with link-time optimization, as docs/RUNTIME.md recommends.
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported LANGUAGES C)
if(ipo_supported)
    mui_add_library(mui_lto RGB565)
    mui_add_rt(mui_rt_lto mui_lto)
    add_executable(test_rt_lto test_rt_examples.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c
        ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c)
    target_link_libraries(test_rt_lto mui_rt_lto)
    target_compile_definitions(test_rt_lto PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
    set_property(TARGET mui_lto mui_rt_lto test_rt_lto PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
    add_test(NAME rt_lto COMMAND test_rt_lto)
endif()

# The table that describes the language names only what the compiler knows.
add_executable(test_rt_lang test_rt_lang.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_rt_lang.c)
target_include_directories(test_rt_lang PRIVATE ${PROJECT_SOURCE_DIR}/rt/include)
target_compile_definitions(test_rt_lang PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
if(MSVC)
    target_compile_definitions(test_rt_lang PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME rt_lang COMMAND test_rt_lang)

# A VM without `float`, and the compiler option that goes with it.
add_executable(test_sc_nofloat test_sc_nofloat.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c
    ${PROJECT_SOURCE_DIR}/rt/src/mui_sc_vm.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_emit.c
    ${PROJECT_SOURCE_DIR}/rt/tools/mui_rt_target_tables.c)
target_include_directories(test_sc_nofloat PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/rt/src ${PROJECT_SOURCE_DIR}/rt/sc ${PROJECT_SOURCE_DIR}/rt/include)
target_compile_definitions(test_sc_nofloat PRIVATE MUI_USE_FLOAT=0)
if(MSVC)
    target_compile_definitions(test_sc_nofloat PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME sc_nofloat COMMAND test_sc_nofloat)

# Bundles, compiled screens, scripts, assets, and themes.
foreach(FMT MONO1 RGB565)
    string(TOLOWER ${FMT} fmt)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${fmt})
    add_executable(test_bundle_${fmt} test_bundle.c)
    target_link_libraries(test_bundle_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_bundle_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME bundle_${fmt} COMMAND test_bundle_${fmt})
    add_executable(test_rt_screen_${fmt} test_rt_screen.c ${dir}/test_font_all.c)
    target_link_libraries(test_rt_screen_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_rt_screen_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME rt_screen_${fmt} COMMAND test_rt_screen_${fmt})
    add_executable(test_rt_template_${fmt} test_rt_template.c)
    target_link_libraries(test_rt_template_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_rt_template_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME rt_template_${fmt} COMMAND test_rt_template_${fmt})
    add_executable(test_rt_sc_${fmt} test_rt_sc.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c)
    target_link_libraries(test_rt_sc_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_rt_sc_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME rt_sc_${fmt} COMMAND test_rt_sc_${fmt})
    add_executable(test_rt_assets_${fmt} test_rt_assets.c
        ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c)
    target_link_libraries(test_rt_assets_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_rt_assets_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME rt_assets_${fmt} COMMAND test_rt_assets_${fmt})
    add_executable(test_rt_theme_${fmt} test_rt_theme.c)
    target_link_libraries(test_rt_theme_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_rt_theme_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME rt_theme_${fmt} COMMAND test_rt_theme_${fmt})
endforeach()

# `mui_rt_begin()` with buffers, with an allocator, and with both, and with what goes
# wrong. As in a firmware, the core has no malloc().
foreach(FMT MONO1 RGB565)
    string(TOLOWER ${FMT} fmt)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${fmt})
    file(GLOB MUI_RT_SOURCES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/rt/src/*.c)
    add_executable(test_rt_begin_${fmt} test_rt_begin.c ${MUI_CORE_SOURCES} ${MUI_RT_SOURCES} ${dir}/test_font_all.c
        ${dir}/test_image_all.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c)
    target_include_directories(test_rt_begin_${fmt} PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/rt/include)
    target_compile_definitions(test_rt_begin_${fmt} PRIVATE MUI_FORMAT=MUI_FMT_${FMT})
    add_test(NAME rt_begin_${fmt} COMMAND test_rt_begin_${fmt})
endforeach()

# A firmware that leaves features out refuses a screen that needs them. The test runs
# with every feature, and with all of the optional ones off.
add_executable(test_rt_feature_full test_rt_feature.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c)
target_link_libraries(test_rt_feature_full mui_rt_rgb565)
target_compile_definitions(test_rt_feature_full PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}" $<$<C_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>)
add_test(NAME rt_feature_full COMMAND test_rt_feature_full)
set(bare MUI_USE_STYLES=0 MUI_USE_SHADOW=0 MUI_USE_OPACITY=0 MUI_USE_TOUCH_EXTRAS=0 MUI_USE_PAGES=0 MUI_USE_FLEX=0 MUI_USE_GRID=0)
mui_add_library(mui_bare RGB565)
target_compile_definitions(mui_bare PUBLIC ${bare})
mui_add_rt(mui_rt_bare mui_bare)
add_executable(test_rt_feature_bare test_rt_feature.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c)
target_link_libraries(test_rt_feature_bare mui_rt_bare)
target_compile_definitions(test_rt_feature_bare PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}" $<$<C_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>)
add_test(NAME rt_feature_bare COMMAND test_rt_feature_bare)

# Scripts that need timers, animation, or bindings are refused when the firmware leaves them out.
add_executable(test_rt_sc_feature_full test_rt_sc_feature.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c)
target_link_libraries(test_rt_sc_feature_full mui_rt_rgb565)
target_compile_definitions(test_rt_sc_feature_full PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
add_test(NAME rt_sc_feature_full COMMAND test_rt_sc_feature_full)
mui_add_library(mui_part RGB565)
target_compile_definitions(mui_part PUBLIC MUI_USE_ANIM=0)
mui_add_rt(mui_rt_part mui_part)
target_compile_definitions(mui_rt_part PUBLIC MUI_USE_TIMERS=0 MUI_USE_ASSETS=0 MUI_USE_STRINGS=0 MUI_USE_TEMPLATES=0)
add_executable(test_rt_sc_feature_part test_rt_sc_feature.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c)
target_link_libraries(test_rt_sc_feature_part mui_rt_part)
target_compile_definitions(test_rt_sc_feature_part PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
add_test(NAME rt_sc_feature_part COMMAND test_rt_sc_feature_part)

# The attribute tables in docs/RUNTIME_TAGS.md come from the schema table.
add_executable(mui_rt_schema_md ${PROJECT_SOURCE_DIR}/rt/tools/mui_rt_schema_md.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_rt_schema.c)
target_include_directories(mui_rt_schema_md PRIVATE ${PROJECT_SOURCE_DIR}/rt/include)
add_test(NAME schema_doc COMMAND mui_rt_schema_md ${PROJECT_SOURCE_DIR}/docs/RUNTIME_TAGS.md)

# The documents on docs/RUNTIME_EXAMPLES.md are the files in examples/runtime/snippets.
add_test(NAME examples_doc COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_snippets.cmake)

# The bundle of tests/arm_rt, which is C so that a firmware can link it, is what the tools make now.
add_executable(test_arm_app arm_rt/make_app.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c)
target_link_libraries(test_arm_app PRIVATE mui_rt_rgb565)
add_test(NAME arm_app COMMAND test_arm_app ${CMAKE_CURRENT_SOURCE_DIR}/arm_rt/app.h)

# The size of a Cortex-M0+ firmware with the runtime and the script engine,
# with arm-none-eabi-gcc. Set MUI_ARM_GCC if the compiler isn't on the PATH.
# The budgets hold for GCC 13.3, because other versions make code of another size. Without a
# budget, the two tests that can have one print the size, and CTest lists them as skipped.
find_program(MUI_ARM_GCC arm-none-eabi-gcc)
find_program(MUI_ARM_SIZE arm-none-eabi-size HINTS ${MUI_ARM_GCC}/..)
set(arm_budgets 0 0 0 0)
if(MUI_ARM_GCC)
    execute_process(COMMAND ${MUI_ARM_GCC} -dumpfullversion OUTPUT_VARIABLE arm_version OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(arm_version MATCHES "^13\\.3\\.")
        set(arm_budgets 42500 2200 39000 2168)
    endif()
endif()
list(GET arm_budgets 0 budget)
set(MUI_SC_FLASH_BUDGET ${budget} CACHE STRING "Largest allowed flash use, in bytes, for the muis firmware")
list(GET arm_budgets 1 budget)
set(MUI_SC_RAM_BUDGET ${budget} CACHE STRING "Largest allowed RAM use, in bytes, for the muis firmware")
list(GET arm_budgets 2 budget)
set(MUI_SC_LEAN_FLASH_BUDGET ${budget} CACHE STRING "Largest allowed flash use, in bytes, for the lean muis firmware")
list(GET arm_budgets 3 budget)
set(MUI_SC_LEAN_RAM_BUDGET ${budget} CACHE STRING "Largest allowed RAM use, in bytes, for the lean muis firmware")
if(MUI_ARM_GCC AND MUI_ARM_SIZE)
    # tests/arm_rt with two widgets, as a small product has: <name>|<definitions>|<LTO>. The first gives
    # the library buffers. `heap` gives it an allocator.
    set(small "")
    foreach(W IMAGE PANEL SEPARATOR PROGRESS SLIDER TOGGLE CHECKBOX RADIO TEXTFIELD TEXTAREA KEYBOARD LISTBOX COMBOBOX ROLLER
              SCROLLVIEW SCROLLBAR GRID FLEX TABVIEW DIALOG TOOLTIP ARC SPINNER CHART)
        list(APPEND small -DMUI_USE_${W}=0)
    endforeach()
    set(lean "ASSETS=0,STYLES=0,TOUCH_EXTRAS=0")
    set(groups_off "STRINGS=0,TEMPLATES=0,ASSETS=0")
    foreach(build "muis||" "muis_heap|HEAP|" "muis_lean|${lean}|" "muis_groups_off|${groups_off}|"
            "muis_groups_off_nofloat|${groups_off},FLOAT=0|" "muis_nofloat|FLOAT=0|" "muis_lean_nofloat|${lean},FLOAT=0|"
            "muis_lto||ON" "muis_lto_nofloat|FLOAT=0|ON")
        string(REPLACE "|" ";" parts "${build}")
        list(GET parts 0 name)
        list(GET parts 1 defs)
        list(GET parts 2 lto)
        string(REPLACE "," ";" defs "${defs}")
        list(TRANSFORM defs PREPEND "-DMUI_USE_")
        string(REPLACE "-DMUI_USE_HEAP" "-DMUI_ARM_HEAP=1" defs "${defs}")
        set(flash_budget 0)
        set(ram_budget 0)
        if(name STREQUAL "muis")
            set(flash_budget ${MUI_SC_FLASH_BUDGET})
            set(ram_budget ${MUI_SC_RAM_BUDGET})
        elseif(name STREQUAL "muis_lean")
            set(flash_budget ${MUI_SC_LEAN_FLASH_BUDGET})
            set(ram_budget ${MUI_SC_LEAN_RAM_BUDGET})
        endif()
        add_test(NAME size_${name}_m0 COMMAND ${CMAKE_COMMAND}
            -DGCC=${MUI_ARM_GCC} -DSIZE_TOOL=${MUI_ARM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/${name}_m0 -DFLASH_BUDGET=${flash_budget} -DRAM_BUDGET=${ram_budget}
            -DNAME=${name} "-DDEFS=${small};${defs}" -DLTO=${lto} -P ${CMAKE_CURRENT_SOURCE_DIR}/size_engine_m0.cmake)
        if(name STREQUAL "muis" OR name STREQUAL "muis_lean")
            set_tests_properties(size_${name}_m0 PROPERTIES SKIP_REGULAR_EXPRESSION
                "flash \\(budget 0\\), [0-9]+ bytes of RAM \\(budget 0\\)")
        endif()
    endforeach()

    # The switch matrix: every switch and tag of rt/tools/mui_rt_target_tables.c off alone, all off, and random sets,
    # each built with -Werror into tests/arm_rt. A switch that another needs turns it off too.
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND)
        string(REGEX REPLACE "gcc(\\.exe)?$" "" MUI_ARM_PREFIX "${MUI_ARM_GCC}")
        set(matrix ${Python3_EXECUTABLE} -B -I ${PROJECT_SOURCE_DIR}/rt/tools/size_matrix.py --gcc-prefix ${MUI_ARM_PREFIX})
        add_test(NAME switches_singles COMMAND ${matrix} singles)
        add_test(NAME switches_singles_no_engine COMMAND ${matrix} singles --no-engine)
        add_test(NAME switches_all_off COMMAND ${matrix} all-off)
        add_test(NAME switches_all_off_no_engine COMMAND ${matrix} all-off --no-engine)
        add_test(NAME switches_random COMMAND ${matrix} random --count 24 --seed 1)
        add_test(NAME switches_random_no_engine COMMAND ${matrix} random --count 24 --seed 2 --no-engine)
    endif()
endif()

# Every relative link in the README, in docs/, and in docs/guide/ points at a
# file that exists, and every #anchor matches a heading.
add_test(NAME spdx COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_spdx.cmake)

# Studio checks its own pages with the same script.
add_test(NAME doc_links COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -DFILES=README.md,docs,docs/guide
         -P ${CMAKE_CURRENT_SOURCE_DIR}/check_links.cmake)

# The programs of docs/guide. Each one returns 0 if it does what the text says.
set(GUIDE_FONT ${CMAKE_CURRENT_BINARY_DIR}/guide_font.c)
bake(${GUIDE_FONT} font ${FONT} 18 4 guide_font)
foreach(example ch03_thermostat ch12_level)
    add_executable(guide_${example} ${PROJECT_SOURCE_DIR}/docs/guide/examples/${example}.c)
    target_link_libraries(guide_${example} mui_rgb565)
    if(MSVC)
        target_compile_definitions(guide_${example} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME guide_${example} COMMAND guide_${example})
endforeach()
target_sources(guide_ch03_thermostat PRIVATE ${GUIDE_FONT})

# mui_bake works in a folder whose name has a space, and its pack manifest
# accepts quoted paths.
add_test(NAME bake_paths COMMAND ${CMAKE_COMMAND} -DBAKE=$<TARGET_FILE:mui_bake> -DFONT=${FONT} -DPNG=${PNG}
         "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/bake paths" -P ${CMAKE_CURRENT_SOURCE_DIR}/bake_paths.cmake)

# The link check accepts a good sample page and reports a missing file and a
# bad anchor.
add_test(NAME doc_links_selftest COMMAND ${CMAKE_COMMAND} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/doc_links_selftest
         -P ${CMAKE_CURRENT_SOURCE_DIR}/check_links_selftest.cmake)

# The typed script language: its compiler and its VM, which need nothing else from mUI.
add_executable(test_sc test_sc.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/src/mui_sc_vm.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_xml.c)
target_include_directories(test_sc PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/rt/sc ${PROJECT_SOURCE_DIR}/rt/include)
if(MSVC)
    target_compile_definitions(test_sc PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME sc COMMAND test_sc)

# The screen compiler, a host tool: check that it compiles an example.
add_test(NAME screen_tool COMMAND mui_screen ${PROJECT_SOURCE_DIR}/examples/runtime/home.screen
    ${CMAKE_CURRENT_BINARY_DIR}/home_screen.h home_screen)
# With a profile: Full compiles it, and Minimal, which has no scripts or pages, refuses it at its line.
add_test(NAME screen_tool_full COMMAND mui_screen --preset Full --limit MUI_MAX_TABS=6
    ${PROJECT_SOURCE_DIR}/examples/runtime/home.screen ${CMAKE_CURRENT_BINARY_DIR}/home_full.bin)
add_test(NAME screen_tool_minimal COMMAND mui_screen --preset Minimal
    ${PROJECT_SOURCE_DIR}/examples/runtime/home.screen ${CMAKE_CURRENT_BINARY_DIR}/home_minimal.bin)
set_tests_properties(screen_tool_minimal PROPERTIES PASS_REGULAR_EXPRESSION "home.screen: line [0-9]+: <[a-z]+>: the firmware is built with `MUI_")

# The configuration header that the tool writes: build a runtime with it, and run its screen.
set(CONF ${CMAKE_CURRENT_BINARY_DIR}/conf)
set(CONF_SCREEN ${CMAKE_CURRENT_SOURCE_DIR}/conf/panel.screen)
file(MAKE_DIRECTORY ${CONF})
add_custom_command(OUTPUT ${CONF}/mui_conf.h COMMAND mui_screen --conf ${CONF}/mui_conf.h ${CONF_SCREEN}
    DEPENDS mui_screen ${CONF_SCREEN})
add_executable(test_rt_conf test_conf.c ${CONF}/mui_conf.h ${MUI_CORE_SOURCES} ${MUI_RT_SOURCES})
target_include_directories(test_rt_conf PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/rt/include ${CONF})
target_compile_definitions(test_rt_conf PRIVATE MUI_FORMAT=MUI_FMT_RGB565 MUI_CONFIG_FILE="mui_conf.h" CONF_SCREEN="${CONF_SCREEN}")
add_test(NAME conf COMMAND test_rt_conf)
add_executable(test_rt_conf_lists test_conf.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_rle_all.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_pal4_all.c
    ${PROJECT_SOURCE_DIR}/rt/tools/mui_bundle_uses.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c)
target_link_libraries(test_rt_conf_lists mui_rt_rgb565)
add_test(NAME conf_lists COMMAND test_rt_conf_lists)
# It doesn't write over a file that it didn't make
file(WRITE ${CONF}/mine.h "/* mine */\n")
add_test(NAME conf_keeps_yours COMMAND mui_screen --conf ${CONF}/mine.h ${CONF_SCREEN})
set_tests_properties(conf_keeps_yours PROPERTIES PASS_REGULAR_EXPRESSION "didn't make it")

# The C that joins a firmware to its board file: generate it, build it, and use it.
set(BOARD_API ${CMAKE_CURRENT_BINARY_DIR}/board_api)
add_custom_command(OUTPUT ${BOARD_API}/board_api.c ${BOARD_API}/board_api.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${BOARD_API}
    COMMAND mui_board_api ${CMAKE_CURRENT_SOURCE_DIR}/board.muis ${BOARD_API}
    DEPENDS mui_board_api ${CMAKE_CURRENT_SOURCE_DIR}/board.muis)
add_executable(test_board_api test_board_api.c ${BOARD_API}/board_api.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/src/mui_sc_vm.c)
target_include_directories(test_board_api PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/rt/include ${BOARD_API})
target_compile_definitions(test_board_api PRIVATE BOARD_FILE="${CMAKE_CURRENT_SOURCE_DIR}/board.muis")
if(MSVC)
    target_compile_definitions(test_board_api PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME board_api COMMAND test_board_api)

# The C export of scripts: export a program, build it, and compare it with the VM.
set(SC_C ${CMAKE_CURRENT_BINARY_DIR}/sc_export)
set(SC_IN ${CMAKE_CURRENT_SOURCE_DIR}/sc_export)
add_custom_command(OUTPUT ${SC_C}/muis_scripts.c ${SC_C}/muis_scripts.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${SC_C}
    COMMAND mui_sc_export ${SC_C} ${SC_IN}/board.muis ${SC_IN}/global.muis ${SC_IN}/home.muis ${SC_IN}/home.screen Row=${SC_IN}/row.screen,${SC_IN}/row.muis
    DEPENDS mui_sc_export ${SC_IN}/board.muis ${SC_IN}/global.muis ${SC_IN}/home.muis ${SC_IN}/home.screen
            ${SC_IN}/row.screen ${SC_IN}/row.muis)
add_custom_command(OUTPUT ${SC_C}/board_api.c ${SC_C}/board_api.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${SC_C}
    COMMAND mui_board_api ${SC_IN}/board.muis ${SC_C}
    DEPENDS mui_board_api ${SC_IN}/board.muis)
add_executable(test_sc_export test_sc_export.c ${SC_C}/muis_scripts.c ${SC_C}/board_api.c ${PROJECT_SOURCE_DIR}/rt/src/mui_sc_vm.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_xml.c)
target_include_directories(test_sc_export PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/rt/sc ${PROJECT_SOURCE_DIR}/rt/include ${SC_C})
target_compile_definitions(test_sc_export PRIVATE SOURCE_DIR="${SC_IN}")
if(MSVC)
    target_compile_definitions(test_sc_export PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME sc_export COMMAND test_sc_export)

# The first line of each file that a tool writes says which license it has.
add_test(NAME generated_license COMMAND ${CMAKE_COMMAND} -DWORK=${CMAKE_CURRENT_BINARY_DIR}/generated_license
         -DTESTS=${CMAKE_CURRENT_SOURCE_DIR} -DEXAMPLES=${PROJECT_SOURCE_DIR}/examples/runtime
         -DSCREEN=$<TARGET_FILE:mui_screen> -DEXPORT=$<TARGET_FILE:mui_sc_export> -DBOARD=$<TARGET_FILE:mui_board_api>
         -DBAKE=$<TARGET_FILE:mui_bake> -DFONT=${FONT} -DPNG=${PNG}
         -P ${CMAKE_CURRENT_SOURCE_DIR}/check_generated.cmake)

# The compilers of screens and of bundles run on a PC, so the runtime's library lacks
# them. Every test that uses the runtime can compile its screens.
get_property(targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(name ${targets})
    if(name MATCHES "^(test_rt|fuzz_rt|test_bundle|test_arm_app)" AND NOT name STREQUAL "test_rt_lang")
        target_sources(${name} PRIVATE ${PROJECT_SOURCE_DIR}/rt/tools/mui_screen_write.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_bundle_write.c
            ${PROJECT_SOURCE_DIR}/rt/tools/mui_xml.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_rt_target_tables.c)
        if(name MATCHES "^test_rt_(mono1|gray4|gray8|rgb565|rgb888|argb8888)$")
            target_sources(${name} PRIVATE ${PROJECT_SOURCE_DIR}/rt/tools/mui_rt_schema.c)
        endif()
        if(MSVC)
            target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS)
        endif()
    endif()
endforeach()
