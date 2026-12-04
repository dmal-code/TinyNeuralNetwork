#!/bin/sh
# Builds TinyNN as a static musl executable in build/nn.
# Needs CMake and musl-gcc (Debian/Ubuntu: apt install musl-tools).
# Extra arguments go to the CMake configure step, e.g.
#   ./build.sh -DCMAKE_BUILD_TYPE=Debug
#   ./build.sh -DTINYNN_NOSTDLIB=ON     (no C library at all, x86_64 Linux only)
set -e
cd "$(dirname "$0")"
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/musl-toolchain.cmake "$@"
cmake --build build
