# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI01, the splash on the target

**Goal.** A projectile's impact is drawn on the middle of whom it hit, not at the edge of their box. Plan: [EI01](PLAN.md#ei01-the-splash-on-the-target--s). Decision: D189. Size S, no public API change.

**Why there is a gap.** `ProjectileSystem`'s `advance` leaves the projectile where its cube touches the target's box, and `end` puts the `ProjectileEndComponent` mark there. `showImpact`
(`MoveEffectSystem.cpp`) draws the impact at the mark.

**What to change,** all in `games/pokemon_rpg/src/ecs/battle/ProjectileSystem.cpp`:

1. `Contact` also keeps the target's `Volume`. `firstTarget` has it already, as `target`.
2. In `advance`, when `hit`: put `pos` on the middle of that footprint, and clamp `projectile.z` to its span. The top may be `kUnbounded` (infinity); `std::clamp` can take it.
3. Nothing else. `end` copies both into the mark, so there is no new field, and neither `MoveEffectSystem` nor a `clips.json` changes.

Take the values from the `Volume` of the hit, not later from the registry: `BattleResolve` may destroy a beaten target before `MoveEffect` runs.

**Comments that become wrong:** `ProjectileSystem.h` (from line 23: where the mark is), `ProjectileComponent.h` (`z`: "it keeps it"; `ProjectileEndComponent`: "where a projectile was over").

**Tests,** in `tests/ProjectileSystemTests.cpp` (suite `Projectile`; a fighter at x 300 has its middle at (300, 196)):

| Test | Change |
|---|---|
| "it hits the first opponent on its way only, where it touches it, ..." | The end is at x 300, not `292 - 8`; its name too |
| "however fast, it passes through no thin target ..." | x 300, not `299 - 8`. The prop's half stays at 299 |
| "one that has jumped over it ..., a hoverer is hit" | For the hoverer (z 18) add: the mark's z is 18, not 16 |
| new | From the left, the right, above, below and at a slant it ends on the target's middle. The fixture's `fighter` has a fixed y of 204, so it needs a y |
| new | The target is destroyed right after the hit: the mark is still at its middle |
| unchanged | Wall, range, limits, `endAbandoned`, and all of suite `MoveEffect`. If one of these fails, too much was changed |

**Documents to correct:** [move effects](../15_move_effects/README.md) §6 (the row `impact`) and §10 ("The impact"), `game-battle.md` (from line 403), `game-ecs.md` (the row of `ProjectileSystem::update`).

**For the owner to run:**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="Projectile,MoveEffect,GameSession,ShippedContent"
build-debug\PokemonRPG.exe
```

In the game, route_1: Water Gun (key 3) at the wild Bulbasaur from all four sides and at a slant, and at a wall. F8, then Ember (key 1). The splash is on the Bulbasaur, also when the hit beats it, and at the
wall for the wall.

**After it:** EI02, the white flash.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| EI01 | The splash on the target | todo | | | |
| EI02 | One white flash when hurt | todo | | | |
| EI03 | The camera shakes when the player is hit | todo | | | |
| EI04 | Popups with decorators | todo | | | |
| EI05 | "No effect" as a fact of the battle ⚑ | todo | | | Needs EI04. Behaviour change |
| EI06 | Surf is a thin front ⚑ | todo | | | Behaviour change |
| EI07 | Surf's new art | todo | | | Needs EI06 |
| EI08 | Dropped items bounce | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, `[Effects EINN] <summary>`, then `[Docs] EINN done`, without attribution, on the branch `effect_improvements`. Never push.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | A hit of a type that does nothing (×0) would still hurt its target and interrupt its move. No shipped type has one | EI05 |

## Session log

| Date | Step | What happened |
|---|---|---|
| 2026-12-19 | Planning | The owner's answers (Q1–Q5 and the splash's place); D189–D195 written; the handover for EI01. No code changed, nothing built |
| 2026-12-19 | Planning | Plan written from the source and the pack; the pictures in `img/` are mock-ups made from the real sheets, not screenshots. No code changed, nothing built |
