# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file Copyright.txt or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION 3.5)

file(MAKE_DIRECTORY
  "/home/formation/ProjetTSI26SIG/TSI26_Projet_FRONT_MINI_SIG/_deps/geoback-src"
  "/home/formation/ProjetTSI26SIG/TSI26_Projet_FRONT_MINI_SIG/_deps/geoback-build"
  "/home/formation/ProjetTSI26SIG/TSI26_Projet_FRONT_MINI_SIG/_deps/geoback-subbuild/geoback-populate-prefix"
  "/home/formation/ProjetTSI26SIG/TSI26_Projet_FRONT_MINI_SIG/_deps/geoback-subbuild/geoback-populate-prefix/tmp"
  "/home/formation/ProjetTSI26SIG/TSI26_Projet_FRONT_MINI_SIG/_deps/geoback-subbuild/geoback-populate-prefix/src/geoback-populate-stamp"
  "/home/formation/ProjetTSI26SIG/TSI26_Projet_FRONT_MINI_SIG/_deps/geoback-subbuild/geoback-populate-prefix/src"
  "/home/formation/ProjetTSI26SIG/TSI26_Projet_FRONT_MINI_SIG/_deps/geoback-subbuild/geoback-populate-prefix/src/geoback-populate-stamp"
)

set(configSubDirs )
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "/home/formation/ProjetTSI26SIG/TSI26_Projet_FRONT_MINI_SIG/_deps/geoback-subbuild/geoback-populate-prefix/src/geoback-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "/home/formation/ProjetTSI26SIG/TSI26_Projet_FRONT_MINI_SIG/_deps/geoback-subbuild/geoback-populate-prefix/src/geoback-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
