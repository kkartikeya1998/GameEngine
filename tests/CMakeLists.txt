# ---------------------------------------------------------------------------
# Tests. doctest is fetched at a pinned tag (DECISIONS.md D3).
#
# Adding a test: create tests/<engine|game|flappy>/<Unit>Tests.cpp and list it
# in engine_tests, game_tests or flappy_tests below. doctest_discover_tests
# registers every TEST_CASE with CTest, so no other CMake change is needed.
#
# Generate what a test needs at run time (see TempFolder.h) or use checked-in
# fixtures under tests/game/fixtures/ (GAME_TEST_FIXTURES_DIR). Only
# ShippedContentTests.cpp reads assets/ (GAME_ASSETS_DIR), so a content change
# can't break any other test.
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
    engine/ComponentPoolTests.cpp
    engine/StateMachineTests.cpp
    engine/EventBusTests.cpp
    engine/GameClockTests.cpp
    engine/ResultTests.cpp
    engine/AnimationSystemTests.cpp
    engine/RenderSystemTests.cpp
    engine/ResourceCacheTests.cpp
    engine/Vec2Tests.cpp
    engine/RectTests.cpp
    engine/SystemSchedulerTests.cpp
    engine/AssetDatabaseTests.cpp
    engine/JsonReaderTests.cpp
    engine/ComponentRegistryTests.cpp
    engine/AssetFilesTests.cpp
    engine/PrefabLibraryTests.cpp
    engine/SheetTests.cpp
    engine/AnimationSetTests.cpp
    engine/EngineComponentsTests.cpp
    engine/FileSystemAssetResolverTests.cpp
    engine/InputManagerTests.cpp
    engine/KeyBindingsTests.cpp
    engine/SfmlInputTests.cpp
    engine/SortKeyTests.cpp
    engine/CullingTests.cpp
    engine/CameraViewTests.cpp
)

target_link_libraries(engine_tests PRIVATE engine)
# White-box: SfmlInputTests checks the engine-private SFML key/event mapping (D35).
target_include_directories(engine_tests PRIVATE ${PROJECT_SOURCE_DIR}/engine/src)

# MinGW: link the C++ runtime statically (D11). doctest_discover_tests runs
# the exe during the build, and a shell whose PATH finds another toolchain's
# libstdc++-6.dll first (e.g. Git for Windows' mingw64) fails it with 0xc0000139.
function(configure_test_target target)
    target_link_libraries(${target} PRIVATE doctest::doctest)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
    if(MINGW)
        target_link_options(${target} PRIVATE -static-libgcc -static-libstdc++ -static)
    endif()
    doctest_discover_tests(${target} TEST_PREFIX "${target}: ")
endfunction()

configure_test_target(engine_tests)

# Death test (D37): Registry::add on a dead id must abort through ENGINE_ASSERT.
# ENGINE_ASSERT has no handler hook, so this is its own executable and ctest
# entry: it passes only if the assertion message is printed, and fails if the
# program reports that add returned. Not a doctest case, so ctest's total is
# engine_tests --count + game_tests --count + flappy_tests --count + 1.
add_executable(registry_death_test engine/RegistryDeathTest.cpp)
target_link_libraries(registry_death_test PRIVATE engine)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(registry_death_test PRIVATE -Wall -Wextra)
endif()
if(MINGW)
    target_link_options(registry_death_test PRIVATE -static-libgcc -static-libstdc++ -static)
endif()
add_test(NAME "registry_death_test: add on a dead id asserts" COMMAND registry_death_test)
set_tests_properties("registry_death_test: add on a dead id asserts" PROPERTIES
    PASS_REGULAR_EXPRESSION "Assertion failed: alive\\(id\\)"
    FAIL_REGULAR_EXPRESSION "returned without asserting"
)

