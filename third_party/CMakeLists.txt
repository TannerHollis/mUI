# Core vendors used by mgui
add_subdirectory(libschrift)
add_subdirectory(lodepng)

# XML parser used by the optional builder
if(MGUI_BUILD_BUILDER)
    add_subdirectory(mxml)
endif()

# SDL is only needed for the desktop demo host
if(MGUI_BUILD_SDL_DEMO)
    add_subdirectory(SDL)
endif()
