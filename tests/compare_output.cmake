# Runs the nn program and compares its output and exit code with the
# expected ones. All builds (glibc, musl, TINYNN_NOSTDLIB) must print exactly
# tests/expected_output.txt; it has to be updated when the training changes:
#   build/nn > tests/expected_output.txt
#
#   cmake -DNN=<path to nn> -DEXPECTED=<expected output file> -P compare_output.cmake

execute_process(COMMAND "${NN}" OUTPUT_VARIABLE output RESULT_VARIABLE exit_code)
file(READ "${EXPECTED}" expected)

if(NOT exit_code EQUAL 0)
    message(FATAL_ERROR "nn exited with ${exit_code} (error threshold not reached?)\n${output}")
endif()

if(NOT output STREQUAL expected)
    message(FATAL_ERROR "output of nn differs from ${EXPECTED}:\n${output}")
endif()
