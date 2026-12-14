add_executable(mgui_tests
    test_main.cpp
    test_layout_grid.cpp
    test_golden_render.cpp
)

target_link_libraries(mgui_tests PRIVATE mgui)
target_compile_features(mgui_tests PRIVATE cxx_std_20)

add_test(NAME mgui_tests COMMAND mgui_tests)

# Copy fonts used by golden render
add_custom_command(TARGET mgui_tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/resources
        $<TARGET_FILE_DIR:mgui_tests>/resources
)
