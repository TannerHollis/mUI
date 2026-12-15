# one library and test binary per pixel format
foreach(FMT MONO1 GRAY4 GRAY8 RGB565 RGB888 ARGB8888)
    string(TOLOWER ${FMT} fmt)
    set(dir ${CMAKE_CURRENT_BINARY_DIR}/${fmt})
    file(MAKE_DIRECTORY ${dir})
    bake(${dir}/test_font.c font ${FONT} 14 4 test_font)
    bake(${dir}/test_image.c image ${PNG} native ${fmt} test_image)
    add_custom_command(OUTPUT ${dir}/test_image_all.c
        COMMAND ${CMAKE_COMMAND} -DIN=${dir}/test_image.c -DNAME=test_image -DOUT=${dir}/test_image_all.c
                -P ${PROJECT_SOURCE_DIR}/tools/with_size.cmake
        DEPENDS ${dir}/test_image.c ${PROJECT_SOURCE_DIR}/tools/with_size.cmake VERBATIM)

    add_custom_command(OUTPUT ${dir}/test_font_all.c
        COMMAND ${CMAKE_COMMAND} -DIN=${dir}/test_font.c -DNAME=test_font -DOUT=${dir}/test_font_all.c
                -P ${PROJECT_SOURCE_DIR}/tools/with_size.cmake
        DEPENDS ${dir}/test_font.c ${PROJECT_SOURCE_DIR}/tools/with_size.cmake VERBATIM)

    mgui_add_library(mgui_${fmt} ${FMT})
    add_executable(test_${fmt} test_main.c ${dir}/test_font_all.c ${dir}/test_image_all.c)
    target_link_libraries(test_${fmt} mgui_${fmt})
    add_test(NAME ${fmt} COMMAND test_${fmt})
endforeach()