# Death test (D38): add/remove on a pool that Registry::each is iterating
# asserts through ENGINE_ASSERT_DEBUG, which compiles out under NDEBUG. Built
# and registered in Debug only, so ctest's total is engine_tests --count +
# game_tests --count + flappy_tests --count + 2 in Debug and + 1 in Release.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_executable(registry_each_guard_death_test engine/RegistryEachGuardDeathTest.cpp)
    target_link_libraries(registry_each_guard_death_test PRIVATE engine)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(registry_each_guard_death_test PRIVATE -Wall -Wextra)
    endif()
    if(MINGW)
        target_link_options(registry_each_guard_death_test PRIVATE -static-libgcc -static-libstdc++ -static)
    endif()
    add_test(NAME "registry_each_guard_death_test: add inside each asserts" COMMAND registry_each_guard_death_test)
    set_tests_properties("registry_each_guard_death_test: add inside each asserts" PROPERTIES
        PASS_REGULAR_EXPRESSION "Assertion failed: iterating_ == 0"
        FAIL_REGULAR_EXPRESSION "returned without asserting"
    )
endif()

# ECS iteration benchmark (S28, D38). Not registered with ctest: run
# ecs_benchmark by hand from a Release build.
add_executable(ecs_benchmark engine/EcsBenchmark.cpp)
target_link_libraries(ecs_benchmark PRIVATE engine)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ecs_benchmark PRIVATE -Wall -Wextra)
endif()
if(MINGW)
    target_link_options(ecs_benchmark PRIVATE -static-libgcc -static-libstdc++ -static)
endif()

add_executable(game_tests
    TestMain.cpp

    game/InventorySystemTests.cpp
    game/InventoryServiceTests.cpp
    game/ItemPickupSystemTests.cpp
    game/MapTests.cpp
    game/TilesetTests.cpp
    game/MapRendererTests.cpp
    game/HealthBarTests.cpp
    game/AimMarkerTests.cpp
    game/PlayerHudTests.cpp
    game/EvolutionAnimationTests.cpp
    game/TextWrapTests.cpp
    game/MovementSystemTests.cpp
    game/FreeSpotTests.cpp
    game/SessionNavigationTests.cpp
    game/SpatialIndexTests.cpp
    game/SessionSpatialTests.cpp
    game/CollisionSystemTests.cpp
    game/InteractionSystemTests.cpp
    game/WarpSystemTests.cpp
    game/CreatureAISystemTests.cpp
    game/SceneParserTests.cpp
    game/SceneLibraryTests.cpp
    game/SessionContentTests.cpp
    game/ShippedContentTests.cpp
    game/RandomTests.cpp
    game/GameConfigTests.cpp
    game/PokemonGameTests.cpp
    game/UILayoutResolverTests.cpp
    game/GameSessionTests.cpp
    game/SessionScheduleTests.cpp
    game/BattleAISystemTests.cpp
    game/BattleDirectorTests.cpp
    game/DamageCalcTests.cpp
    game/ExperienceTests.cpp
    game/HealthServiceTests.cpp
    game/ProgressionServiceTests.cpp
    game/EvolutionServiceTests.cpp
    game/EvolutionTimelineTests.cpp
    game/MoveMotionSystemTests.cpp
    game/DamagePopupTests.cpp
    game/InteractionDirectorTests.cpp
    game/InteractionAssetMetadataTests.cpp
    game/StepRegistryTests.cpp
    game/ItemEffectRegistryTests.cpp
    game/ItemMetadataTests.cpp
    game/SpeciesTests.cpp
    game/MoveTests.cpp
    game/StateStackPresenterTests.cpp
    game/GameAssetsTests.cpp
    game/ContentManifestLoaderTests.cpp
    game/LaunchOptionsTests.cpp
    game/GameComponentsTests.cpp
    game/SpriteDepthTests.cpp
    game/GameplayBindingsTests.cpp
)

target_link_libraries(game_tests PRIVATE game)
target_compile_definitions(game_tests PRIVATE
    GAME_TEST_FIXTURES_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/game/fixtures\"
    GAME_ASSETS_DIR=\"${PROJECT_SOURCE_DIR}/assets\"
)
configure_test_target(game_tests)

# Flappy (docs/flappy/PLAN.md): links only the flappy library (and so the engine).
add_executable(flappy_tests
    TestMain.cpp

    flappy/FlappyTuningTests.cpp
    flappy/SystemsTests.cpp
    flappy/DifficultyTests.cpp
    flappy/ScoreServiceTests.cpp
    flappy/FlappySessionTests.cpp
    flappy/FlappyStatesTests.cpp
    flappy/FlappyAppTests.cpp
)

target_link_libraries(flappy_tests PRIVATE flappy)
configure_test_target(flappy_tests)
