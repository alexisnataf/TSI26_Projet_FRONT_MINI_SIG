FROM ubuntu:24.04
ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake git ca-certificates libgdal-dev \
    qt6-base-dev libgl1-mesa-dev libxkbcommon-x11-0 fonts-dejavu-core \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /mini_sig
COPY . .

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build 

CMD ["./build/projet_geomatique"]
