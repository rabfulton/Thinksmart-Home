cmake_minimum_required(VERSION 3.20)
project(ThinkSmartAquarium VERSION 0.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(GLES3 REQUIRED IMPORTED_TARGET glesv2)

add_library(aquarium-core STATIC
    core/sim/simulation.cpp
    core/sim/scene.cpp
    core/sim/palette.cpp
    core/sim/parallel.cpp
    core/sim/paths.cpp
    core/sim/water.cpp
    core/sim/kelp.cpp
    core/sim/mangrove.cpp
    core/sim/snook.cpp
    core/sim/turtle.cpp
    core/sim/sardine.cpp
    core/sim/shark.cpp
    core/sim/seal.cpp
    core/sim/vault.cpp
    core/sim/lair.cpp
    core/sim/eel.cpp
    core/sim/whale_mesh.cpp
    core/sim/shipwreck.cpp
    core/sim/shipwreck_mesh.cpp
    core/sim/voyage_swim.cpp
    core/sim/voyage_camera.cpp
    core/sim/audio.cpp
    core/sim/instruments.cpp
    core/sim/synth.cpp
    core/sim/sakura.cpp
    core/aquarium_engine.cpp
    core/overlay_ui.cpp
    core/gles_renderer.cpp
)
target_include_directories(aquarium-core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/sim"
)
target_link_libraries(aquarium-core PUBLIC Threads::Threads PkgConfig::GLES3)
target_compile_definitions(aquarium-core PRIVATE
    TANK_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data"
    TANK_INSTALL_DATA_DIR="/usr/local/share/thinksmart/aquarium/data"
)
set(AQUARIUM_OPT_FLAGS
    $<$<CONFIG:Release>:-O3>
    $<$<CONFIG:Release>:-fno-math-errno>
    $<$<CONFIG:Release>:-fno-trapping-math>
    $<$<CONFIG:Release>:-funsafe-math-optimizations>
    $<$<CONFIG:Release>:-fomit-frame-pointer>
    $<$<CONFIG:Release>:-flto=auto>
)
if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|ARM64|arm64")
    # Snapdragon 624 = 8x ARM Cortex-A53 (in-order dual-issue + NEON ASIMD + FPv4).
    list(APPEND AQUARIUM_OPT_FLAGS $<$<CONFIG:Release>:-mcpu=cortex-a53>)
endif()

target_compile_options(aquarium-core PRIVATE -Wall -Wextra -Wno-missing-field-initializers ${AQUARIUM_OPT_FLAGS})
target_link_options(aquarium-core INTERFACE $<$<CONFIG:Release>:-flto=auto>)

add_executable(thinksmart-aquarium
    shell/main.cpp
    shell/audio_out.cpp
)
target_link_libraries(thinksmart-aquarium PRIVATE aquarium-core PkgConfig::SDL2)
target_compile_options(thinksmart-aquarium PRIVATE -Wall -Wextra -Wno-missing-field-initializers ${AQUARIUM_OPT_FLAGS})
install(TARGETS thinksmart-aquarium RUNTIME DESTINATION bin)

include(CTest)
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    add_executable(aquarium-tests tests/aquarium_tests.cpp)
    target_link_libraries(aquarium-tests PRIVATE aquarium-core)
    add_test(NAME aquarium-tests COMMAND aquarium-tests)
endif()
