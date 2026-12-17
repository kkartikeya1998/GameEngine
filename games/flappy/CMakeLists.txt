# ---------------------------------------------------------------------------
# flappy — a second game on the same engine (docs/03_flappy/PLAN.md): a
# one-button flapper drawn with flat rects (restructure R04, D71). Added by the
# root CMakeLists.txt, after the engine, the checks and the RPG (whose UI font
# it copies). Depends on engine only; it never includes pokemon_rpg/, and
# pokemon_rpg/ never includes it (check_layers).
#
#   flappy        static library (include/flappy/<layer>, src/<layer>)
#   Flappy        the exe (app/main.cpp), built into the build root
#   flappy_tests  tests/, when POKEMON_BUILD_TESTS is on
# ---------------------------------------------------------------------------
add_library(flappy STATIC
    src/content/FlappyTuning.cpp
    src/ecs/Systems.cpp
    src/domain/Domain.cpp
    src/session/FlappySession.cpp
    src/state/FlappyStates.cpp
    src/app/FlappyApp.cpp
    )

target_include_directories(flappy PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(flappy PUBLIC engine)
add_dependencies(flappy check_engine_boundary check_flappy_layers)

add_executable(Flappy
    app/main.cpp
)

target_link_libraries(Flappy PRIVATE flappy)

# In the build root, as before the move: <build>/Flappy.exe, with its
# flappy_assets/ next to it.
set_target_properties(Flappy PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# assets/ next to the exe as flappy_assets/ (the default asset root, see
# FlappyLaunch), plus the RPG's UI font, so the repo holds one copy of it
# (docs/03_flappy/PLAN.md F3).
copy_assets_next_to(Flappy ${CMAKE_CURRENT_SOURCE_DIR}/assets TARGET copy_flappy_assets DEST flappy_assets
    EXTRA_FILES ${CMAKE_SOURCE_DIR}/games/pokemon_rpg/assets/fonts/Pixfay.otf
                ${CMAKE_SOURCE_DIR}/games/pokemon_rpg/assets/fonts/Readme-1.txt
    EXTRA_DEST fonts
)

if(POKEMON_BUILD_TESTS)
    add_subdirectory(tests)
endif()
