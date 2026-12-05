cmake_minimum_required(VERSION 3.13)

project(TinyNeuralNetwork VERSION 0.03 LANGUAGES C)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(TINYNN_SMALL "Optimize the size of the executable (strip, drop unused sections)" ON)
option(TINYNN_NOSTDLIB "Build without any C library (static, own replacements, x86_64 Linux only)" OFF)
option(TINYNN_TESTS "Build the unit tests (run them with ctest)" ON)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    set(TINYNN_WARNINGS -Wall -Wextra)
endif()

# exp() and sin() live in libm on Unix-like systems
find_library(MATH_LIBRARY m)

# src/freestanding.c uses x86_64 Linux system calls and GCC/Clang inline assembly
if(CMAKE_SYSTEM_NAME STREQUAL "Linux"
   AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64)$"
   AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    set(TINYNN_FREESTANDING_SUPPORTED ON)
else()
    set(TINYNN_FREESTANDING_SUPPORTED OFF)
endif()

# the network as a library, used by the program and the tests
add_library(tinynn STATIC src/TinyNN.c)
target_include_directories(tinynn PUBLIC src)
target_compile_options(tinynn PRIVATE ${TINYNN_WARNINGS})
if(MATH_LIBRARY)
    target_link_libraries(tinynn PUBLIC ${MATH_LIBRARY})
endif()

# the program
if(TINYNN_NOSTDLIB)
    if(NOT TINYNN_FREESTANDING_SUPPORTED)
        message(FATAL_ERROR "TINYNN_NOSTDLIB needs GCC or Clang on x86_64 Linux")
    endif()

    # compiled from source with its own flags; src/freestanding.c replaces libc/libm
    add_executable(nn src/main.c src/TinyNN.c src/freestanding.c)
    target_include_directories(nn PRIVATE src)
    set_target_properties(nn PROPERTIES POSITION_INDEPENDENT_CODE OFF)
    target_compile_options(nn PRIVATE
        -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0  # would turn printf into glibc's __printf_chk
        -fno-builtin-printf -fno-math-errno -fno-stack-protector -fno-pie)
    target_link_options(nn PRIVATE -static -nostdlib)
    target_link_libraries(nn PRIVATE gcc)      # compiler helper routines
else()
    add_executable(nn src/main.c)
    target_link_libraries(nn PRIVATE tinynn)
endif()

target_compile_options(nn PRIVATE ${TINYNN_WARNINGS})

if(TINYNN_SMALL AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang" AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    # -Os comes after the build type's -O flags and wins; costs no measurable speed here
    foreach(target tinynn nn)
        target_compile_options(${target} PRIVATE
            -Os -ffunction-sections -fdata-sections -fno-asynchronous-unwind-tables)
    endforeach()
    target_link_options(nn PRIVATE
        -s -Wl,--gc-sections -Wl,-z,noseparate-code -Wl,--build-id=none)
endif()

# tests
if(TINYNN_TESTS)
    enable_testing()

    add_executable(test_tinynn tests/test_tinynn.c)
    target_link_libraries(test_tinynn PRIVATE tinynn)
    target_compile_options(test_tinynn PRIVATE ${TINYNN_WARNINGS})
    add_test(NAME unit_tinynn COMMAND test_tinynn)

    if(TINYNN_FREESTANDING_SUPPORTED)
        add_executable(test_freestanding tests/test_freestanding.c)
        target_include_directories(test_freestanding PRIVATE src)
        target_compile_options(test_freestanding PRIVATE ${TINYNN_WARNINGS})
        if(MATH_LIBRARY)
            target_link_libraries(test_freestanding PRIVATE ${MATH_LIBRARY})
        endif()
        add_test(NAME unit_freestanding COMMAND test_freestanding)
    endif()

    # the program itself: reaches the error threshold and prints the expected output
    add_test(NAME program_output
        COMMAND ${CMAKE_COMMAND}
            -DNN=$<TARGET_FILE:nn>
            -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/tests/expected_output.txt
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/compare_output.cmake)
endif()
