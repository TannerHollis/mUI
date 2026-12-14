add_library(libschrift STATIC
    schrift.c
    schrift.h
)

target_include_directories(libschrift PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
