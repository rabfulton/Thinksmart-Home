#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
python3 tools/fetch-calls.py
patch -d upstream/calls/baresip-4.13.0 -p1 < app/calls/patches/baresip-venus.patch
docker build -t thinksmart-calls-builder:debian13 -f tools/Dockerfile.calls tools
docker run --rm --network none --user "$(id -u):$(id -g)" --mount type=bind,src="$PWD",dst=/workspace \
  thinksmart-calls-builder:debian13 sh -ec '
    prefix=/workspace/build/calls-prefix
    export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig
    cmake -S upstream/calls/re-4.13.0 -B build/calls-re -G Ninja \
      -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
      -DCMAKE_C_COMPILER=aarch64-linux-gnu-gcc -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_INSTALL_LIBDIR=lib \
      -DLIBRE_BUILD_SHARED=OFF -DLIBRE_BUILD_STATIC=ON -DBUILD_TESTING=OFF
    cmake --build build/calls-re --parallel 4
    cmake --install build/calls-re
    cmake -S upstream/calls/baresip-4.13.0 -B build/calls-baresip -G Ninja \
      -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
      -DCMAKE_C_COMPILER=aarch64-linux-gnu-gcc -DCMAKE_CXX_COMPILER=aarch64-linux-gnu-g++ \
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix" -DSTATIC=ON \
      -DMODULES="account;menu;ctrl_tcp;alsa;opus;g711;auresamp;avcodec;webrtc_aec;fakevideo;ausine;aubridge" \
      -DAPP_MODULES=qtvideo -DAPP_MODULES_DIR=/workspace/app/calls \
      -DWEBRTC_AEC_LIBRARY=/usr/lib/aarch64-linux-gnu/libwebrtc-audio-processing-1.so \
      -DWEBRTC_AEC_INCLUDE_DIR=/usr/include/webrtc-audio-processing-1 \
      -DCMAKE_INSTALL_PREFIX=/usr/local -DBUILD_TESTING=OFF
    cmake --build build/calls-baresip --parallel 4
    aarch64-linux-gnu-strip build/calls-baresip/baresip
    aarch64-linux-gnu-gcc -O2 -std=gnu11 app/calls/venus-check.c app/calls/qtvideo/venus.c \
      $(pkg-config --cflags --libs libavcodec libavutil) -o build/calls-baresip/thinksmart-venus-check
  '
