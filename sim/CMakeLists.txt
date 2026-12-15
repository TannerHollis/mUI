set(dir ${CMAKE_CURRENT_BINARY_DIR})
bake(${dir}/sim_font.c font ${FONT} 15 4 sim_font)
bake(${dir}/sim_image.c image ${PNG} native rgb565 sim_image)
add_custom_command(OUTPUT ${dir}/sim_image_all.c
    COMMAND ${CMAKE_COMMAND} -DIN=${dir}/sim_image.c -DNAME=sim_image -DOUT=${dir}/sim_image_all.c
            -P ${PROJECT_SOURCE_DIR}/tools/with_size.cmake
    DEPENDS ${dir}/sim_image.c ${PROJECT_SOURCE_DIR}/tools/with_size.cmake VERBATIM)

# the simulator is always RGB565, whatever MGUI_FORMAT says
mgui_add_library(mgui_simlib RGB565)
add_executable(mgui_sim main.cpp ${dir}/sim_font.c ${dir}/sim_image_all.c)
target_link_libraries(mgui_sim PRIVATE mgui_simlib SDL2-static)

# The runtime demo serves examples/runtime. It needs the Elk binding.
if(MGUI_RT_ELK)
    mgui_add_rt(mgui_simrt mgui_simlib)
    mgui_add_rt_elk(mgui_simelk mgui_simrt)
    add_executable(mgui_rt_demo rt_demo.c ${dir}/sim_font.c)
    target_compile_definitions(mgui_rt_demo PRIVATE PAGES_DIR="${PROJECT_SOURCE_DIR}/examples/runtime")
    target_link_libraries(mgui_rt_demo PRIVATE mgui_simelk SDL2-static)
endif()
