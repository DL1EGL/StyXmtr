# StyleGallery: shows every building block of the StyXmtr style guide in every state.
# Uses only styleguide/theme and the tokens, no code from StyXmtr (src/).
#
#   cmake -S styleguide/preview -B build-gallery -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
#   cmake --build build-gallery
#   build-gallery/stylegallery --theme dunkel --page main --screenshot main.png
cmake_minimum_required(VERSION 3.21)
project(StyleGallery LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.5)

add_subdirectory(../theme/StyleGuide StyleGuide)

qt_add_executable(stylegallery main.cpp)
qt_add_qml_module(stylegallery
    URI Gallery
    VERSION 1.0
    QML_FILES
        Main.qml
        PageMain.qml
        PageComponents.qml
        StateButton.qml
)

# Area icons from styleguide/assets/icons under qrc:/icons/
file(GLOB GALLERY_ICONS ${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons/*.png)
qt_add_resources(stylegallery "icons"
    PREFIX "/icons"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}/../assets/icons
    FILES ${GALLERY_ICONS})
qt_add_resources(stylegallery "logo"
    PREFIX "/logo"
    BASE ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo
    FILES ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/logo_dark.png
          ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/logo_light.png
          ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logo/icon_256.png)

target_link_libraries(stylegallery PRIVATE Qt6::Quick Qt6::QuickControls2 styleguide_themeplugin)
