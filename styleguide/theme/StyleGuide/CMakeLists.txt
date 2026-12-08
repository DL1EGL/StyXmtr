# StyXmtr theme as QML module "StyleGuide" (static library styleguide_theme).
# Include with:  add_subdirectory(<path>/styleguide/theme/StyleGuide styleguide_theme)
#                target_link_libraries(app PRIVATE styleguide_themeplugin)
# and in the program before loading: QQuickStyle::setStyle("Fusion").
cmake_minimum_required(VERSION 3.21)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2)

qt_add_library(styleguide_theme STATIC)
set_target_properties(styleguide_theme PROPERTIES AUTOMOC ON)
target_compile_features(styleguide_theme PUBLIC cxx_std_17)

set_source_files_properties(Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(styleguide_theme
    URI StyleGuide
    VERSION 1.0
    QML_FILES
        Theme.qml
        SgWindow.qml
        SgSection.qml
        SgWheel.qml
        SgSlider.qml
        SgChoice.qml
        SgCheck.qml
        SgMeter.qml
        SgFrequencyDisplay.qml
        SgToggleButton.qml
        SgPttButton.qml
        SgOffsetRow.qml
        SgAreaButton.qml
        SgStatusBar.qml
        SgStatusDot.qml
        SgOnAir.qml
        SgSplitHandle.qml
        SgSpotStrip.qml
        SgBandplanStrip.qml
        SgLinePlot.qml
        SgHintRow.qml
    SOURCES
        sg_fonts.h
        sg_scope.h
        sg_scope.cpp
)

target_include_directories(styleguide_theme PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(styleguide_theme PUBLIC Qt6::Quick Qt6::QuickControls2)
