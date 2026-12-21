# SPDX-License-Identifier: Apache-2.0
set(dir ${CMAKE_CURRENT_BINARY_DIR})
bake(${dir}/sim_font.c font ${FONT} 15 4 sim_font)
bake(${dir}/sim_image.c image ${PNG} native rgb565 sim_image)
add_custom_command(OUTPUT ${dir}/sim_image_all.c
    COMMAND ${CMAKE_COMMAND} -DIN=${dir}/sim_image.c -DNAME=sim_image -DOUT=${dir}/sim_image_all.c
            -P ${PROJECT_SOURCE_DIR}/tools/with_size.cmake
    DEPENDS ${dir}/sim_image.c ${PROJECT_SOURCE_DIR}/tools/with_size.cmake VERBATIM)

# the simulator is always RGB565, whatever MUI_FORMAT says
mui_add_library(mui_simlib RGB565)
add_executable(mui_sim main.cpp ${dir}/sim_font.c ${dir}/sim_image_all.c)
target_link_libraries(mui_sim PRIVATE mui_simlib SDL2-static)

# The runtime demo serves examples/runtime. It compiles the screens and their
# scripts when it starts, as a build step on a PC would.
mui_add_rt(mui_simrt mui_simlib)
add_executable(mui_rt_demo rt_demo.c ${dir}/sim_font.c
    ${PROJECT_SOURCE_DIR}/rt/tools/mui_screen_write.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_bundle_write.c
    ${PROJECT_SOURCE_DIR}/rt/tools/mui_xml.c ${PROJECT_SOURCE_DIR}/rt/tools/mui_rt_target_tables.c
    ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_compile.c ${PROJECT_SOURCE_DIR}/rt/sc/mui_sc_xml.c)
if(MSVC)
    target_compile_definitions(mui_rt_demo PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
target_compile_definitions(mui_rt_demo PRIVATE PAGES_DIR="${PROJECT_SOURCE_DIR}/examples/runtime")
target_link_libraries(mui_rt_demo PRIVATE mui_simrt SDL2-static)
