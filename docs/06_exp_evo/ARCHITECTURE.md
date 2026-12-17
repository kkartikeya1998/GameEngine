# Experience and evolution: target architecture

> **Paths before R03 and R04.** This is a record: paths and names here are from before restructure R03, which moved the RPG
> to `games/pokemon_rpg/` (`include/game/` → `games/pokemon_rpg/include/pokemon_rpg/`, `src/game/` → `games/pokemon_rpg/src/`,
> `tests/game/` → `games/pokemon_rpg/tests/`, `assets/`, `maps/`, `scripts/` → `games/pokemon_rpg/`; targets `game`,
> `PokemonProject`, `game_tests` → `pokemon_rpg`, `PokemonRPG`, `pokemon_rpg_tests`). R04 moved Flappy the same
> way (`include/flappy/`, `src/flappy/`, `src/flappy_main.cpp`, `tests/flappy/`, `flappy_assets/` →
> `games/flappy/{include/flappy,src,app/main.cpp,tests,assets}`). See [the restructure](../07_restructure/PROGRESS.md).

Plan: [PLAN.md](PLAN.md). Decisions: D64–D70 in [DECISIONS.md](../02_refactor/DECISIONS.md). Builds on the battle system
([battle ARCHITECTURE.md](../05_battle/ARCHITECTURE.md)); §11 there named this extension point: "subscribers to
`BattleEnded`".

## 1. What the feature does

- The nine Gen 1 starters are content. Each is its PMD sprite folder plus a species file (D63); nothing else is hand
  written. The player is Squirtle (D70 Q1) at level 5.
- Winning a battle against a **wild** Pokemon gives the player's Pokemon experience (lost, fled and aborted battles
  give none). Enough experience raises its level, one or more levels at a time; each level recomputes its stats and
  raises its current HP by as much as its max HP rose.
- A species may name what it evolves into and at which level. When the player's Pokemon is at or past that level after
  a win, it evolves once the battle's script has ended: a line ("What? Squirtle is evolving!"), the animation, a line
  ("Congratulations! Your Squirtle evolved into Wartortle!"). The evolved Pokemon has the new species, its stats at the
  same level, and the new species' look: sprite set, collider, draw depth and health bar anchor. Esc or C during the
  animation cancels it ("Huh? Squirtle stopped evolving!"); the next win tries again (D70 Q3).
- A small HUD shows the player's Pokemon: name, level, an experience bar.
- Level, experience and species survive a map change, as health and inventory do (D23).

**Not in scope** (§11): new moves at a level, trainer battles, experience for anything but the
player, saving.

## 2. Where the pieces go (layers)

| Layer | New or changed |
|---|---|
| engine/render | `SpriteDraw::flash`, `ResolvedSprite::flash` (0–1, towards white); `SFMLRenderer` draws a flashed sprite with a fragment shader (D67) |
| content | `Species`: `baseExp`, `growth`, optional `evolution {into, level}` ⚑ |
| ecs | `ExperienceComponent`, `SpriteFlashComponent`; `PlayerCarryOver` carries creature, experience, stats |
| ecs/battle | `Experience` (pure curves and yield, beside `CreatureStats`) |
| domain/progression | `ProgressionService`, `EvolutionService`, `EvolutionTimeline` (pure), port `IEvolutionPresenter` |
| domain/health | `HealthService`: the one writer of `HealthComponent` (D66) |
| session | `SessionContent::forms` (species id → `ComponentDefs` of `prefabs/forms/<id>`); `GameSession` owns the services and binds `FormApplyFn`; stage `EvolutionCheck` |
| state | `EvolutionState`, `StateStackPresenter::showEvolution`, `PlayerHudRenderer`, the exp and level popups, Debug F7 |
| scripts | `import_pokemon.py` also writes `prefabs/forms/<id>.prefab.json` ⚑ |

No new layer edge: domain reaches the session's component registry only through `FormApplyFn` (as `ItemGrantFn`,
`MapChangeFn`), and the UI only through `IEvolutionPresenter` (as `IInteractionPresenter`).

## 3. Content

### 3.1 Species ⚑ (E03)

