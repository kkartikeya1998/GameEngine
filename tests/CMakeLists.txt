# ---------------------------------------------------------------------------
# The games' tests. doctest is fetched by the root CMakeLists (D3); the
# engine's tests are in engine/tests (R02).
#
# Adding a test: create tests/<game|flappy>/<Unit>Tests.cpp and list it in
# game_tests or flappy_tests below. doctest_discover_tests registers every
# TEST_CASE with CTest, so no other CMake change is needed.
#
# Generate what a test needs at run time (TempFolder.h, from
# engine_test_support) or use checked-in fixtures under tests/game/fixtures/
# (GAME_TEST_FIXTURES_DIR). Only ShippedContentTests.cpp reads assets/
# (GAME_ASSETS_DIR), so a content change can't break any other test.
# ---------------------------------------------------------------------------

add_project_tests(game_tests SOURCES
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
    LIBS game engine_test_support
)
target_compile_definitions(game_tests PRIVATE
    GAME_TEST_FIXTURES_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/game/fixtures\"
    GAME_ASSETS_DIR=\"${PROJECT_SOURCE_DIR}/assets\"
)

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
