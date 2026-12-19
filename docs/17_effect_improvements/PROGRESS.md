# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI03, the camera shakes when the player is hit

**First:** the owner's run of EI02 (below). If something failed, that comes before EI03.

**Goal.** A blow to the player shakes the picture, by the share of health it took; the aim stays still. Plan: [EI03](PLAN.md#ei03-the-camera-shakes-when-the-player-is-hit--s). Decision: D191. Size S.

**Read in the source (2026-12-19):**

- `BattleDirector::apply` publishes `CombatantDamaged` and throws away what `HealthService::damage` returns: that is the HP really lost, so `hpLost`.
- A blow that beats the player publishes the event too, though it flashes nobody (EI02). So the shake is all that shows it.
- `GameplayRenderer::render` is where the view is set on the `RenderSystem`, and it culls the tiles by it: the shaken view has to be used for both.
- **The battle's HUD is drawn in the world, not on the screen:** `BattleHudRenderer` draws the health bars, the aim marker and the area through the `RenderSystem`'s camera. The bars and the area's line
  should shake with the world. But the marker is placed by `session.cameraView()`, the still view, so it would leave the mouse, and the area's outside is cut to that view, so its rim could show. Both need the
  shaken view, for drawing only; the aim in `BattleState.cpp` keeps the still one.
- `GameplayState::updateBlocked` is where it runs on under a dialogue, beside `playOutEffects`; that is skipped while a menu is open.

**After it:** EI04, the popups.

## To be run by the owner: EI02

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="HitFlash,FaintEffect,GameplayRenderer,ContentManifestLoader,ShippedContent"
build-debug\PokemonRPG.exe
```

In the game, route_1: hit the wild Bulbasaur a few times and let it hit you. Each hit is one short white flash, also the last one on the Bulbasaur, before it blinks. A quick second hit flashes again. An
evolution (F7) still turns white as before. `battle.hitFlash` in `game.json` makes it longer or, with 0, turns it off.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| EI01 | The splash on the target | done | e6fd67e | 2026-12-19 | `ProjectileSystem`: `Contact::body`, `endOn`. Three new tests. Both builds without warnings |
| EI02 | One white flash when hurt | done, tests pending | 071079d | 2026-12-19 | `HitFlash::whiteOf`, `battle.hitFlash`. A new suite, `HitFlash`. Both builds without warnings |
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
| EI02 | The blow that beats the player doesn't flash: they aren't hurt then, and have no picture. The same for an opponent that stays in the world after its defeat (a tame one, without a venue) | None; ask the owner whether the shake (EI03) is enough |
| Planning | A hit of a type that does nothing (×0) would still hurt its target and interrupt its move. No shipped type has one | EI05 |

## Session log

| Date | Step | What happened |
|---|---|---|
| 2026-12-19 | EI02 | Done as planned. Read in the code: the `Ending` interrupts everyone, which ends a `Hurt`, so nobody stays white in it; and the blow that beats the player leaves neither a `Hurt` nor a picture, so it shows no flash (the plan's "the last hit flashes too" holds for opponents). The tests weren't run, nor was the game |
| 2026-12-19 | EI01 | The owner ran the tests (all pass) and the game: it looks better |
| 2026-12-19 | EI01 | Done as planned; only where the impact is drawn changes. Beyond the plan's tests: shots that only graze the target, and the height for a low body and one without a top. The tests weren't run, nor was the game |
| 2026-12-19 | Planning | The owner's answers (Q1–Q5 and the splash's place); D189–D195 written; the handover for EI01. No code changed, nothing built |
| 2026-12-19 | Planning | Plan written from the source and the pack; the pictures in `img/` are mock-ups made from the real sheets, not screenshots. No code changed, nothing built |
