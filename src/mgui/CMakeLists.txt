add_library(mgui STATIC
    mguiAnimation.cpp
    mguiComponent.cpp
    mguiFont.cpp
    mguiFonts.cpp
    mguiImg.cpp
    mguiImgs.cpp
    mguiInteractable.cpp
    mguiLayout.cpp
    mguiTime.cpp
    mguiWindow.cpp
    Components/mguiTextLabel.cpp
    Components/mguiButton.cpp
    Components/mguiProgressBar.cpp
    Components/mguiSlider.cpp
    Components/mguiTextField.cpp
    Components/mguiPanel.cpp
    Components/mguiSeparator.cpp
    Components/mguiImage.cpp
    Components/mguiRadio.cpp
    Components/mguiToggle.cpp
    Components/mguiListBox.cpp
    Components/mguiComboBox.cpp
    Components/mguiTooltip.cpp
    Components/Checkbox/mguiCheckbox.cpp
    Components/Checkbox/mguiCheckboxBox.cpp
    Components/Scrollbar/mguiScrollbar.cpp
    Components/Scrollbar/mguiScrollbarBar.cpp
    Components/Scrollbar/mguiScrollbarCap.cpp
    Layouts/mguiLayoutGrid.cpp
    Layouts/mguiLayoutScrollable.cpp
    utils/fileio.cpp
    utils/printio.cpp
)

target_include_directories(mgui
    PUBLIC
        ${CMAKE_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_SOURCE_DIR}/include/mgui
)

target_link_libraries(mgui
    PUBLIC
        libschrift
        lodepng
)

target_compile_features(mgui PUBLIC cxx_std_20)
