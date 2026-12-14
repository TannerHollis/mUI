# Library sources only (exclude pngdetail.cpp, which defines main)
add_library(lodepng STATIC
    lodepng.cpp
    lodepng.h
)

target_include_directories(lodepng PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
