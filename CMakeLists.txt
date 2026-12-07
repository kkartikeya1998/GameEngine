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

add_executable(PokemonProject
    src/main.cpp

    src/game/world/World.cpp
    src/game/world/MapLoader.cpp
    src/game/world/Map.cpp

    src/game/ecs/movement/MovementSystem.cpp
    src/game/gameplay/GameController.cpp
    src/game/ecs/factories/GameEntityFactory.cpp
    src/game/ecs/collision/CollisionSystem.cpp
    src/game/ecs/inventory/InventorySystem.cpp
    src/game/ecs/interaction/ItemPickupSystem.cpp

    src/game/state/GameplayState.cpp
    src/game/state/PauseState.cpp
    src/game/state/InventoryState.cpp
    src/game/state/DialogueState.cpp
    src/game/state/StateFactory.cpp

    src/game/assets/metadata/InteractionAssetMetadata.cpp
    src/game/assets/metadata/ItemMetadata.cpp
    src/game/assets/GameAssets.cpp

    src/game/events/GameplayEventHandler.cpp

    src/game/core/PokemonGame.cpp
    )

target_include_directories(PokemonProject PRIVATE
    ${CMAKE_SOURCE_DIR}/include
)

# ENGINE_DEBUG comes from engine (PUBLIC).
target_compile_definitions(PokemonProject PRIVATE
    PROJECT_ROOT=\"${CMAKE_SOURCE_DIR}\"
)

target_link_libraries(PokemonProject PRIVATE engine SFML::Graphics SFML::Window SFML::System)
add_dependencies(PokemonProject check_engine_boundary)

set(ASSETS_DIR ${CMAKE_SOURCE_DIR}/assets)
file(COPY ${ASSETS_DIR} DESTINATION ${CMAKE_BINARY_DIR})