# ---------------------------------------------------------------------------
# Flappy's tests (until R04 moves them to games/flappy/tests). doctest is
# fetched by the root CMakeLists (D3); the engine's tests are in engine/tests
# (R02), the RPG's in games/pokemon_rpg/tests (R03).
#
# Adding a test: create tests/flappy/<Unit>Tests.cpp and list it in
# flappy_tests below. doctest_discover_tests registers every TEST_CASE with
# CTest, so no other CMake change is needed.
# ---------------------------------------------------------------------------

# Flappy (docs/flappy/PLAN.md): links only the flappy library (and so the engine).
add_project_tests(flappy_tests SOURCES
    flappy/FlappyTuningTests.cpp
    flappy/SystemsTests.cpp
    flappy/DifficultyTests.cpp
    flappy/ScoreServiceTests.cpp
    flappy/FlappySessionTests.cpp
    flappy/FlappyStatesTests.cpp
    flappy/FlappyAppTests.cpp
    LIBS flappy
)
