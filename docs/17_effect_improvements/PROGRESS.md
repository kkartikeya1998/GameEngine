# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI02, the white flash

**First:** the owner's run of EI01 (below). If something failed, that comes before EI02.

**Goal.** Whoever is hit is white for a moment, fading to their own colours, once per hit. Plan: [EI02](PLAN.md#ei02-one-white-flash-when-hurt--s). Decision: D190. Size S.

**Read in the source (2026-12-19):**

- `Hurt` (`ActionComponent.h`) keeps only `left`. How long somebody has been hurt is `battle.hurtTime - left`; a second hit sets `left` anew, so it flashes again by itself.
- A beaten one is a picture (`FaintEffect`) without an `ActionComponent`: how long it has been there is `FaintEffect::seconds(config)` minus its `LifetimeComponent::remainingSeconds`.
- `GameplayRenderer.cpp` line 123 copies `SpriteFlashComponent` into `sprite.flash`. Take the larger of the two there; the renderer has the `GameConfig` already.
- `battle.hitFlash` goes the way of `faintBlink`: `GameConfig.h`, `ContentManifest.h`, `ContentManifestLoader.cpp`, `PokemonGame.cpp`, `game.json`, FORMAT, `ContentManifestLoaderTests`. But it may be 0 (no flash), and
  `faintBlink` may not.

**After it:** EI03, the camera shake.

## To be run by the owner: EI01

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="Projectile,MoveEffect,GameSession,ShippedContent"
build-debug\PokemonRPG.exe
```

In the game, route_1: Water Gun (key 3) at the wild Bulbasaur from all four sides and at a slant, and at a wall. F8, then Ember (key 1). The splash is on the Bulbasaur, also when the hit beats it, and at the
wall for the wall.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| EI01 | The splash on the target | done, tests pending | e6fd67e | 2026-12-19 | `ProjectileSystem`: `Contact::body`, `endOn`. Three new tests. Both builds without warnings |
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
| 2026-12-19 | EI01 | Done as planned; only where the impact is drawn changes. Beyond the plan's tests: shots that only graze the target, and the height for a low body and one without a top. The tests weren't run, nor was the game |
| 2026-12-19 | Planning | The owner's answers (Q1–Q5 and the splash's place); D189–D195 written; the handover for EI01. No code changed, nothing built |
| 2026-12-19 | Planning | Plan written from the source and the pack; the pictures in `img/` are mock-ups made from the real sheets, not screenshots. No code changed, nothing built |
