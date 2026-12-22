# Architecture documentation

How **PokemonProject** works today: a C++20 / SFML 3.1 2D engine (`engine/`), a creature-collecting RPG built on it
(`games/pokemon_rpg/`), and a second, unrelated game on the same engine (`games/flappy/`). These pages describe the
current code and were checked against it in refactor step S30 and again at the end of the restructure (R19). Where the target design in [ARCHITECTURE.md](../../ARCHITECTURE.md) and these pages differ, these pages describe
what the code does.

Start with [project-overview.md](project-overview.md): build targets, layers, the component graph, one frame, and
startup.

## Engine modules (`engine/`, static library `engine`)

| Page | Scope |
|---|---|
| [engine-core](modules/engine-core.md) | `Application`, `IGame`, `EngineConfig`, `EngineServices`, `StateMachine` / `IGameState`, `GameClock`, `FrameTime` |
| [engine-ecs](modules/engine-ecs.md) | `EntityID`, `Registry`, `ComponentPool`, `ComponentRegistry`, `PrefabLibrary`, `SystemScheduler`, engine components and systems |
| [engine-physics](modules/engine-physics.md) | `Volume`, `ZSpan`, `Boxes`: a collider as a box in the world; `Sweep`: a box on its way; `Slide`: a step along what is in the way; `Shapes`: ellipses and convex shapes against a box; `Ballistics`: arcs and falls; `SpatialIndex`: who is near |
| [engine-render](modules/engine-render.md) | `RenderSystem`, sort keys, culling, `IRenderer` / `SFMLRenderer`, `ResourceCache` |
| [engine-assets](modules/engine-assets.md) | `AssetDatabase`, sections, validation and linking, repositories, `IAssetResolver`, `JsonReader`, `findAssetFiles` |
| [engine-events](modules/engine-events.md) | `EventBus`, `Subscription`, `SubscriptionSet` |
| [engine-input](modules/engine-input.md) | `InputManager`, `KeyBindings`, `ICommand` |
| [engine-support](modules/engine-support.md) | Logging, `Result`, asserts, exceptions, math, `Random`, `LifetimeToken`, `TypeDispatcher` |

## Game modules (`games/pokemon_rpg/include/pokemon_rpg`, `games/pokemon_rpg/src`)

Listed in layer order: each may include only the layers above it in this table (checked by `tools/check_layers.cmake` against `games/pokemon_rpg/layers.cmake`).

| Page | Layer | Scope |
|---|---|---|
| [game-core](modules/game-core.md) | `core` | `GameConfig`, `GameContext`, `ContentManifest` (and the game's use of `engine::Random`) |
| [game-events](modules/game-events.md) | `events` | The game's event structs |
| [game-content](modules/game-content.md) | `content` | Game asset sections, interaction steps, item effects, the `game.json` loader |
| [game-world](modules/game-world.md) | `world` | `World`, `Map`, `INavigationQuery` |
| [game-ecs](modules/game-ecs.md) | `ecs` | Game components, systems and factories |
| [game-domain](modules/game-domain.md) | `domain` | `InteractionDirector`, `BattleDirector`, `InventoryService`, item effect handlers, `HealthService`, `ProgressionService`, `EvolutionService`, `PartyService`, `CaptureService` |
| [game-session](modules/game-session.md) | `session` | `GameSession`, the system schedule, loading and changing scenes |
| [game-state-ui](modules/game-state-ui.md) | `state`, `ui` | Game states, `GameplayRenderer`, `BattleHudRenderer`, `FeedbackPopups`, `StateFactory`, `StateStackPresenter`, menus |
| [game-app](modules/game-app.md) | `app` | `main`, `LaunchOptions`, `PokemonGame` |

Across layers: [game-battle](modules/game-battle.md), the real-time battle from content to screen (types, species,
moves, the director, the AI, the dash, the bars), and the shipped battles.
[game-progression](modules/game-progression.md): experience, levels and evolution (the curves, the two services,
forms, the evolution screen, the HUD).

## Second game (`games/flappy/include/flappy`, `games/flappy/src`)

| Page | Scope |
|---|---|
| [flappy](modules/flappy.md) | A one-button flapper drawn with rects: all its layers on one page, with one frame as a sequence of engine and Flappy calls |
| [ENGINE-REUSE.md](../03_flappy/ENGINE-REUSE.md) | Which engine pieces Flappy uses and how (with call sites), which it leaves out, what it implements itself and why, the RPG and Flappy on the same seams, the one engine change and the gaps that are candidates for the engine |

Each module page has: overview, important types, a class diagram, ownership and lifetime, at least one flowchart or
sequence diagram of its runtime behaviour, notes and risks, and source references.

## Diagram conventions

All diagrams are Mermaid. Every class and edge in a diagram exists in the code; a diagram leaves out members and
types that don't matter to the point it makes.

| Mermaid | Meaning | In the code |
|---|---|---|
| `A <\|-- B` | B inherits A | `class B : public A` |
| `A <\|.. B` | B implements interface A | `class B : public A` with A all pure virtual |
| `A *-- B` | A owns B | value member or `std::unique_ptr` |
| `A o-- B` | A shares B | `std::shared_ptr` |
| `A --> B` | A refers to B, doesn't own it | reference or raw pointer member |
| `A ..> B` | A uses B | parameter, local, return value, or a call |

- Templates are written `T~Arg~`. A raw-pointer return is `T_ptr` (Mermaid reads a trailing `*` as abstract); a
  trailing `*` after the parentheses means pure virtual. `$` marks a static member.
- `<<namespace>>` and `<<function>>` classes stand for free functions grouped in a namespace or a single factory
  function.
- Labels are quoted; `<` and `>` in labels are written `#lt;` and `#gt;`.

Source references name files, not lines, unless a line number helps; line numbers drift.

## Related documents

- [ARCHITECTURE.md](../../ARCHITECTURE.md): the target design, the rules behind the layers, and the mapping from the
  old code (§9).
- [docs/02_refactor/](../02_refactor/): the refactor plan, its progress log and decisions.
- [docs/07_restructure/](../07_restructure/README.md): the restructure (layout, namespaces, names, shared helpers), finished.
- [docs/03_flappy/](../03_flappy/): Flappy's plan, progress log and engine-reuse write-up.
- [docs/09_pokemon_rpg/design/](../09_pokemon_rpg/design/): early design notes and sketches (historical).