```json
{
  "name": "Squirtle",
  "types": ["water"],
  "base": { "hp": 44, "attack": 48, "defense": 65, "spAttack": 50, "spDefense": 64, "speed": 43 },
  "moves": ["tackle"],
  "baseExp": 63,
  "growth": "mediumSlow",
  "evolution": { "into": "wartortle", "level": 7 }
}
```

- `baseExp` (required, 1–1000): the experience yield base.
- `growth` (required): `fast` | `mediumFast` | `mediumSlow` | `slow`.
- `evolution` (optional): `into` names another species (not itself, no cycle through the chain), `level` 2–100.
  The shipped chains evolve at levels 7 and 10 (D70 Q2; the real 16 and 32/36 once the maps have more wild Pokemon).
- `SessionContent::load` also checks that every species with an `evolution`, and its `into`, has a form
  (`prefabs/forms/<id>`): the evolution swaps forms, so a missing one would only show at runtime.

The shipped data (base stats and yields of the modern games; all nine and Politoed are `mediumSlow`):

| Species | Types | HP/Atk/Def/SpA/SpD/Spe | baseExp | Evolves (level) |
|---|---|---|---|---|
| bulbasaur | grass, poison | 45/49/49/65/65/45 | 64 | ivysaur (7) |
| ivysaur | grass, poison | 60/62/63/80/80/60 | 142 | venusaur (10) |
| venusaur | grass, poison | 80/82/83/100/100/80 | 236 | |
| charmander | fire | 39/52/43/60/50/65 | 62 | charmeleon (7) |
| charmeleon | fire | 58/64/58/80/65/80 | 142 | charizard (10) |
| charizard | fire, flying | 78/84/78/109/85/100 | 240 | |
| squirtle | water | 44/48/65/50/64/43 | 63 | wartortle (7) |
| wartortle | water | 59/63/80/65/80/58 | 142 | blastoise (10) |
| blastoise | water | 79/83/100/85/105/78 | 239 | |
| politoed | water | 90/75/75/90/100/70 | 225 | |

Charizard needs `types/flying` (strong against grass); `grass` lists `flying` as weak.

### 3.2 Forms ⚑ (E01)

A **form** is how one species looks in the world: the components that come from its art.
`import_pokemon.py` writes `prefabs/forms/<id>.prefab.json` for every sprite folder, next to `prefabs/pokemon/<id>`:

```json
{
  "components": {
    "sprite": { "sortOffset": -15 },
    "animation": { "set": "bulbasaur", "initial": "idle" },
    "collider": { "offset": [0, -13], "size": [14, 6] },
    "healthBar": { "offset": 38 }
  }
}
```

`pokemon/<id>` stays as it is (it extends `creatures/wild_base` and repeats the four components; both files are generated
from one computation, so `--check` keeps them equal). The player's prefab **extends `forms/<starter>`** and adds its own
components, so its look comes from the art as every wild one's does (D64).

## 4. Runtime data (ECS components)

| Component | Data | Added by | Written by |
|---|---|---|---|
| `CreatureComponent` (exists) | species, level | `creature` spawn | `ProgressionService` (level), `EvolutionService` (species) |
| `StatsComponent` (exists) | stats, types | `creature` spawn | `ProgressionService`, `EvolutionService` (recomputed) |
| `ExperienceComponent` | `int exp` (total, as in the games) | `creature` spawn: `Experience::at(growth, level)` | `ProgressionService` |
| `SpriteFlashComponent` | `float white` (0–1) | `EvolutionService` while the animation runs | `EvolutionService`; removed at the end |
| `HealthComponent` (exists) | current, max | `creature`/`health` spawn | `HealthService` only (D66) |

`PlayerCarryOver` gains `CreatureComponent`, `ExperienceComponent` and `StatsComponent`. After the respawn,
`GameSession::enterScene` applies the carried species' form when it differs from the prefab's (an evolved player
respawns as its evolved self).

## 5. Domain (domain/progression)

### 5.1 `Experience` (pure, ecs/battle)

```cpp
namespace Experience {
    int at(Growth growth, int level);       // total exp at the start of `level`; 0 at level 1
    int levelFor(Growth growth, int exp);   // highest level whose at() ≤ exp, capped at 100
    int yield(int baseExp, int level);      // baseExp · level / 7 (the classic wild formula)
}
```

