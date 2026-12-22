# PokemonProject

A creature-collecting 2D RPG in C++20, built on its own small engine over SFML 3.1. The player walks a tile map,
meets wandering creatures, picks up and uses items, and talks to objects that run scripted interactions.

## Build

Requirements: CMake 3.20 or later, a C++20 compiler and Ninja. SFML 3.1.0 and doctest are fetched by CMake at
configure time. The project is developed on Windows with the MSYS2 MinGW toolchain.

```bash
cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure
```

Use `build-release` and `-DCMAKE_BUILD_TYPE=Release` for an optimised build. Debug builds define `ENGINE_DEBUG`:
TRACE logging, collision boxes drawn, F5 to cycle maps, F7 to level up, F8 to teach moves, F9 to add a Pokemon to the team, F10 to change the leader, and extra ECS checks. Asserts are active in both.

Every build also runs two checks that fail it on a broken rule: `tools/check_engine_boundary.cmake` (the engine never
refers to the game) and `tools/check_layers.cmake` (a game's layers include only the layers below them; each game's table is its `layers.cmake`).

## Run

```powershell
build-debug\PokemonRPG.exe
build-debug\PokemonRPG.exe --assets games\pokemon_rpg\assets --log my.log
```

The game reads assets from `<exe dir>/assets` (the build copies `games/pokemon_rpg/assets/` there), or from `--assets <dir>` or the
`POKEMON_ASSETS` environment variable. It logs to `<exe dir>/game.log`, or to `--log <path>`. Content errors stop
startup with one FATAL line in the log listing every problem.

Start the game from PowerShell or cmd. From Git Bash it fails to start (`0xc0000139`), because Git's own
`libstdc++-6.dll` comes first on that shell's `PATH`.

Controls: WASD or arrows to move, Left Shift to sprint, Space to jump, E or left click to interact and to go on in a dialogue, P to throw a Pokeball at the mouse, T for the team, I for the inventory, Escape to pause.
In a battle: left click, right click, E and Q use the four moves (aimed at the mouse), and 1–6 switch to that Pokemon of the team.

## Maps

The scene files in `games/pokemon_rpg/assets/scenes/` are generated: **edit the Tiled map in `games/pokemon_rpg/maps/`, not the scene file**, then run
`python games/pokemon_rpg/scripts/import_tiled.py` (Python 3.9 or later). `python games/pokemon_rpg/scripts/import_tiled.py --check` fails if a scene
differs from its map. What a map may contain is in the [format, §6.1](docs/04_assets/FORMAT.md#61-painting-a-scene-in-tiled).

## Layout

| Path | What |
|---|---|
| `engine/` | The engine (static library `engine`): application loop, ECS, rendering, assets, events, input |
| `games/pokemon_rpg/` | The RPG: static library `pokemon_rpg` (`include/pokemon_rpg/<layer>`, `src/<layer>`), executable `PokemonRPG` (`app/main.cpp`), tests `pokemon_rpg_tests` with fixtures (`tests/`), layer table (`layers.cmake`) |
| `games/pokemon_rpg/assets/` | Content: `game.json` names the start scene, the player and the font. Every other file is found by its folder ([format](docs/04_assets/FORMAT.md)) |
| `games/pokemon_rpg/maps/` | The [Tiled](https://www.mapeditor.org/) maps the scenes are generated from (not shipped) |
| `docs/08_archive/` | Old content and metadata that the game doesn't read or ship |
| `games/flappy/` | A second game on the same engine: static library `flappy`, executable `Flappy`, tests `flappy_tests`, content `assets/` (copied next to the exe as `flappy_assets/`), the same shape as the RPG |
| `tools/` | Build-time architecture checks |
| `cmake/` | CMake helpers the targets share (warnings, test executables, asset copies) |
| `games/pokemon_rpg/scripts/` | Offline Python content tools (not part of the build) |

## Documentation

- [docs/01_architecture/](docs/01_architecture/README.md): how the code works now, module by module, with diagrams.
  Start with the [project overview](docs/01_architecture/project-overview.md).
- [ARCHITECTURE.md](ARCHITECTURE.md): the target design and the rules behind it.
- [docs/02_refactor/](docs/02_refactor/): the architecture refactor's plan, progress log and decisions.
- [docs/04_assets/](docs/04_assets/PLAN.md): the plan for the asset format, and the [format](docs/04_assets/FORMAT.md) itself.
- [docs/09_pokemon_rpg/design/](docs/09_pokemon_rpg/design/): early design notes.

## Credits

An unofficial, non-commercial fan project. Credits, licences and the disclaimer:
[games/pokemon_rpg/assets/credits/CREDITS.md](games/pokemon_rpg/assets/credits/CREDITS.md).
