# Toolchain file: build a fully static executable against musl libc.
# Needs the musl-gcc wrapper (Debian/Ubuntu: apt install musl-tools).
#
#   cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=cmake/musl-toolchain.cmake

find_program(MUSL_GCC NAMES musl-gcc x86_64-linux-musl-gcc REQUIRED)

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR "${CMAKE_HOST_SYSTEM_PROCESSOR}")
set(CMAKE_C_COMPILER "${MUSL_GCC}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static")
