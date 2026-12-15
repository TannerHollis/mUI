# One library and one test binary for each pixel format.

# sized(<dir> <name>) writes <dir>/<name>_all.c: the baked file plus <name>_size.
function(sized dir name)
    add_custom_command(OUTPUT ${dir}/${name}_all.c
        COMMAND ${CMAKE_COMMAND} -DIN=${dir}/${name}.c -DNAME=${name} -DOUT=${dir}/${name}_all.c
                -P ${PROJECT_SOURCE_DIR}/tools/with_size.cmake
        DEPENDS ${dir}/${name}.c ${PROJECT_SOURCE_DIR}/tools/with_size.cmake VERBATIM)
endfunction()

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

    mgui_add_library(mgui_${fmt} ${FMT})
    add_executable(test_${fmt} ${sources})
    target_link_libraries(test_${fmt} mgui_${fmt})
    add_test(NAME ${fmt} COMMAND test_${fmt})
endforeach()
