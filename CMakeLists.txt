cmake_minimum_required(VERSION 3.13)

project(TinyNeuralNetwork VERSION 0.02 LANGUAGES C)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(TINYNN_SMALL "Optimize the size of the executable (strip, drop unused sections)" ON)
option(TINYNN_NOSTDLIB "Build without any C library (static, own replacements, x86_64 Linux only)" OFF)

add_executable(nn src/TinyNN.c)

target_include_directories(nn PRIVATE src)
set_target_properties(nn PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS ON)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(nn PRIVATE -Wall -Wextra)

    if(TINYNN_SMALL AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        # -Os comes after the build type's -O flags and wins; costs no measurable speed here
        target_compile_options(nn PRIVATE
            -Os -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables)
        target_link_options(nn PRIVATE
            -s -Wl,--gc-sections -Wl,-z,noseparate-code -Wl,--build-id=none)
    endif()
endif()

if(TINYNN_NOSTDLIB)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux"
       OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$"
       OR NOT CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        message(FATAL_ERROR "TINYNN_NOSTDLIB needs GCC or Clang on x86_64 Linux")
    endif()

    # src/freestanding.c replaces libc/libm (math, printf, program start)
    target_sources(nn PRIVATE src/freestanding.c)
    set_target_properties(nn PROPERTIES POSITION_INDEPENDENT_CODE OFF)
    target_compile_options(nn PRIVATE
        -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0  # would turn printf into glibc's __printf_chk
        -fno-builtin-printf -fno-math-errno -fno-stack-protector -fno-pie)
    target_link_options(nn PRIVATE -static -nostdlib -no-pie)
    target_link_libraries(nn PRIVATE gcc)      # compiler helper routines
else()
    # exp() and sin() live in libm on Unix-like systems
    find_library(MATH_LIBRARY m)
    if(MATH_LIBRARY)
        target_link_libraries(nn PRIVATE ${MATH_LIBRARY})
    endif()
endif()
