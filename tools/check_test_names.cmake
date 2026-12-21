# ---------------------------------------------------------------------------
# check_test_names.cmake — fails if a doctest case has a ";" in its name.
#
#   cmake -DTEST_EXECUTABLE=<exe> -P tools/check_test_names.cmake
#
# Runs after every link of a test executable (add_project_tests in
# cmake/ProjectHelpers.cmake). CMake separates lists with ";", so
# doctest_discover_tests would register such a case as two, neither of which
# exists: doctest runs nothing for them, and CTest reports both as passed.
# Exit code: 0 = clean, non-zero (FATAL_ERROR) = the names, one per line.
# ---------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.20)

if(NOT EXISTS "${TEST_EXECUTABLE}")
    message(FATAL_ERROR "check_test_names: no test executable '${TEST_EXECUTABLE}'")
endif()

execute_process(
    COMMAND "${TEST_EXECUTABLE}" --list-test-cases --no-colors
    OUTPUT_VARIABLE names
    RESULT_VARIABLE result
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "check_test_names: '${TEST_EXECUTABLE}' can't list its tests (${result}):\n${names}")
endif()

# A match with a ";" would itself be split, so it is replaced first.
string(REPLACE ";" "<semicolon>" names "${names}")
string(REGEX MATCHALL "[^\n]*<semicolon>[^\n]*" bad "${names}")
if(bad)
    list(JOIN bad "\n  " bad)
    message(FATAL_ERROR "Test names with a \";\", which CTest would never run (use \" - \" or a comma):\n  ${bad}")
endif()
