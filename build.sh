#!/bin/sh
# Builds TinyNN as a static musl executable in build/nn and runs the tests.
# Needs CMake and musl-gcc (Debian/Ubuntu: apt install musl-tools).
# Extra arguments go to the CMake configure step, e.g.
#   ./build.sh -DCMAKE_BUILD_TYPE=Debug
#   ./build.sh -DTINYNN_NOSTDLIB=ON     (no C library at all, x86_64 Linux only)
#   ./build.sh -DTINYNN_TESTS=OFF       (build without tests)
set -e
cd "$(dirname "$0")"

# the toolchain file only counts when a build directory is configured the first time
if [ -f build/CMakeCache.txt ]; then
    cmake -S . -B build "$@"
else
    cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/musl-toolchain.cmake "$@"
fi
cmake --build build

if [ -f build/CTestTestfile.cmake ]; then
    ctest --test-dir build --output-on-failure
fi
