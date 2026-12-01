cmake_minimum_required(VERSION 3.21)
project(ProjetGeomatique LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(geoback 
    GIT_REPOSITORY https://github.com/alexisnataf/TSI26_Projet_BACK_MINI_SIG.git
    GIT_TAG v0.1)
FetchContent_MakeAvailable(geoback)
file(GLOB_RECURSE FRONT_SRC CONFIGURE_DEPENDS src/*.cpp)
add_executable(projet_geomatique ${FRONT_SRC})

target_link_libraries(projet_geomatique PRIVATE geoback)