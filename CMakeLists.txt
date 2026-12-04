cmake_minimum_required(VERSION 3.13)

project(TinyNeuralNetwork VERSION 0.02 LANGUAGES C)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(TINYNN_SMALL "Optimize the size of the executable (strip, drop unused sections)" ON)

add_executable(nn src/TinyNN.c)

target_include_directories(nn PRIVATE src)
set_target_properties(nn PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON C_EXTENSIONS ON)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(nn PRIVATE -Wall -Wextra)

    if(TINYNN_SMALL AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
        target_compile_options(nn PRIVATE
            -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables)
        target_link_options(nn PRIVATE
            -s -Wl,--gc-sections -Wl,-z,noseparate-code -Wl,--build-id=none)
    endif()
endif()

# exp() and sin() live in libm on Unix-like systems
find_library(MATH_LIBRARY m)
if(MATH_LIBRARY)
    target_link_libraries(nn PRIVATE ${MATH_LIBRARY})
endif()
