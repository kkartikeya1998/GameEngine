# Battle system

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Real-time battles in the world: a creature can be fought when the player presses E next to it (choosing from a menu when
several interactions are in reach) or walks into its proximity radius. Combatants show health bars, the player attacks
with the keys 1–4 (one per move slot, Tackle on 1) towards the mouse, and damage comes from stats, move category (physical/special) and types.

| Document | Role |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | The **target** design: layers, content format, components, the `BattleDirector`, events, frame schedule, diagrams, extension points for special attacks |
| [PLAN.md](PLAN.md) | Steps B01–B12: goal, *Do* list and *Done when* of each, the smoke test |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log, **next step** |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D50–D62 (shared log). D56 records the owner's answers |

How the code does it now: [game-battle](../01_architecture/modules/game-battle.md). Related: the whole-game target
[ARCHITECTURE.md](../../ARCHITECTURE.md), the content format
[FORMAT.md](../04_assets/FORMAT.md), and how interactions work today
[interactions.md](../04_assets/architecture/interactions.md).

## The big picture

```mermaid
flowchart LR
    subgraph start["Starting"]
        E["E in reach"] --> C{"several<br/>candidates?"}
        C -->|yes| M["pick menu<br/>(ChoiceState)"]
        C -->|no| S
        M --> S["interaction script"]
        PX["proximity radius<br/>entered"] --> S
    end
    S -->|"battle step"| BD["BattleDirector<br/>(domain, owned by GameSession)"]
    subgraph fight["Fighting (each fixed step)"]
        IN["key 1–4 → slot, mouse → aim"] --> CMD["BattleCommands:<br/>useMove"]
        AI["BattleAISystem"] --> CMD
        CMD --> DASH["MoveMotionSystem:<br/>dash out / back"]
        DASH -->|"MoveHit buffer"| RES["resolveHits:<br/>DamageCalc → HP"]
    end
    BD --> fight
    RES -->|"CombatantDamaged"| HUD["health bars,<br/>damage numbers"]
    RES -->|"a side at 0 HP"| END["BattleEnded → won / lost / fled<br/>steps of the script"]
```

## What changed

| Step | Commit | What the code gained |
|---|---|---|
| B01 | ca3b0e4 | `InputManager::WindowSize`, `windowToWorld` (the mouse in the world) |
| B02 | dbdccd0 | Asset kinds `TypeInfo` and `Species`; `creature` names a species and adds stats and HP; `wild` marker |
| B03 | 15e05b9 | Asset kind `MoveMetadata` with its motion (`MotionRegistry`, `dash`); `MovesetComponent`; Tackle |
| B04 | 6cb49b2 | Several options per interactable; the pick menu (`"<name>: <label>"`, Cancel) |
| B05 | d5b221e | The `proximity` trigger (`radius` in tiles) |
| B06 | 5f05a16, 721a71a | `BattleDirector`, the combatant components, the battle events; the `battle` step runs a real battle (`won`/`lost`/`fled`) |
| B07 | b848098, 10399a6 | Health bars (`HealthBarSystem`, `HealthBarRenderer`, look in `game.json`, per-prefab anchor); the Debug F6 battle |
| B08 | dab9e73 | Damage (`DamageCalc`, the hit buffer, `resolveHits`), damage numbers |
| B09 | df52b2a | Tackle's dash (`MoveRunner`, `MoveMotionSystem`, `useMove`) |
| B10 | 0e25f10, 5f0c4b5 | The player attacks: keys 1–4 aimed at the mouse, through `CombatIntent`; the aim marker; the camera ignores the dash; Tackle reaches 1 tile |
| B11 | a1560ae | `BattleAISystem`: the opponent walks into reach and tackles on cooldown + jitter |
| B12 | c1bc43b | Shipped battles: `wild_battle` (the Bulbasaur of `route_1`: Battle or Talk), `wild_ambush` (the Charmander of `viridian_forest`, proximity); F6 removed; docs refreshed |
