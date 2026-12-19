# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI05 to be tested and seen, then EI06, "Surf is a thin front" ⚑

**For the owner first (EI05):**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="Burst,Cone,BattleDirector,FeedbackPopups,BattleState,LocomotionRules,AIMoves,GameSession,SessionSchedule,ShippedContent"
build-debug\PokemonRPG.exe
```

In viridian_forest: F8, then Whirlpool (key 2) on the flock: "No effect" over each bird in it, no health lost, no splash, and the birds go on. Jump over the Politoed's Whirlpool: no text.

**Goal of EI06.** Surf is a front 1.3 tiles wide and 0.25 deep that turns with its aim, and hits when it arrives. Plan: [EI06](PLAN.md#ei06-surf-is-a-thin-front--m-). Decision: D194 (the numbers are proposed). Size M.
⚑ The content format and the rules of a fight change. The art stays `tidal-wave` until EI07, so it won't lie on the box yet.

**How it works today (read in the source, 2026-12-19):**

- `WaveMotion::size` → `MoveRunner`'s `beginWave` → `WaveShape::size` (px) → `WaveSystem::footprintOf`, an upright square. `WaveSystem`'s `cast` puts its middle `size / 2` ahead of its user, and `advance` tests with `MoveMotionSystem::sweepEntry`, which only knows upright boxes.
- Who else reads the size: `AIMoves` (`AIMove::size`) and `BattleAISystem`'s `isInReach` (`squareTouches`, with 0.9 of the range), `MoveEffectSystem` (`waveSortOffset`, also from `WaveEndComponent::size`), `MoveHitBoxRenderer` (`submitBox`) and `WaveRenderer` (the blue square of a wave without art).
- `HitShape::triangleOverlaps` tests by separating axes, with the triangle's three sides written in as an array's size. `triangleEdge` gives the points for the debug line.
- A cone is the model for a turned shape: `ConeSystem::triangleOf` is asked by the system and by the debug box.

**What to change, in this order** (the build is green after each):

1. **`HitShape`**: the test and the edge take any convex shape (a span of corners); the triangle's are calls of them. Tests for a turned box.
2. **`WaveShape`** gets `width` and `depth`. `WaveSystem` gives the corners of the front, and of what it sweeps in a step (the same box, longer by the step), and `advance` tests that. Its middle starts `depth / 2` ahead.
3. **The readers**: `isInReach` asks for the box swept over the whole way, the debug box is drawn by its edge, and the sort offset and the placeholder come from the turned box's extent up and down.
4. **The format**: `width` and `depth` in place of `size` in `MoveMotions`, `surf.move.json`, `fixtures/move_effects/moves/splash.move.json` and the tests that write a wave (`MoveTests`, `SessionContentTests`, `AIMovesTests`).

**Watch out:**

- Reach stays 3 tiles: 2.75 of range and 0.25 of depth. It was 1.5 of range and 1.5 of size.
- The sweep must begin at the front's back edge of this step, so that nobody is skipped between two steps (4.5 tiles/s is 4.8 px a step, the front 16 px deep).
- `AIMovesTests` fires every move from every side where the AI says it reaches; `ShippedContentTests` compares Surf's times with its art.
- The blue placeholder is a `submitRect`, which can't be turned: draw it by its edge, or keep an upright box around it.

**Tests:** `HitShape`, `WaveSystem` (turned at a slant; the nearest first, not all at once; nobody skipped; a jump over it), `AIMoves`, `MoveHitBoxRenderer`, `MoveEffectSystem`, `Move`, `ShippedContent`.

**Documents to correct:** FORMAT (`wave`), `game-battle.md`, `game-ecs.md`, `game-content.md`, `game-state-ui.md`, `docs/15_move_effects/README.md`.

**After it:** EI07, Surf's new art.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| EI01 | The splash on the target | done | e6fd67e | 2026-12-19 | `ProjectileSystem`: `Contact::body`, `endOn`. Three new tests. Both builds without warnings |
| EI02 | One white flash when hurt | done | 071079d | 2026-12-19 | `HitFlash::whiteOf`, `battle.hitFlash`. A new suite, `HitFlash`. Both builds without warnings |
| EI03 | The camera shakes when the player is hit | done | 5ae6a16, dfe974f | 2026-12-19 | `CameraShake`, `CombatantDamaged::hpLost` and `hpMax`, `RenderSystem::cameraView()`, `game.json` `cameraShake`. A new suite, `CameraShake`. Both builds without warnings |
| EI04 | Popups with decorators | done | 1148599, 8a1e042 | 2026-12-19 | `DamagePopup::kDecorators`, `withBorder` (the owner's wish), `TextEdge`, `textLeft`, `HeadHeight.h`, `CombatantDamaged::head`; engine: `TextOutline`, `stretchX`. Both builds without warnings |
| EI05 | "No effect" as a fact of the battle ⚑ | done, tests pending | d96ba9c | 2026-12-19 | `MoveHadNoEffect`, `NoEffectReason`, `MoveHit::noEffect`, `LocomotionRules::isFlying`. A new test fixture, `immunity`. Both builds without warnings |
| EI06 | Surf is a thin front ⚑ | todo | | | Behaviour change |
| EI07 | Surf's new art | todo | | | Needs EI06 |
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
