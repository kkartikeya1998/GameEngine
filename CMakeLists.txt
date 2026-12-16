cmake_minimum_required(VERSION 3.20)

project(PokemonProject LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Default to Debug if the user didn't specify one 
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

include(FetchContent)

# project_warnings, add_project_tests, copy_assets_next_to (see the file header).
include(${CMAKE_SOURCE_DIR}/cmake/ProjectHelpers.cmake)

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

# Tests: doctest, fetched at a pinned tag (D3). The engine's are in
# engine/tests, the RPG's in games/pokemon_rpg/tests, Flappy's in tests/. Run with: ctest --test-dir <build-dir>
option(POKEMON_BUILD_TESTS "Build the test executables and register them with CTest" ON)
if(POKEMON_BUILD_TESTS)
    enable_testing()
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
endif()

# engine/CMakeLists.txt reads ENGINE_BUILD_TESTS (an option there).
set(ENGINE_BUILD_TESTS ${POKEMON_BUILD_TESTS})
add_subdirectory(engine)

if(POKEMON_BUILD_TESTS)
    add_subdirectory(tests)
endif()

# Fails the build if engine/ references the game (see the script header).
add_custom_target(check_engine_boundary ALL
    COMMAND ${CMAKE_COMMAND} -DENGINE_DIR=${CMAKE_SOURCE_DIR}/engine
            -P ${CMAKE_SOURCE_DIR}/tools/check_engine_boundary.cmake
    COMMENT "Checking engine/ has no game dependencies"
    VERBATIM
)

# Fails the build if an RPG layer includes one it may not (ARCHITECTURE.md
# section 3.2; see the script header), or includes the other game.
add_custom_target(check_layers ALL
    COMMAND ${CMAKE_COMMAND} -DGAME=pokemon_rpg
            -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/games/pokemon_rpg/include/pokemon_rpg
            -DSRC_DIR=${CMAKE_SOURCE_DIR}/games/pokemon_rpg/src
            -DLAYERS=${CMAKE_SOURCE_DIR}/games/pokemon_rpg/layers.cmake
            -P ${CMAKE_SOURCE_DIR}/tools/check_layers.cmake
    COMMENT "Checking pokemon_rpg layer includes"
    VERBATIM
)

# The same check for Flappy's layers (docs/flappy/PLAN.md).
# Its table is in tools/ until Flappy moves to games/flappy (R04).
add_custom_target(check_flappy_layers ALL
    COMMAND ${CMAKE_COMMAND} -DGAME=flappy
            -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/include/flappy
            -DSRC_DIR=${CMAKE_SOURCE_DIR}/src/flappy
            -DLAYERS=${CMAKE_SOURCE_DIR}/tools/flappy_layers.cmake
            -P ${CMAKE_SOURCE_DIR}/tools/check_layers.cmake
    COMMENT "Checking flappy layer includes"
    VERBATIM
)

# ---------------------------------------------------------------------------
# pokemon_rpg — the RPG: the library, PokemonRPG and pokemon_rpg_tests
# (games/pokemon_rpg/CMakeLists.txt).
# ---------------------------------------------------------------------------
add_subdirectory(games/pokemon_rpg)

# ---------------------------------------------------------------------------
# flappy — a second game on the same engine (docs/flappy/PLAN.md): a
# one-button flapper drawn with flat rects. Depends on engine only; it never
# includes pokemon_rpg/, and pokemon_rpg/ never includes it (check_layers).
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
copy_assets_next_to(Flappy ${CMAKE_SOURCE_DIR}/flappy_assets TARGET copy_flappy_assets
    EXTRA_FILES ${CMAKE_SOURCE_DIR}/games/pokemon_rpg/assets/fonts/Pixfay.otf
                ${CMAKE_SOURCE_DIR}/games/pokemon_rpg/assets/fonts/Readme-1.txt
    EXTRA_DEST fonts
)
