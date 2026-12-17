# ---------------------------------------------------------------------------
# Flappy's tests (docs/03_flappy/PLAN.md). Added by games/flappy/CMakeLists.txt
# when POKEMON_BUILD_TESTS is on; doctest is fetched by the root CMakeLists
# (D3). Links only the flappy library (and so the engine).
#
# Adding a test: create games/flappy/tests/<Unit>Tests.cpp and list it in
# flappy_tests below. doctest_discover_tests registers every TEST_CASE with
# CTest, so no other CMake change is needed.
# ---------------------------------------------------------------------------
add_project_tests(flappy_tests SOURCES
    FlappyTuningTests.cpp
    SystemsTests.cpp
    DifficultyTests.cpp
    ScoreServiceTests.cpp
    FlappySessionTests.cpp
    FlappyStatesTests.cpp
    FlappyAppTests.cpp
    LIBS flappy engine_test_support
)
