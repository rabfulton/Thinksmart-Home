#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
python3 tools/fetch-cast.py
patch -d upstream/miraclecast/miraclecast-0b7f1f1f6586dc65ff480f3cda5c2170a70aa020 -p1 < app/deploy/cast/miraclecast-integration.patch
docker build -t thinksmart-cast-builder:debian13 -f tools/Dockerfile.cast tools
docker run --rm --network none --user "$(id -u):$(id -g)" --mount type=bind,src="$PWD",dst=/workspace \
    thinksmart-cast-builder:debian13 sh -ec '
    export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig
    cmake -S upstream/miraclecast/miraclecast-0b7f1f1f6586dc65ff480f3cda5c2170a70aa020 -B build/cast-arm64 -G Ninja \
        -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
        -DCMAKE_C_COMPILER=aarch64-linux-gnu-gcc -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr/local/libexec/thinksmart-cast \
        -DBUILD_ENABLE_DEBUG=OFF -DBUILD_TESTS=OFF \
        -DREADLINE_LIBRARY=/usr/lib/aarch64-linux-gnu/libreadline.so
    cmake --build build/cast-arm64 --target miracle-wifid miracle-sinkctl miracle-dhcp --parallel 4
    aarch64-linux-gnu-strip build/cast-arm64/src/wifi/miracle-wifid \
        build/cast-arm64/src/ctl/miracle-sinkctl build/cast-arm64/src/dhcp/miracle-dhcp
    '
