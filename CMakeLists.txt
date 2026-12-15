cmake_minimum_required(VERSION 3.20)

project(PokemonProject LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Default to Debug if the user didn't specify one 
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

include(FetchContent)

# Fetch SFML 3.1 from GitHub
FetchContent_Declare(
    SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG        3.1.0
    GIT_SHALLOW    ON
    EXCLUDE_FROM_ALL
    SYSTEM
)

FetchContent_MakeAvailable(SFML)

# SFML's bundled static FreeType calls HarfBuzz (auto-hinting), but SFML only
# gives the freetype target HarfBuzz's include dirs, not a link dependency.
# Without it the link line is "harfbuzz freetype" with no harfbuzz after
# freetype, and a binary that doesn't shape text itself (the tests, since
# S24 builds sf::Text only in SFMLRenderer) fails with undefined hb_* symbols.
# Declaring the edge makes freetype <-> harfbuzz a cycle, which CMake repeats
# on the link line. No new dependency: both libraries are already linked.
if(TARGET freetype AND TARGET harfbuzz)
    target_link_libraries(freetype INTERFACE harfbuzz)
endif()

add_subdirectory(engine)

# Tests (doctest, see tests/CMakeLists.txt). Run with: ctest --test-dir <build-dir>
option(POKEMON_BUILD_TESTS "Build the test executables and register them with CTest" ON)
if(POKEMON_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Fails the build if engine/ references the game (see the script header).
add_custom_target(check_engine_boundary ALL
    COMMAND ${CMAKE_COMMAND} -DENGINE_DIR=${CMAKE_SOURCE_DIR}/engine
            -P ${CMAKE_SOURCE_DIR}/tools/check_engine_boundary.cmake
    COMMENT "Checking engine/ has no game dependencies"
    VERBATIM
)

# Fails the build if a game layer includes one it may not (ARCHITECTURE.md
# section 3.2; see the script header), or includes the other game.
add_custom_target(check_layers ALL
    COMMAND ${CMAKE_COMMAND} -DGAME_ROOT=${CMAKE_SOURCE_DIR}
            -P ${CMAKE_SOURCE_DIR}/tools/check_layers.cmake
    COMMENT "Checking game layer includes"
    VERBATIM
)

# The same check for Flappy's layers (docs/flappy/PLAN.md).
add_custom_target(check_flappy_layers ALL
    COMMAND ${CMAKE_COMMAND} -DGAME_ROOT=${CMAKE_SOURCE_DIR} -DGAME=flappy
            -P ${CMAKE_SOURCE_DIR}/tools/check_layers.cmake
    COMMENT "Checking flappy layer includes"
    VERBATIM
)

# ---------------------------------------------------------------------------
# game — the RPG built on the engine (static library), so tests can link it.
# Content comes from the asset root (LaunchOptions, D10): game.json and
# the files found by folder (D42); nothing at runtime depends on the source tree.
# ---------------------------------------------------------------------------
add_library(game STATIC
    src/game/world/Map.cpp
    src/game/world/SpatialIndex.cpp

    src/game/ecs/GameComponents.cpp
    src/game/ecs/movement/MovementSystem.cpp
    src/game/ecs/movement/FreeSpot.cpp
    src/game/ecs/battle/BattleAISystem.cpp
    src/game/ecs/battle/MoveMotionSystem.cpp
    src/game/session/GameSession.cpp
    src/game/session/SceneLibrary.cpp
    src/game/session/SceneParser.cpp
    src/game/session/SceneSpawner.cpp
    src/game/session/SessionContent.cpp
    src/game/session/SessionNavigation.cpp
    src/game/session/SessionSpatial.cpp
    src/game/session/SessionSchedule.cpp
    src/game/ecs/player/PlayerCarryOver.cpp
    src/game/ecs/collision/CollisionSystem.cpp
    src/game/ecs/inventory/InventorySystem.cpp
    src/game/ecs/interaction/ItemPickupSystem.cpp
    src/game/ecs/interaction/WarpSystem.cpp
    src/game/domain/inventory/InventoryService.cpp
    src/game/domain/battle/BattleDirector.cpp
    src/game/domain/battle/DamageCalc.cpp
    src/game/domain/health/HealthService.cpp
    src/game/domain/progression/EvolutionService.cpp
    src/game/domain/progression/EvolutionTimeline.cpp
    src/game/domain/progression/ProgressionService.cpp
    src/game/domain/battle/MoveRunner.cpp
    src/game/domain/interaction/InteractionDirector.cpp
    src/game/domain/interaction/StepHandlers.cpp
    src/game/domain/items/ItemEffectHandlers.cpp

    src/game/state/GameplayState.cpp
    src/game/state/GameplayBindings.cpp
    src/game/state/MapRenderer.cpp
    src/game/state/HealthBarRenderer.cpp
    src/game/state/AimMarkerRenderer.cpp
    src/game/state/PlayerHudRenderer.cpp
    src/game/state/EvolutionAnimation.cpp
    src/game/state/EvolutionState.cpp
    src/game/state/DamagePopup.cpp
    src/game/state/PauseState.cpp
    src/game/state/InventoryState.cpp
    src/game/state/ChoiceState.cpp
    src/game/state/DialogueState.cpp
    src/game/state/StateFactory.cpp
    src/game/state/StateStackPresenter.cpp

    src/game/content/metadata/InteractionAssetMetadata.cpp
    src/game/content/metadata/StepRegistry.cpp
    src/game/content/metadata/Tileset.cpp
    src/game/content/metadata/ItemEffects.cpp
    src/game/content/metadata/ItemMetadata.cpp
    src/game/content/metadata/MoveMetadata.cpp
    src/game/content/metadata/MoveMotions.cpp
    src/game/content/metadata/Species.cpp
    src/game/content/metadata/TypeInfo.cpp
    src/game/content/GameAssets.cpp
    src/game/content/ContentManifestLoader.cpp

    src/game/app/PokemonGame.cpp
    src/game/app/LaunchOptions.cpp
    )

target_include_directories(game PUBLIC
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(game PUBLIC engine SFML::Graphics SFML::Window SFML::System)
add_dependencies(game check_engine_boundary check_layers)

add_executable(PokemonProject
    src/main.cpp
)

target_link_libraries(PokemonProject PRIVATE game)

# assets/ is copied next to the exe on every build (about 9 MB; plain
# copy_directory, since copy_directory_if_different needs CMake 3.26), so
# content edits need no reconfigure. The exe reads <exe dir>/assets by
# default (D10). The old copy is removed first: files are found by folder
# (D42), so one that was deleted or renamed in assets/ would still be loaded.
add_custom_target(copy_assets ALL
    COMMAND ${CMAKE_COMMAND} -E rm -rf $<TARGET_FILE_DIR:PokemonProject>/assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:PokemonProject>/assets
    COMMENT "Copying assets next to PokemonProject"
    VERBATIM
)
add_dependencies(PokemonProject copy_assets)

# ---------------------------------------------------------------------------
# flappy — a second game on the same engine (docs/flappy/PLAN.md): a
# one-button flapper drawn with flat rects. Depends on engine only; it never
# includes game/, and game/ never includes it (check_layers).
# ---------------------------------------------------------------------------
add_library(flappy STATIC
    src/flappy/content/FlappyTuning.cpp
    src/flappy/ecs/Systems.cpp
    src/flappy/domain/Domain.cpp
    src/flappy/session/FlappySession.cpp
    src/flappy/state/FlappyStates.cpp
    src/flappy/app/FlappyApp.cpp
    )

target_include_directories(flappy PUBLIC
    ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(flappy PUBLIC engine)
add_dependencies(flappy check_engine_boundary check_flappy_layers)

add_executable(Flappy
    src/flappy_main.cpp
)

target_link_libraries(Flappy PRIVATE flappy)

# flappy_assets/ next to the exe (default asset root, see FlappyLaunch), plus
# the RPG's UI font, so the repo holds one copy of it (docs/flappy/PLAN.md F3).
add_custom_target(copy_flappy_assets ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/flappy_assets $<TARGET_FILE_DIR:Flappy>/flappy_assets
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:Flappy>/flappy_assets/fonts
    COMMAND ${CMAKE_COMMAND} -E copy
            ${CMAKE_SOURCE_DIR}/assets/fonts/Pixfay.otf ${CMAKE_SOURCE_DIR}/assets/fonts/Readme-1.txt
            $<TARGET_FILE_DIR:Flappy>/flappy_assets/fonts
    COMMENT "Copying flappy assets next to Flappy"
    VERBATIM
)
add_dependencies(Flappy copy_flappy_assets)
