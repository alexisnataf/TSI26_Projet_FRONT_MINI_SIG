# Image Docker de RéGIS, en plusieurs étapes :
#   docker build .                                     -> image qui lance l'application (CI, docker compose)
#   docker build --target deb --output dist .          -> installateur dist/regis_<version>_ubuntu24.04_amd64.deb
#   docker build --target deb --output dist --build-arg UBUNTU_VERSION=26.04 .   -> pour Ubuntu 26.04
ARG UBUNTU_VERSION=24.04

# --- Étape 1 : compilation ---
FROM ubuntu:${UBUNTU_VERSION} AS build
ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake git ca-certificates file libgdal-dev \
    qtpositioning5-dev \
    qtlocation5-dev \
    libqt5location5-plugins \
    libqt5svg5 \
    libxkbcommon-dev \
    libxkbcommon-x11-dev \
    libgl1-mesa-dev \
    libxkbcommon-x11-0 \
    libqt5opengl5-dev \
    fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /mini_sig
COPY . .

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j"$(nproc)"

# --- Étape 2 : fabrication du paquet .deb (cpack) ---
FROM build AS package
ARG UBUNTU_VERSION
RUN cd build && cpack \
    && mkdir /out \
    && for f in regis_*_amd64.deb; do \
         mv "$f" "/out/${f%_amd64.deb}_ubuntu${UBUNTU_VERSION}_amd64.deb"; \
       done

# --- Étape 3 : seul le .deb est copié vers le dossier donné à --output ---
FROM scratch AS deb
COPY --from=package /out/ /

# --- Étape finale (par défaut) : lancer l'application ---
FROM build AS app
CMD ["./build/projet_geomatique"]