Curves (n = level): fast `4n³/5`, mediumFast `n³`, mediumSlow `6n³/5 − 15n² + 100n − 140`, slow `5n³/4`.
A win gives `yield(opponent.baseExp, opponent.level) · GameConfig::experience.scale` (default 1, D68), at least 1.

### 5.2 `ProgressionService`

Owned by `GameSession` (after `battles_`). Subscribes to `BattleEnded`, which carries the opponent's species, level and
wildness (read by the director before a defeated wild opponent is destroyed): on `Won` against a wild opponent it
awards the yield to the player.

- `grant(entity, amount)` (also the Debug F7 command): adds the exp; while it reaches the next level (and level < 100),
  raises the level, recomputes `StatsComponent` from `CreatureStats::at`, and sets the new max HP through
  `HealthService::setMax` (current HP rises by the same amount). Publishes `ExperienceGained`, then one `LeveledUp` per
  level. Then marks an evolution **pending** if the species has `evolution` and the level is at or past it.
- `update()` (stage `EvolutionCheck`): when an evolution is pending, no battle runs and no interaction script runs,
  clears it and asks `IEvolutionPresenter::showEvolution`. One evolution per pending mark; a Pokemon past two stages'
  levels evolves again after its next win (D69).

### 5.3 `EvolutionService`

```cpp
class EvolutionService {
public:
    // The view an evolution screen needs: who, from and into (names for the lines).
    std::optional<EvolutionView> prepare(EntityID entity) const;
    void setWhite(EntityID entity, float white);          // SpriteFlashComponent
    void showForm(EntityID entity, bool evolved);         // applies the old or new form (FormApplyFn)
    void commit(EntityID entity);                         // species, stats, HP, form; publishes Evolved; removes the flash
    void cancel(EntityID entity);                         // old form, flash removed; marks pending again for the next win
};
```

