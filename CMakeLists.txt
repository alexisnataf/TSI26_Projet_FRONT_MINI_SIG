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
add_executable(projet_geomatique ${TSI26_Projet_FRONT_MINI_SIG} resources.qrc  )
# Icône de l'exécutable sous Windows (Explorateur, barre des tâches épinglée)
if(WIN32)
    target_sources(projet_geomatique PRIVATE regis.rc)
endif()

target_include_directories(projet_geomatique PRIVATE ${CMAKE_SOURCE_DIR}/src)

# Les sources sont en UTF-8 : sans /utf-8, MSVC les lit dans la page de code Windows
# (cp1252) et "°" devient "Â°" dans les QStringLiteral.
if(MSVC)
    target_compile_options(projet_geomatique PRIVATE /utf-8)
endif()
target_link_libraries(projet_geomatique PRIVATE geoback)

find_package(Qt5 REQUIRED COMPONENTS
    Core Gui Widgets Positioning Location 
    OpenGL Network Concurrent)


find_package(GDAL CONFIG REQUIRED)
find_package(OpenGL REQUIRED)
find_package(PROJ REQUIRED CONFIG)

target_link_libraries(projet_geomatique PRIVATE 
    GDAL::GDAL
    OpenGL::GL
    PROJ::proj
    )

target_link_libraries(projet_geomatique PRIVATE
    Qt5::Core Qt5::Gui Qt5::Widgets
    Qt5::Positioning Qt5::Location 
    Qt5::OpenGL Qt5::Network Qt5::Concurrent)

# Vérification en console du module SCR (src/crs.cpp), sans interface graphique :
#   ./build/crs_check [fichier.shp]
add_executable(crs_check tests/crs_check.cpp src/crs.cpp)
target_include_directories(crs_check PRIVATE ${CMAKE_SOURCE_DIR}/src)
if(MSVC)
    target_compile_options(crs_check PRIVATE /utf-8)
endif()
target_link_libraries(crs_check PRIVATE geoback GDAL::GDAL PROJ::proj Qt5::Core)

# Vérification du rendu de la carte dans chaque SCR (écran virtuel) :
#   xvfb-run -a ./build/map_render_check [fichier.shp]
add_executable(map_render_check tests/map_render_check.cpp
    src/mapwidget.cpp src/mapwidget.h src/mapwidget_refresh.cpp
    src/layer_prep.cpp src/layer_prep.h
    src/mapselection.cpp src/mapselection.h src/crs.cpp src/crs.h
    src/rasteroverlay.cpp src/rasteroverlay.h
    src/rasterimage.cpp src/rasterimage.h
    src/mapwidget_raster.cpp src/rasterlayers.cpp src/rasterlayers.h
    src/rasterutils.cpp src/rasterutils.h
    src/mapwidget_layerstyle.cpp
    src/osmbasemap.cpp src/osmbasemap.h
)
target_include_directories(map_render_check PRIVATE ${CMAKE_SOURCE_DIR}/src)
if(MSVC)
    target_compile_options(map_render_check PRIVATE /utf-8)
endif()
target_link_libraries(map_render_check PRIVATE geoback GDAL::GDAL PROJ::proj OpenGL::GL
    Qt5::Core Qt5::Gui Qt5::Widgets Qt5::Positioning Qt5::OpenGL Qt5::Network)
