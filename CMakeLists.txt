cmake_minimum_required(VERSION 3.21)
project(ProjetGeomatique VERSION 1.0.0 LANGUAGES CXX)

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

# ---------------------------------------------------------------------------
# Installateur .deb (Ubuntu) fabriqué avec Docker, depuis la racine du projet :
#   docker build --target deb --output dist .
#   sudo apt install ./dist/regis_*.deb     -> installe aussi Qt, GDAL, PROJ
# RéGIS apparaît ensuite dans le menu des applications.
# ---------------------------------------------------------------------------
include(GNUInstallDirs)
install(TARGETS projet_geomatique RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES packaging/regis.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES img/regis_icon.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
    RENAME regis.png)

set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "regis")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "RéGIS - système d'information géographique (projet TSI26)")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Equipe TSI26")
set(CPACK_DEBIAN_PACKAGE_SECTION "science")
# Dépendances calculées automatiquement à partir des bibliothèques liées (Qt5, GDAL, PROJ...)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
# Chargées à l'exécution, invisibles pour dpkg-shlibdeps : icônes SVG, données PROJ/GDAL
set(CPACK_DEBIAN_PACKAGE_DEPENDS "libqt5svg5, proj-data, gdal-data")
include(CPack)