`FormApplyFn(EntityID, speciesId)` is bound by `GameSession`: it spawns the defs of `SessionContent::forms[speciesId]`
onto the existing entity (`ComponentRegistry::spawn`; `SpawnContext::add` replaces), so sprite, animation, collider and
health bar anchor change and everything else (position, inventory, control) stays. `commit` keeps the level, the exp and
the HP *damage* (current HP rises by the max HP's increase).

### 5.4 `EvolutionTimeline` (pure)

`EvolutionTimeline::at(const EvolutionConfig &, float t) → {float white, bool evolved, bool done}`:

```
white   0 ──fade in──▶ 1 ═══════════════ swaps ═══════════════▶ 1 ──hold── 1 ──fade out──▶ 0
form    old            old │new│old│new│old│new                 new        new
time    0      0.6 s       intervals 0.45 s × 0.8ⁱ (5 swaps)      0.5 s       0.6 s
```

`GameConfig::evolution` (from `game.json`): `fadeIn`, `swaps` (5: the owner asked for 4–5), `firstInterval`,
`speedUp`, `hold`, `fadeOut`. The swaps end on the new form whatever the count.

### 5.5 `HealthService` (domain/health, D66)

`damage(entity, amount)`, `heal(entity, amount)`, `restore(entity)`, `setMax(entity, max)` (keeps the damage). The
battle director (damage, the loss restore), the item heal and progression all go through it.

## 6. Events (facts)

| Event | Producer | Consumers |
|---|---|---|
| `ExperienceGained{entity, amount}` | `ProgressionService::grant` | `GameplayState`: "+N Exp" popup |
| `LeveledUp{entity, level}` | `ProgressionService::grant` | `GameplayState`: "Lv. N!" popup |
| `Evolved{entity, from, into}` | `EvolutionService::commit` | logging; later sound or a dex |

## 7. Frame schedule

`EvolutionCheck` runs in PostUpdate after the interaction stages, so a script that a win continues (the `won` dialogue)
is seen as running and the evolution waits for it. The evolution screen is an overlay that blocks the state below, so
no session stage runs while it plays (the world is frozen and drawn).

## 8. Diagrams

### 8.1 A win that evolves

```mermaid
sequenceDiagram
    participant BD as BattleDirector
    participant PS as ProgressionService
    participant HS as HealthService
    participant ID as InteractionDirector
    participant SP as StateStackPresenter
    participant ES as EvolutionState
    participant EV as EvolutionService
    BD->>PS: BattleEnded Won (opponent's species, level, wild)
    PS->>PS: grant(yield): level 15 → 16
    PS->>HS: setMax(player, new max)
    PS-->>PS: ExperienceGained, LeveledUp, pending
    BD->>ID: onDone(Won) → won dialogue
    Note over PS: EvolutionCheck waits while the script runs
    PS->>SP: showEvolution(view)
    SP->>SP: dialogue "What? Squirtle is evolving!"
    SP->>ES: push
    loop each frame
        ES->>EV: setWhite(t), showForm(evolved)
    end
    alt Esc / C pressed
        ES->>EV: cancel (old form)
    else timeline done
        ES->>EV: commit
    end
    EV-->>EV: Evolved
    ES->>SP: done → dialogue "Congratulations! ..."
```

### 8.2 Ownership

```mermaid
flowchart TB
    PG["PokemonGame"] --> SC["SessionContent<br/>(prefabs, scenes, player, forms)"]
    PG --> GS["GameSession"]
    GS --> W["World (Registry)"]
    GS --> BD["BattleDirector"]
    GS --> HS["HealthService"]
    GS --> PS["ProgressionService"]
    GS --> EV["EvolutionService"]
    PS -.->|"port"| IEP["IEvolutionPresenter"]
    SSP["StateStackPresenter"] -->|implements| IEP
    SSP -->|pushes| ES["EvolutionState<br/>(holds EvolutionService&)"]
```

`EvolutionState` holds an `EvolutionService&`: the service is the session's, and the overlay is popped before a map
change can replace the session (no map change happens while it blocks the stack). A map change mid-animation can't
happen; if the session is destroyed anyway, `commit` is skipped (liveness token, as `BattleDirector::onDone`).

## 9. Presentation (state/)

- **Flash** (engine): `SFMLRenderer` loads one fragment shader from a string at start
  (`mix(texel.rgb, vec3(1), flash)`, alpha kept). Without shader support it logs one WARN and draws flashed sprites
  unflashed (the forms still swap). `GameplayState` copies `SpriteFlashComponent::white` into `ResolvedSprite::flash`.
- **EvolutionState**: blocks the state below and lets it render; advances `t`, calls `setWhite`/`showForm` from the
  timeline, `commit` once when done, then pops itself and calls its `onDone(evolved)`. Cancel (D70 Q3):
  `CancelEvolutionCommand` on Esc and C (Press); before the commit it switches to a cancel ramp (old form, white from
  its current value to 0 over `fadeOut`), then `cancel` instead of `commit`, and the closing line is
  "Huh? <Name> stopped evolving!". The overlay consumes Esc, so the pause menu doesn't open.
- **PlayerHudRenderer**: bottom left, screen space: "Squirtle  Lv. 6" and a thin exp bar (fraction of the way from
  `at(level)` to `at(level + 1)`); look in `game.json` `playerHud`.
- **Popups**: "+36 Exp" and "Lv. 6!" over the player, through `FloatingText` as damage numbers are.
- **Debug F7** (Debug builds only, kept): grants the player exactly the exp to its next level, to test levels and
  evolution without grinding.

## 10. Rules this design keeps

- One writer per piece of state: `ProgressionService` (level, exp), `EvolutionService` (species, form, flash),
  `HealthService` (HP).
- Events are facts: `ExperienceGained`/`LeveledUp`/`Evolved` are published after the change; popups don't change state.
- Systems stay pure; the timeline and the curves are pure functions with tests.
- Content stays generated: forms come from `import_pokemon.py`; species are hand data.
- The engine learns only a generic flash amount, nothing about Pokemon.

## 11. Extension points (after this plan)

| Future feature | How it plugs in |
|---|---|
| Moves learned at a level | `Species.learnset: [{level, move}]`; `ProgressionService` on `LeveledUp` fills an empty slot (or asks) |
| Experience for a party | `ProgressionService` awards each participant; the HUD shows the lead |
| Stone or trade evolutions | `evolution.method` (`level` default, `item`); an item effect calls `ProgressionService` to mark pending |
| Saving | `PlayerCarryOver` is already the state to write |
