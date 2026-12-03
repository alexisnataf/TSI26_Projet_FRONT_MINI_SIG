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
    GIT_TAG v0.2)
FetchContent_MakeAvailable(geoback)

file(GLOB_RECURSE TSI26_Projet_FRONT_MINI_SIG CONFIGURE_DEPENDS "src/*.cpp" "src/*.h"
    "src/*.ui")
add_executable(projet_geomatique ${TSI26_Projet_FRONT_MINI_SIG})

target_link_libraries(projet_geomatique PRIVATE geoback)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

target_link_libraries(projet_geomatique PRIVATE Qt6::Widgets)

add_executable(test_layer_manager tests/test_layer_manager.cpp src/layer_manager.cpp)

target_include_directories(test_layer_manager PRIVATE src)

target_link_libraries(test_layer_manager PRIVATE geoback Qt6::Widgets)
