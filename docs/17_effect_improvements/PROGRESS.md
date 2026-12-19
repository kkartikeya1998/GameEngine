# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI06 to be tested and seen, then EI07, "Surf's new art"

**For the owner first (EI06):**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="HitShape,Wave,Cone,AIMoves,BattleAISystem,MoveEffect,MoveHitBoxRenderer,Moves,SessionContent,BattleDirector,GameSession,ShippedContent"
build-debug\PokemonRPG.exe
```

On route_1, Surf (key 2) in all directions, at a slant too: the dotted magenta box is a thin bar across the way of the wave, turns with the aim and goes 3 tiles. Two opponents in a row are hit one after the other.
The art is still the old wave, so it doesn't lie on the box: that is EI07. What to feel for: whether Surf hits too rarely now (width 1.3, depth 0.25, 4.5 tiles/s; all in `surf.move.json`).

**Goal of EI07.** Surf is drawn as two lines of foam, recoloured, across its way. Plan: [EI07](PLAN.md#ei07-surfs-new-art--s-needs-ei06). Decision: D194 (the last row of the picture; don't ask again). Size S.

**How it is today (read in the source and the pack, 2026-12-19):**

- The foam is in the owner's download of the pack, not in the repo: `Downloads/pvfx-foundry-thirteen-spritesheets/legacy/0.10.0/effects/shoreline-foam/grid/`. 16 frames of 50 ms, a loop, canvas 96 x 96, pivot (48, 72).
  What is seen is 85 px wide (x 6 to 91) and lies at y 60 to 78: 12 px behind the pivot and 6 before it.
- Its manifest has the schema `pvfx.export-manifest/0.2-dev`; `import_fx.py` takes only `pvfx.fx.export-manifest/1`. The rest of what it reads is there (`source_size`, `pivot`, `loop_mode`, `frames` with `duration`, `sheet`, `visible_bounds`).
- `MoveEffectSystem` poses a wave's `travel` (`showTravel`) and its `end` (`showWaveEnd`) with `poseTowards(dir, z)`: art that points right, mirrored on the left. `showTravel` is the projectile's too.
- `scripts/make_shadow.py` is the model for a script that makes a picture (Pillow, `--check`).

**What to change, in this order:**

1. `scripts/make_surf_foam.py` writes the sheet and a manifest of the schema the importer takes to `assets/textures/fx/pvfx/water/surf-foam/`: two lines, five colours swapped for Water Gun's blues. The pack's sheet has to be copied into the repo, so that the script can be run again.
2. `clips.json`: `travel` is frames 0 to 11 (0.6 s; the wave takes 0.61 s), `end` is 12 to 15, both `once`. Then `import_fx.py`.
3. A wave's pose: turned by 90° more than other art (D194), for `travel` and `end`. The foam's front must point where the wave goes; a wave to the left needn't be mirrored.
4. `surf.move.json` names `fx/water/surf-foam`; `tidal-wave` is deleted (its folder and its set).

**Watch out:**

- `EffectPoseComponent::rotation` says -90 to 90; art across its way needs the full turn. Check `GameplayRenderer` and the culling.
- `ShippedContentTests` on Surf's art: the rise is shorter than the way, and the `end` goes on from the last frame's offset.
- `MoveEffectSystemTests` has the poses of a wave to the left as mirrored.
- To be looked at: a wave to the side is 1.3 tiles tall on the screen but has one depth. If that looks wrong, it is drawn on the ground, below everyone.

**Documents to correct:** `docs/15_move_effects/README.md` (§2, the table of moves, the licence of 0.10), FORMAT (`travel` of a wave), `game-ecs.md`, `game-battle.md`.

**After it:** EI08, Dropped items bounce.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| EI01 | The splash on the target | done | e6fd67e | 2026-12-19 | `ProjectileSystem`: `Contact::body`, `endOn`. Three new tests. Both builds without warnings |
| EI02 | One white flash when hurt | done | 071079d | 2026-12-19 | `HitFlash::whiteOf`, `battle.hitFlash`. A new suite, `HitFlash`. Both builds without warnings |
| EI03 | The camera shakes when the player is hit | done | 5ae6a16, dfe974f | 2026-12-19 | `CameraShake`, `CombatantDamaged::hpLost` and `hpMax`, `RenderSystem::cameraView()`, `game.json` `cameraShake`. A new suite, `CameraShake`. Both builds without warnings |
| EI04 | Popups with decorators | done | 1148599, 8a1e042 | 2026-12-19 | `DamagePopup::kDecorators`, `withBorder` (the owner's wish), `TextEdge`, `textLeft`, `HeadHeight.h`, `CombatantDamaged::head`; engine: `TextOutline`, `stretchX`. Both builds without warnings |
| EI05 | "No effect" as a fact of the battle ⚑ | done | d96ba9c | 2026-12-19 | `MoveHadNoEffect`, `NoEffectReason`, `MoveHit::noEffect`, `LocomotionRules::isFlying`. A new test fixture, `immunity`. Both builds without warnings |
| EI06 | Surf is a thin front ⚑ | done, tests pending | b769cab | 2026-12-19 | `WaveShape::width` and `depth`, `HitShape::convexOverlaps`, `convexEdge` and `boxTowards`. The format of `wave` changed. Both builds without warnings |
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
