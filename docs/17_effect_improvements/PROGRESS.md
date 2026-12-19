# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI07 to be tested and seen, then EI08, "Dropped items bounce"

**For the owner first (EI07):**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="ShippedContent,SessionContent,MoveEffect,Wave,GameSession"
build-debug\PokemonRPG.exe
```

On route_1, Surf (key 2) in all directions: two lines of blue foam whose white crests cross, the front on the front of the magenta box. To look at: a wave to the side is 1.3 tiles tall on the
screen but has one depth, so it covers some and is covered by others. If that looks wrong, it is drawn on the ground, below everyone (`showTravel` and `showWaveEnd`, the layer).

**Goal of EI08.** A dropped item jumps up and bounces twice, and can be picked up from its first landing on. Plan: [EI08](PLAN.md#ei08-dropped-items-bounce--s). Decision: D195. Size S.

**How it works today (read in the source, 2026-12-19):**

- `DropService::drop` spawns the prefab, puts it on a free spot, in the spatial index, and adds `DroppedComponent`. The item lies there at once.
- `SessionSchedule`'s item step walks the world items the player overlaps and calls `ItemPickup::pickup`; in a battle only those with a `DroppedComponent` (`onlyDropped`).
- `GameplayRenderer` raises a sprite by its `ElevationComponent::z`, or else by its `EffectPoseComponent::z`. `ShadowRenderer` draws a shadow for whoever has an `ElevationComponent`.
- `GameSession::tickUnderOverlay` runs the schedule's systems with `RunsIn::Overlay` under a dialogue, once no battle runs: lifetimes, popups, one-shots (state_cleanup SC03, D198). The bounce has to be aged there too.
- `cameraShake` is the model for a block of numbers in `game.json`: `ContentManifestLoader`, `ContentManifest`, `GameConfig`, `PokemonGame`.

**What to change, in this order:**

1. `DropBounceComponent { age }` and the pure `DropBounce::heightAt(t, config)`: up 0.4 tiles and down in 0.4 s, then two smaller ones, still after about 0.8 s. `game.json` `dropBounce`.
2. A system ages it, one line in the schedule with `RunsIn::World | RunsIn::Overlay`, and removes it when it lies still. `DropService` adds it.
3. The item step leaves an item until its first landing.
4. The renderer raises it, and its shadow lies below.

**Watch out:**

- It gets no `ElevationComponent`: that marks creatures (D195). So the shadow needs its own way in.
- Place, depth and collision stay as they are: only the drawing is raised.
- Tests that drop an item and pick it up at once have to wait for the landing (`DropServiceTests`, `SessionSchedule`, `GameSession`).

**Tests:** the curve ends at 0; no pickup before the landing, one after it; nothing left over once it lies still; it goes on under a dialogue.

**Documents to correct:** FORMAT (`game.json`), `game-ecs.md`, `game-session.md`, `game-state-ui.md`, the skill's recipe for drops if it names the pickup.

**After it:** the plan is finished.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| EI01 | The splash on the target | done | e6fd67e | 2026-12-19 | `ProjectileSystem`: `Contact::body`, `endOn`. Three new tests. Both builds without warnings |
| EI02 | One white flash when hurt | done | 071079d | 2026-12-19 | `HitFlash::whiteOf`, `battle.hitFlash`. A new suite, `HitFlash`. Both builds without warnings |
| EI03 | The camera shakes when the player is hit | done | 5ae6a16, dfe974f | 2026-12-19 | `CameraShake`, `CombatantDamaged::hpLost` and `hpMax`, `RenderSystem::cameraView()`, `game.json` `cameraShake`. A new suite, `CameraShake`. Both builds without warnings |
| EI04 | Popups with decorators | done | 1148599, 8a1e042 | 2026-12-19 | `DamagePopup::kDecorators`, `withBorder` (the owner's wish), `TextEdge`, `textLeft`, `HeadHeight.h`, `CombatantDamaged::head`; engine: `TextOutline`, `stretchX`. Both builds without warnings |
| EI05 | "No effect" as a fact of the battle ⚑ | done | d96ba9c | 2026-12-19 | `MoveHadNoEffect`, `NoEffectReason`, `MoveHit::noEffect`, `LocomotionRules::isFlying`. A new test fixture, `immunity`. Both builds without warnings |
| EI06 | Surf is a thin front ⚑ | done | b769cab | 2026-12-19 | `WaveShape::width` and `depth`, `HitShape::convexOverlaps`, `convexEdge` and `boxTowards`. The format of `wave` changed. Both builds without warnings |
| EI07 | Surf's new art | done, tests pending | 68b2f58 | 2026-12-19 | `scripts/make_surf_foam.py`, `water/surf-foam`; `tidal-wave` deleted. No C++ but a test. Both builds without warnings |
| EI08 | Dropped items bounce | todo | | | |

## Working rules

- Build Debug and Release. The owner runs the tests and the game: give them the command, don't run them.
- One commit per step, `[Effects EINN] <summary>`, then `[Docs] EINN done`, without attribution, on the branch `effect_improvements`. Never push.

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| EI02 | The blow that beats the player doesn't flash: they aren't hurt then, and have no picture. The same for an opponent that stays in the world after its defeat (a tame one, without a venue) | None: since EI03 that blow shakes the picture, and the owner is content with how it feels |
| Planning | A hit of a type that does nothing (×0) would still hurt its target and interrupt its move. No shipped type has one | Fixed in EI05 |

## Session log

| Date | Step | What happened |
|---|---|---|
| 2026-12-19 | EI07 | Done, with the owner's wish: the second line is the mirror image of the first, from end to end, so the white crests cross. Not as planned: the script turns the foam by a quarter, so it points right and the game needs no exception for waves. The pack's sheet is in `scripts/art/`, which isn't shipped. Seen in a picture made from the sheet, not in the game; the tests weren't run. The handover for EI08 written from the source |
| 2026-12-19 | EI06 | The owner ran the tests (all pass) and the game: Surf works well, the numbers stay. A wish for EI07: one of the two lines of foam is the mirror image of the other |
| 2026-12-19 | EI06 | Done as planned, with the proposed numbers. The wave's back starts at its user's middle, so it reaches 3 tiles as before. `convexOverlaps` and `convexEdge` took the place of the triangle's own functions. The placeholder of a wave without art is an upright box around the footprint, as no rectangle can be drawn turned. Opponents attack with Surf from 2.73 tiles instead of 2.85. The tests weren't run, nor was the game. The handover for EI07 written from the source and the pack |
| 2026-12-19 | EI05 | The owner ran the tests (all pass) and the game: it works |
| 2026-12-19 | EI05 | Done as planned, with the three proposals: a landing flyer counts as flying until it touches down, no hit effect, and a flyer above the burst is told too. The reason is an optional on `MoveHit`, not a second enum beside the event's. `AreaHits::collect` asks who is unaffected before it looks at heights. The tests weren't run, nor was the game. The handover for EI06 written from the source |
| 2026-12-19 | EI04 | The owner ran the tests (all pass) and the Debug game: the popups are clear now. The Release game was open while it was linked, so it stayed old; linked again. The handover for EI05 written from the source |
| 2026-12-19 | EI04 | The owner: the damage was behind the health bar until it faded. It started half a tile up, just below the bar, and was sorted by its own height, so behind it. Now it starts above the bar (`CombatantDamaged::head`), and popups have a layer over the bars. To be run and seen again |
| 2026-12-19 | EI04 | The owner saw the popups: the height is good, but they are too thin, and should be 1.25 to 1.5 times as wide. Every popup is now stretched to 1.4 times its width, the border with it; the "!" isn't. To be run and seen again |
| 2026-12-19 | EI04 | Done as planned, with the owner's wish of a 1 px border around damage popups, as a decorator of its own. The plan had no change to the engine; the border is one (`TextOutline`), as drawing the text eight times in dark would turn it dark while it fades. The border takes the shadow's place, so the shadow is for the other popups. Settled: 22, 16 and 13 px, 13 for the line; the line where a number alone is, the number 2 px above it; the dull blue is (150, 180, 220). The tests weren't run, nor was the game |
| 2026-12-19 | EI03 | The owner ran the tests again (all pass) and the game: the feel is perfect, so the numbers stay. The handover for EI04 written from the source |
| 2026-12-19 | EI03 | The owner ran the tests: all pass but one, "a shake runs out under a dialogue and a menu". The test was wrong, not the game: its manifest names no UI font. Fixed in dfe974f; to be run again |
| 2026-12-19 | EI03 | Done as planned, and two things the plan didn't have: the aim marker and the battle's area are drawn in the world, so they take the shaken view, from the new `RenderSystem::cameraView()`; and the shake runs out under the menus too, not only under a dialogue. A new hit starts it again with at least what was left. The tests weren't run, nor was the game |
| 2026-12-19 | EI02 | The owner ran the tests (all pass) and the game: the flash works |
| 2026-12-19 | EI02 | Done as planned. Read in the code: the `Ending` interrupts everyone, which ends a `Hurt`, so nobody stays white in it; and the blow that beats the player leaves neither a `Hurt` nor a picture, so it shows no flash (the plan's "the last hit flashes too" holds for opponents). The tests weren't run, nor was the game |
| 2026-12-19 | EI01 | The owner ran the tests (all pass) and the game: it looks better |
| 2026-12-19 | EI01 | Done as planned; only where the impact is drawn changes. Beyond the plan's tests: shots that only graze the target, and the height for a low body and one without a top. The tests weren't run, nor was the game |
| 2026-12-19 | Planning | The owner's answers (Q1–Q5 and the splash's place); D189–D195 written; the handover for EI01. No code changed, nothing built |
| 2026-12-19 | Planning | Plan written from the source and the pack; the pictures in `img/` are mock-ups made from the real sheets, not screenshots. No code changed, nothing built |
