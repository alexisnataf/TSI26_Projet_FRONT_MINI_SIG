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
    GIT_TAG v0.3)
FetchContent_MakeAvailable(geoback)

file(GLOB_RECURSE TSI26_Projet_FRONT_MINI_SIG CONFIGURE_DEPENDS "src/*.cpp" "src/*.h"
    "src/*.ui")
add_executable(projet_geomatique ${TSI26_Projet_FRONT_MINI_SIG}
    src/projectmenu.h src/projectmenu.cpp)

target_link_libraries(projet_geomatique PRIVATE geoback)

find_package(Qt5 REQUIRED COMPONENTS Qml)
find_package(Qt5 REQUIRED COMPONENTS Quick)
find_package(Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt5 REQUIRED COMPONENTS Positioning)
find_package(Qt5 REQUIRED COMPONENTS Location)
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Widgets QuickWidgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Gui QuickControls2 Location Qml Widgets QuickWidgets)

target_link_libraries(projet_geomatique PRIVATE Qt5::Widgets)
target_link_libraries(projet_geomatique PRIVATE Qt5::Qml)
target_link_libraries(projet_geomatique PRIVATE Qt5::Quick)
target_link_libraries(projet_geomatique PRIVATE Qt5::Positioning)
target_link_libraries(projet_geomatique PRIVATE Qt5::Location)
target_link_libraries(projet_geomatique PRIVATE
    Qt::Core
    Qt::Gui
    Qt::QuickControls2
    Qt::Location
    Qt::Qml
    Qt::QuickWidgets
)
