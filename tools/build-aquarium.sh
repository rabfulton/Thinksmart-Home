#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
ARCH="${1:-arm64}"
case "$ARCH" in
  arm64)
    docker run --rm --network none --user "$(id -u):$(id -g)" \
      --mount type=bind,src="$PWD",dst=/workspace --workdir /workspace \
      -e PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig \
      thinksmart-games-builder:debian13 sh -ec '
        rm -f build/aquarium-arm64/CMakeCache.txt
        cmake -S app/aquarium -B build/aquarium-arm64 -G Ninja \
          -DCMAKE_TOOLCHAIN_FILE=/workspace/app/cmake/arm64.cmake \
          -DCMAKE_BUILD_TYPE=Release
        cmake --build build/aquarium-arm64 --parallel 4
      '
    ;;
  native)
    docker run --rm --network none --user "$(id -u):$(id -g)" \
      --mount type=bind,src="$PWD",dst=/workspace --workdir /workspace \
      thinksmart-games-builder:debian13 sh -ec '
        cmake -S app/aquarium -B build/aquarium-native -G Ninja \
          -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
        cmake --build build/aquarium-native --parallel 4
        ctest --test-dir build/aquarium-native --output-on-failure
      '
    ;;
  *)
    echo "Usage: $0 [arm64|native]" >&2
    exit 2
    ;;
esac
