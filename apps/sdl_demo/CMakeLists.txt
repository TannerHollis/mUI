add_executable(mgui_sdl_demo
    main.cpp
    main.h
    sdl_host.cpp
    sdl_host.h
)

target_compile_features(mgui_sdl_demo PRIVATE cxx_std_20)

target_link_libraries(mgui_sdl_demo
    PRIVATE
        mgui
        mgui_builder
        SDL2main
        SDL2
)

set_target_properties(mgui_sdl_demo PROPERTIES OUTPUT_NAME mini-gui)

add_custom_command(TARGET mgui_sdl_demo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/resources
        $<TARGET_FILE_DIR:mgui_sdl_demo>/resources
)

if(WIN32)
    add_custom_command(TARGET mgui_sdl_demo POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:SDL2>
            $<TARGET_FILE_DIR:mgui_sdl_demo>
    )
endif()
