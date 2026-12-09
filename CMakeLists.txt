cmake_minimum_required(VERSION 3.21)
project(ProjetGeomatique LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(FetchContent)
FetchContent_Declare(geoback 
    GIT_REPOSITORY https://github.com/alexisnataf/TSI26_Projet_BACK_MINI_SIG.git
    GIT_TAG main)
FetchContent_MakeAvailable(geoback)

file(GLOB_RECURSE TSI26_Projet_FRONT_MINI_SIG CONFIGURE_DEPENDS "src/*.cpp" "src/*.h"
    "src/*.ui")
add_executable(projet_geomatique ${TSI26_Projet_FRONT_MINI_SIG}
    src/projectmenu.h src/projectmenu.cpp
    src/viewmenu.h src/viewmenu.cpp
    resources.qrc)

target_include_directories(projet_geomatique PRIVATE ${CMAKE_SOURCE_DIR}/src)

# Les sources sont en UTF-8 : sans /utf-8, MSVC les lit dans la page de code Windows
# (cp1252) et "°" devient "Â°" dans les QStringLiteral.
if(MSVC)
    target_compile_options(projet_geomatique PRIVATE /utf-8)
endif()
target_link_libraries(projet_geomatique PRIVATE geoback)

find_package(Qt5 REQUIRED COMPONENTS
    Core Gui Widgets Qml Quick QuickWidgets QuickControls2 Positioning Location 
    OpenGL)


find_package(GDAL CONFIG REQUIRED)
find_package(OpenGL REQUIRED)

target_link_libraries(projet_geomatique PRIVATE 
    GDAL::GDAL
    OpenGL::GL
    )

target_link_libraries(projet_geomatique PRIVATE
    Qt5::Core Qt5::Gui Qt5::Widgets Qt5::Qml Qt5::Quick
    Qt5::QuickWidgets Qt5::QuickControls2 Qt5::Positioning Qt5::Location 
    Qt5::OpenGL)
