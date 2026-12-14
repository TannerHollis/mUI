cmake_minimum_required(VERSION 3.16)

project(mini-gui
    VERSION 0.1.0
    LANGUAGES C CXX
)

option(MGUI_BUILD_BUILDER "Build the optional mgui XML builder library" ON)
option(MGUI_BUILD_SDL_DEMO "Build the SDL desktop demo and vendored SDL2" ON)
option(MGUI_BUILD_TESTS "Build mgui unit/golden tests" ON)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(third_party)
add_subdirectory(src/mgui)

if(MGUI_BUILD_BUILDER)
    add_subdirectory(src/mgui_builder)
endif()

if(MGUI_BUILD_SDL_DEMO)
    add_subdirectory(apps/sdl_demo)
endif()

if(MGUI_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
