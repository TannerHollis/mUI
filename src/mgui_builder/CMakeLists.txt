add_library(mgui_builder STATIC
    mgui_builder.cpp
)

add_library(mgui::builder ALIAS mgui_builder)

target_include_directories(mgui_builder
    PUBLIC
        ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(mgui_builder
    PUBLIC
        mgui
        mxml
)

target_compile_features(mgui_builder PUBLIC cxx_std_20)
