#!/bin/sh
# Configures and builds TinyNN with CMake; the executable ends up in build/nn.
set -e
cd "$(dirname "$0")"
cmake -S . -B build "$@"
cmake --build build
