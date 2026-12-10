FROM ubuntu:24.04
ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake git ca-certificates libgdal-dev \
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

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build 

CMD ["./build/projet_geomatique"]
