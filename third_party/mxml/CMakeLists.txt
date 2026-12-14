add_library(mxml STATIC
    mxml-attr.c
    mxml-entity.c
    mxml-file.c
    mxml-get.c
    mxml-index.c
    mxml-node.c
    mxml-private.c
    mxml-search.c
    mxml-set.c
    mxml-string.c
)

target_include_directories(mxml PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)
