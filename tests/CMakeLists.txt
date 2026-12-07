# ---------------------------------------------------------------------------
# Tests. doctest is fetched at a pinned tag (DECISIONS.md D3).
#
# Adding a test: create tests/engine/<Unit>Tests.cpp and list it in
# engine_tests below. doctest_discover_tests registers every TEST_CASE with
# CTest, so no other CMake change is needed.
#
# Tests must not read /assets/ (gitignored). Generate what a test needs at run
# time (see StateMachineTests.cpp) or use checked-in fixtures under tests/.
# ---------------------------------------------------------------------------
include(FetchContent)

FetchContent_Declare(
    doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG        v2.5.3
    GIT_SHALLOW    ON
    EXCLUDE_FROM_ALL
    SYSTEM
)
FetchContent_MakeAvailable(doctest)
include(${doctest_SOURCE_DIR}/scripts/cmake/doctest.cmake)

add_executable(engine_tests
    TestMain.cpp

    engine/RegistryTests.cpp
    engine/StateMachineTests.cpp
    engine/EventQueueTests.cpp
    engine/GameClockTests.cpp
    engine/ResultTests.cpp
)

target_link_libraries(engine_tests PRIVATE engine doctest::doctest)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(engine_tests PRIVATE -Wall -Wextra)
endif()

# MinGW: link the C++ runtime statically. doctest_discover_tests runs the exe
# during the build, and a shell whose PATH finds another toolchain's
# libstdc++-6.dll first (e.g. Git for Windows' mingw64) fails it with 0xc0000139.
if(MINGW)
    target_link_options(engine_tests PRIVATE -static-libgcc -static-libstdc++ -static)
endif()

doctest_discover_tests(engine_tests)
