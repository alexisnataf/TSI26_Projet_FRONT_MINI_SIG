#include <iostream>
#include "geoback/version.hpp"

int main() {
    std::cout << "Projet Géomatique TSI26 Front OK" << std::endl;
    std::cout << geoback::gdalVersion() << std::endl;
    return 0;
}