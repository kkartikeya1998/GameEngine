# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI08 to be tested and seen; then the plan is finished

**For the owner (EI08):**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="DropBounce,DropService,GameSession,SessionSchedule,GameplayRenderer,ContentManifestLoader,ShippedContent"
build-debug\PokemonRPG.exe
```

Beat wild Pokemon until a potion drops (25 %), or a team's members, which drop coins in half of the cases. The item jumps up, bounces twice and lies still; standing on it, it is picked up at its
first landing. Win into a dialogue: it goes on bouncing under it. To look at: its shadow is gone once it lies still; if that can be seen as a jump, dropped items could keep one.
The numbers are in `game.json` `dropBounce`.

**Open from EI07:** whether its tests were run isn't written down. Seen it was: the owner corrected the foam afterwards (0e11fa0, two flips).

**After it:** [state cleanup](../18_state_cleanup/PROGRESS.md), SC04.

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
| EI08 | Dropped items bounce | done, tests pending | (this commit) | 2026-12-20 | `DropBounce`, `game.json` `dropBounce`. A new suite, `DropBounce`. On the branch `state_cleanup`, as it needs SC03. Both builds without warnings |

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
| 2026-12-20 | EI08 | Done as planned, after SC03 and on its branch, `state_cleanup`. The component keeps its height beside its age, so the renderers need no numbers. The bounces follow from one number, the share of the speed that a landing keeps. The shadow is as wide as the picture: the collider of an item is twice as wide. The tests weren't run, nor was the game |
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
