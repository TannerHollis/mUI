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
foreach(FMT MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888)
    string(TOLOWER ${FMT} fmt)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${fmt})
    add_executable(fuzz_${fmt} fuzz.c ${dir}/test_font_all.c ${dir}/test_image_all.c)
    target_link_libraries(fuzz_${fmt} mui_${fmt})
    foreach(seed 1 2 3)
        add_test(NAME fuzz_${fmt}_${seed} COMMAND fuzz_${fmt} ${seed} 4000)
    endforeach()
endforeach()

# Turning off any one widget must still build and link. This compiles the library
# once for each widget, so it is off by default: -DMUI_BUILD_MATRIX=ON
option(MUI_BUILD_MATRIX "Build the library once with each widget turned off" OFF)
if(MUI_BUILD_MATRIX)
    file(GLOB MUI_SOURCES CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/src/*.c ${PROJECT_SOURCE_DIR}/src/widgets/*.c)
    foreach(W NONE LABEL BUTTON IMAGE PANEL SEPARATOR PROGRESS SLIDER TOGGLE CHECKBOX RADIO
              TEXTFIELD LISTBOX COMBOBOX SCROLLBAR TOOLTIP GRID SCROLLVIEW FLEX TEXTAREA ARC SPINNER ROLLER CHART DIALOG TABVIEW KEYBOARD)
        add_library(mui_no_${W} STATIC ${MUI_SOURCES})
        target_include_directories(mui_no_${W} PUBLIC ${PROJECT_SOURCE_DIR}/include)
        target_compile_definitions(mui_no_${W} PUBLIC MUI_FORMAT=MUI_FMT_RGB565 MUI_CFG_STDLIB_ALLOC=1 MUI_USE_${W}=0)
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
set(MUI_M0_BUDGET 0 CACHE STRING "Largest allowed flash use, in bytes, with every feature on. 0 only reports the size.")
if(MUI_CLANG AND MUI_LLVM_SIZE)
    add_test(NAME size_m0 COMMAND ${CMAKE_COMMAND}
        -DCLANG=${MUI_CLANG} -DSIZE_TOOL=${MUI_LLVM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/m0 -DBUDGET=${MUI_M0_BUDGET}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/size_m0.cmake)
    # The same library with every modern feature turned off, to keep the small build small.
    set(MUI_M0_LEAN_BUDGET 30000 CACHE STRING "Largest allowed flash use, in bytes, for the lean Cortex-M0 build")
    set(lean "")
    foreach(F AA STYLES SHADOW OPACITY ANIM FLICK GESTURES MULTITOUCH TOUCH_EXTRAS IMG_SCALE IMG_NINE
              FLEX TEXTAREA ARC SPINNER ROLLER CHART DIALOG TABVIEW KEYBOARD)
        list(APPEND lean -DMUI_USE_${F}=0)
    endforeach()
    add_test(NAME size_m0_lean COMMAND ${CMAKE_COMMAND}
        -DCLANG=${MUI_CLANG} -DSIZE_TOOL=${MUI_LLVM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        "-DDEFINES=${lean}" -DLABEL=" (lean)"
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/m0_lean -DBUDGET=${MUI_M0_LEAN_BUDGET}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/size_m0.cmake)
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
mui_add_rt_sc(mui_rt_sc_examples mui_rt_rgb565)
add_executable(test_rt_examples test_rt_examples.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c)
target_link_libraries(test_rt_examples mui_rt_sc_examples)
target_compile_definitions(test_rt_examples PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
add_test(NAME rt_examples COMMAND test_rt_examples)

# The same examples with link-time optimization, as docs/RUNTIME.md recommends.
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported LANGUAGES C)
if(ipo_supported)
    mui_add_library(mui_lto RGB565)
    mui_add_rt(mui_rt_lto mui_lto)
    mui_add_rt_sc(mui_rt_sc_lto mui_rt_lto)
    add_executable(test_rt_lto test_rt_examples.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c
        ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c)
    target_link_libraries(test_rt_lto mui_rt_sc_lto)
    target_compile_definitions(test_rt_lto PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
    set_property(TARGET mui_lto mui_rt_lto mui_rt_sc_lto test_rt_lto PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
    add_test(NAME rt_lto COMMAND test_rt_lto)
endif()

# The table that describes the language names only what the compiler knows.
add_executable(test_rt_lang test_rt_lang.c ${PROJECT_SOURCE_DIR}/rt/src/mui_rt_lang.c)
target_include_directories(test_rt_lang PRIVATE ${PROJECT_SOURCE_DIR}/rt/include)
target_compile_definitions(test_rt_lang PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
if(MSVC)
    target_compile_definitions(test_rt_lang PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME rt_lang COMMAND test_rt_lang)

# A VM without `float`, and the compiler option that goes with it.
add_executable(test_sc_nofloat test_sc_nofloat.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_vm.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_emit.c
    ${PROJECT_SOURCE_DIR}/rt/src/mui_rt_target_tables.c)
target_include_directories(test_sc_nofloat PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/rt/sc ${PROJECT_SOURCE_DIR}/rt/include)
target_compile_definitions(test_sc_nofloat PRIVATE MUI_USE_FLOAT=0)
if(MSVC)
    target_compile_definitions(test_sc_nofloat PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
add_test(NAME sc_nofloat COMMAND test_sc_nofloat)

# Bundles, compiled screens, scripts, assets, and themes.
foreach(FMT MONO1 RGB565)
    string(TOLOWER ${FMT} fmt)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${fmt})
    add_executable(test_bundle_${fmt} test_bundle.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_bundle_write.c
        ${PROJECT_SOURCE_DIR}/rt/tools/mui_screen_write.c)
    target_link_libraries(test_bundle_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_bundle_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME bundle_${fmt} COMMAND test_bundle_${fmt})
    add_executable(test_rt_screen_${fmt} test_rt_screen.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_screen_write.c
        ${PROJECT_SOURCE_DIR}/rt/tools/mui_bundle_write.c ${dir}/test_font_all.c)
    target_link_libraries(test_rt_screen_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_rt_screen_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME rt_screen_${fmt} COMMAND test_rt_screen_${fmt})
    add_executable(test_rt_template_${fmt} test_rt_template.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_screen_write.c
        ${PROJECT_SOURCE_DIR}/rt/tools/mui_bundle_write.c)
    target_link_libraries(test_rt_template_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_rt_template_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME rt_template_${fmt} COMMAND test_rt_template_${fmt})
    add_executable(test_rt_sc_${fmt} test_rt_sc.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_bundle_write.c
        ${PROJECT_SOURCE_DIR}/rt/sc/mui_rt_sc.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_vm.c)
    target_include_directories(test_rt_sc_${fmt} PRIVATE ${PROJECT_SOURCE_DIR}/rt/sc)
    target_link_libraries(test_rt_sc_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_rt_sc_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME rt_sc_${fmt} COMMAND test_rt_sc_${fmt})
    add_executable(test_rt_assets_${fmt} test_rt_assets.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_bundle_write.c
        ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_vm.c)
    target_include_directories(test_rt_assets_${fmt} PRIVATE ${PROJECT_SOURCE_DIR}/rt/sc)
    target_link_libraries(test_rt_assets_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_rt_assets_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME rt_assets_${fmt} COMMAND test_rt_assets_${fmt})
    add_executable(test_rt_theme_${fmt} test_rt_theme.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_screen_write.c
        ${PROJECT_SOURCE_DIR}/rt/tools/mui_bundle_write.c)
    target_link_libraries(test_rt_theme_${fmt} mui_rt_${fmt})
    if(MSVC)
        target_compile_definitions(test_rt_theme_${fmt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    add_test(NAME rt_theme_${fmt} COMMAND test_rt_theme_${fmt})
endforeach()

# A firmware that leaves features out refuses a screen that needs them. The test runs
# with every feature, and with all of the optional ones off.
# The memory of each feature, in each profile and in mixes that send the
# library's kinds to different places: each build has its own copy of
# mui_rt_mem.c, which takes the place of the library's.
set(mem_builds
    "constrained|MUI_RT_MEM_PROFILE=MUI_RT_MEM_CONSTRAINED"
    "standard|MUI_RT_MEM_PROFILE=MUI_RT_MEM_STANDARD"
    "dynamic|MUI_RT_MEM_PROFILE=MUI_RT_MEM_DYNAMIC"
    "static_screen|MUI_RT_MEM_PROFILE=MUI_RT_MEM_DYNAMIC,MUI_RT_MEM_SCREEN=MUI_RT_MEM_STATIC"
    "alloc_image|MUI_RT_MEM_PROFILE=MUI_RT_MEM_CONSTRAINED,MUI_RT_MEM_IMAGE=MUI_RT_MEM_ALLOC,MUI_RT_MEM_STORAGE=MUI_RT_MEM_ALLOC"
    "no_heap|MUI_RT_MEM_PROFILE=MUI_RT_MEM_STANDARD")
foreach(build ${mem_builds})
    string(REPLACE "|" ";" parts "${build}")
    string(REPLACE "," ";" parts "${parts}")
    list(GET parts 0 m)
    list(REMOVE_AT parts 0)
    add_executable(test_rt_mem_${m} test_rt_mem.c ${PROJECT_SOURCE_DIR}/rt/src/mui_rt_mem.c
        ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c)
    target_link_libraries(test_rt_mem_${m} mui_rt_rgb565)
    target_compile_definitions(test_rt_mem_${m} PRIVATE ${parts} MUI_RT_MEM_SCREEN_SIZE=16384)
    add_test(NAME rt_mem_${m} COMMAND test_rt_mem_${m})
endforeach()
# A board with no malloc(): the library's MUI_CFG_STDLIB_ALLOC=1 is taken away
# again, after the definitions, for this test's own files
target_compile_options(test_rt_mem_no_heap PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/U,-U>MUI_CFG_STDLIB_ALLOC)

add_executable(test_rt_feature_full test_rt_feature.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c)
target_link_libraries(test_rt_feature_full mui_rt_rgb565)
target_include_directories(test_rt_feature_full PRIVATE ${PROJECT_SOURCE_DIR}/rt/sc)
target_compile_definitions(test_rt_feature_full PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}" $<$<C_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>)
add_test(NAME rt_feature_full COMMAND test_rt_feature_full)
set(bare MUI_USE_STYLES=0 MUI_USE_SHADOW=0 MUI_USE_OPACITY=0 MUI_USE_TOUCH_EXTRAS=0 MUI_USE_PAGES=0 MUI_USE_FLEX=0 MUI_USE_GRID=0)
mui_add_library(mui_bare RGB565)
target_compile_definitions(mui_bare PUBLIC ${bare})
mui_add_rt(mui_rt_bare mui_bare)
add_executable(test_rt_feature_bare test_rt_feature.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c)
target_link_libraries(test_rt_feature_bare mui_rt_bare)
target_include_directories(test_rt_feature_bare PRIVATE ${PROJECT_SOURCE_DIR}/rt/sc)
target_compile_definitions(test_rt_feature_bare PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}" $<$<C_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>)
add_test(NAME rt_feature_bare COMMAND test_rt_feature_bare)

# Scripts that need timers, animation, or bindings are refused when the firmware leaves them out.
mui_add_rt_sc(mui_rt_sc_full mui_rt_rgb565)
add_executable(test_rt_sc_feature_full test_rt_sc_feature.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c)
target_link_libraries(test_rt_sc_feature_full mui_rt_sc_full)
target_compile_definitions(test_rt_sc_feature_full PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
add_test(NAME rt_sc_feature_full COMMAND test_rt_sc_feature_full)
mui_add_library(mui_part RGB565)
target_compile_definitions(mui_part PUBLIC MUI_USE_ANIM=0)
mui_add_rt(mui_rt_part mui_part)
target_compile_definitions(mui_rt_part PUBLIC MUI_USE_TIMERS=0 MUI_USE_ASSETS=0 MUI_USE_STRINGS=0 MUI_USE_TEMPLATES=0)
mui_add_rt_sc(mui_rt_sc_part mui_rt_part)
add_executable(test_rt_sc_feature_part test_rt_sc_feature.c ${CMAKE_CURRENT_BINARY_DIR}/rgb565/test_font_all.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c)
target_link_libraries(test_rt_sc_feature_part mui_rt_sc_part)
target_compile_definitions(test_rt_sc_feature_part PRIVATE MUI_ROOT="${PROJECT_SOURCE_DIR}")
add_test(NAME rt_sc_feature_part COMMAND test_rt_sc_feature_part)

# The attribute tables in docs/RUNTIME_TAGS.md come from the schema table.
add_executable(mui_rt_schema_md ${PROJECT_SOURCE_DIR}/rt/tools/mui_rt_schema_md.c ${PROJECT_SOURCE_DIR}/rt/src/mui_rt_schema.c)
target_include_directories(mui_rt_schema_md PRIVATE ${PROJECT_SOURCE_DIR}/rt/include)
add_test(NAME schema_doc COMMAND mui_rt_schema_md ${PROJECT_SOURCE_DIR}/docs/RUNTIME_TAGS.md)

# The documents on docs/RUNTIME_EXAMPLES.md are the files in examples/runtime/snippets.
add_test(NAME examples_doc COMMAND ${CMAKE_COMMAND} -DROOT=${PROJECT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_snippets.cmake)

# The size of a Cortex-M0+ firmware with the runtime and the script engine,
# with arm-none-eabi-gcc. Set MUI_ARM_GCC if the compiler isn't on the PATH.
# A budget of 0 only reports the size.
find_program(MUI_ARM_GCC arm-none-eabi-gcc)
find_program(MUI_ARM_SIZE arm-none-eabi-size HINTS ${MUI_ARM_GCC}/..)
set(MUI_SC_FLASH_BUDGET 0 CACHE STRING "Largest allowed flash use, in bytes, for the muis firmware")
set(MUI_SC_RAM_BUDGET 0 CACHE STRING "Largest allowed RAM use, in bytes, for the muis firmware")
set(MUI_SC_LEAN_FLASH_BUDGET 0 CACHE STRING "Largest allowed flash use, in bytes, for the lean muis firmware")
set(MUI_SC_LEAN_RAM_BUDGET 0 CACHE STRING "Largest allowed RAM use, in bytes, for the lean muis firmware")
if(MUI_ARM_GCC AND MUI_ARM_SIZE)
    set(sc_files "rt/sc/mui_rt_sc.c$<SEMICOLON>rt/sc/mui_sc_vm.c")
    add_test(NAME size_muis_m0 COMMAND ${CMAKE_COMMAND}
        -DGCC=${MUI_ARM_GCC} -DSIZE_TOOL=${MUI_ARM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/muis_m0 -DFLASH_BUDGET=${MUI_SC_FLASH_BUDGET}
        -DRAM_BUDGET=${MUI_SC_RAM_BUDGET} -DENGINE=muis "-DENGINE_FILES=${sc_files}"
        -DENGINE_INC=rt/sc -DFIRMWARE=tests/arm_sc/main.c
        -P ${CMAKE_CURRENT_SOURCE_DIR}/size_engine_m0.cmake)
    # The same firmware in the other memory profiles: size_muis_m0 is the default,
    # Standard, with the firmware's own functions; then Constrained, Dynamic, and
    # Standard with malloc().
    foreach(mode constrained dynamic malloc)
        if(mode STREQUAL "constrained")
            set(defs "-DMUI_RT_MEM_PROFILE=MUI_RT_MEM_CONSTRAINED")
        elseif(mode STREQUAL "dynamic")
            set(defs "-DMUI_RT_MEM_PROFILE=MUI_RT_MEM_DYNAMIC")
        else()
            set(defs "-DMUI_CFG_STDLIB_ALLOC=1")
        endif()
        add_test(NAME size_muis_${mode}_m0 COMMAND ${CMAKE_COMMAND}
            -DGCC=${MUI_ARM_GCC} -DSIZE_TOOL=${MUI_ARM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
            -DWORK=${CMAKE_CURRENT_BINARY_DIR}/muis_${mode}_m0 -DFLASH_BUDGET=0 -DRAM_BUDGET=0 -DENGINE=muis-${mode}
            "-DENGINE_DEFS=${defs}" "-DENGINE_FILES=${sc_files}" -DENGINE_INC=rt/sc -DFIRMWARE=tests/arm_sc/main.c
            -P ${CMAKE_CURRENT_SOURCE_DIR}/size_engine_m0.cmake)
    endforeach()
    # The same firmware with the optional features off.
    set(lean "-DMUI_USE_ASSETS=0$<SEMICOLON>-DMUI_USE_STYLES=0$<SEMICOLON>-DMUI_USE_TOUCH_EXTRAS=0")
    add_test(NAME size_muis_lean_m0 COMMAND ${CMAKE_COMMAND}
        -DGCC=${MUI_ARM_GCC} -DSIZE_TOOL=${MUI_ARM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/muis_lean_m0 -DFLASH_BUDGET=${MUI_SC_LEAN_FLASH_BUDGET}
        -DRAM_BUDGET=${MUI_SC_LEAN_RAM_BUDGET} -DENGINE=muis-lean "-DENGINE_DEFS=${lean}"
        "-DENGINE_FILES=${sc_files}" -DENGINE_INC=rt/sc -DFIRMWARE=tests/arm_sc/main.c
        -P ${CMAKE_CURRENT_SOURCE_DIR}/size_engine_m0.cmake)
    # Full without the groups of the language that a small script doesn't use, and with them and `float` gone.
    set(groups_off -DMUI_USE_STRINGS=0$<SEMICOLON>-DMUI_USE_TEMPLATES=0$<SEMICOLON>-DMUI_USE_ASSETS=0)
    add_test(NAME size_muis_groups_off_m0 COMMAND ${CMAKE_COMMAND}
        -DGCC=${MUI_ARM_GCC} -DSIZE_TOOL=${MUI_ARM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/muis_groups_off_m0 -DFLASH_BUDGET=0 -DRAM_BUDGET=0
        -DENGINE=muis-groups-off "-DENGINE_DEFS=${groups_off}" "-DENGINE_FILES=${sc_files}" -DENGINE_INC=rt/sc
        -DFIRMWARE=tests/arm_sc/main.c -P ${CMAKE_CURRENT_SOURCE_DIR}/size_engine_m0.cmake)
    add_test(NAME size_muis_groups_off_nofloat_m0 COMMAND ${CMAKE_COMMAND}
        -DGCC=${MUI_ARM_GCC} -DSIZE_TOOL=${MUI_ARM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/muis_groups_off_nofloat_m0 -DFLASH_BUDGET=0 -DRAM_BUDGET=0
        -DENGINE=muis-groups-off-nofloat "-DENGINE_DEFS=${groups_off}$<SEMICOLON>-DMUI_USE_FLOAT=0" "-DENGINE_FILES=${sc_files}" -DENGINE_INC=rt/sc
        -DFIRMWARE=tests/arm_sc/main.c -P ${CMAKE_CURRENT_SOURCE_DIR}/size_engine_m0.cmake)
    # Full and lean without `float`.
    add_test(NAME size_muis_nofloat_m0 COMMAND ${CMAKE_COMMAND}
        -DGCC=${MUI_ARM_GCC} -DSIZE_TOOL=${MUI_ARM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/muis_nofloat_m0 -DFLASH_BUDGET=0 -DRAM_BUDGET=0
        -DENGINE=muis-nofloat -DENGINE_DEFS=-DMUI_USE_FLOAT=0 "-DENGINE_FILES=${sc_files}" -DENGINE_INC=rt/sc
        -DFIRMWARE=tests/arm_sc/main.c -P ${CMAKE_CURRENT_SOURCE_DIR}/size_engine_m0.cmake)
    add_test(NAME size_muis_lean_nofloat_m0 COMMAND ${CMAKE_COMMAND}
        -DGCC=${MUI_ARM_GCC} -DSIZE_TOOL=${MUI_ARM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/muis_lean_nofloat_m0 -DFLASH_BUDGET=0 -DRAM_BUDGET=0
        -DENGINE=muis-lean-nofloat "-DENGINE_DEFS=${lean}$<SEMICOLON>-DMUI_USE_FLOAT=0" "-DENGINE_FILES=${sc_files}"
        -DENGINE_INC=rt/sc -DFIRMWARE=tests/arm_sc/main.c -P ${CMAKE_CURRENT_SOURCE_DIR}/size_engine_m0.cmake)
    # Full, and full without `float`, with link-time optimization.
    add_test(NAME size_muis_lto_m0 COMMAND ${CMAKE_COMMAND}
        -DGCC=${MUI_ARM_GCC} -DSIZE_TOOL=${MUI_ARM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/muis_lto_m0 -DFLASH_BUDGET=0 -DRAM_BUDGET=0 -DLTO=ON
        -DENGINE=muis-lto "-DENGINE_FILES=${sc_files}" -DENGINE_INC=rt/sc -DFIRMWARE=tests/arm_sc/main.c
        -P ${CMAKE_CURRENT_SOURCE_DIR}/size_engine_m0.cmake)
    add_test(NAME size_muis_lto_nofloat_m0 COMMAND ${CMAKE_COMMAND}
        -DGCC=${MUI_ARM_GCC} -DSIZE_TOOL=${MUI_ARM_SIZE} -DROOT=${PROJECT_SOURCE_DIR}
        -DWORK=${CMAKE_CURRENT_BINARY_DIR}/muis_lto_nofloat_m0 -DFLASH_BUDGET=0 -DRAM_BUDGET=0 -DLTO=ON
        -DENGINE=muis-lto-nofloat -DENGINE_DEFS=-DMUI_USE_FLOAT=0 "-DENGINE_FILES=${sc_files}" -DENGINE_INC=rt/sc
        -DFIRMWARE=tests/arm_sc/main.c -P ${CMAKE_CURRENT_SOURCE_DIR}/size_engine_m0.cmake)

    # The switch matrix: every switch and tag of rt/src/mui_rt_target_tables.c off alone, all off, and random sets,
    # each built with -Werror into tests/arm_all. A switch that another needs turns it off too.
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
add_executable(test_sc test_sc.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_vm.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c ${PROJECT_SOURCE_DIR}/rt/src/mui_xml.c)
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

# The C that joins a firmware to its board file: generate it, build it, and use it.
set(BOARD_API ${CMAKE_CURRENT_BINARY_DIR}/board_api)
add_custom_command(OUTPUT ${BOARD_API}/board_api.c ${BOARD_API}/board_api.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${BOARD_API}
    COMMAND mui_board_api ${CMAKE_CURRENT_SOURCE_DIR}/board.muis ${BOARD_API}
    DEPENDS mui_board_api ${CMAKE_CURRENT_SOURCE_DIR}/board.muis)
add_executable(test_board_api test_board_api.c ${BOARD_API}/board_api.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_vm.c)
target_include_directories(test_board_api PRIVATE ${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/rt/sc ${BOARD_API})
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
add_executable(test_sc_export test_sc_export.c ${SC_C}/muis_scripts.c ${SC_C}/board_api.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_vm.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c ${PROJECT_SOURCE_DIR}/rt/src/mui_xml.c)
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

# Tests that load screen text compile it first, as a build does.
foreach(FMT MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888)
    string(TOLOWER ${FMT} fmt)
    foreach(name test_rt_${fmt} fuzz_rt_${fmt} test_rt_sc_${fmt} test_rt_theme_${fmt} test_rt_examples test_rt_lto test_rt_feature_full test_rt_feature_bare test_rt_sc_feature_full test_rt_sc_feature_part test_rt_mem_constrained test_rt_mem_standard test_rt_mem_dynamic test_rt_mem_static_screen test_rt_mem_alloc_image test_rt_mem_no_heap)
        if(TARGET ${name} AND (NOT name MATCHES "^test_rt_(examples|lto|feature_full|feature_bare|sc_feature_full|sc_feature_part|mem_[a-z_]+)$" OR FMT STREQUAL "RGB565"))
            get_target_property(have ${name} SOURCES)
            foreach(writer mui_screen_write.c mui_bundle_write.c)
                if(NOT have MATCHES "${writer}")
                    target_sources(${name} PRIVATE ${PROJECT_SOURCE_DIR}/rt/tools/${writer})
                    list(APPEND have ${writer})
                endif()
            endforeach()
            if(MSVC)
                target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS)
            endif()
        endif()
    endforeach()
endforeach()
