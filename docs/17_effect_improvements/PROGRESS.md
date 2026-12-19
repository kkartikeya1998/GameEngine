# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI05, "No effect" as a fact of the battle ⚑

EI01 to EI04 are tested and seen; nothing is open before this.

**Goal.** A move that does nothing says so, and hurts nobody: a flyer over a Whirlpool, and a type that is immune (×0). Plan: [EI05](PLAN.md#ei05-no-effect-as-a-fact-of-the-battle--m-).
Decision: D193 (only who flies, not who dodged; don't ask again). Size M. ⚑ A new event, and `MoveHit` changes. No change to the content format or the engine.

**How it works today (read in the source, 2026-12-19):**

- **The flyer.** `BurstSystem`'s `advance` drops whoever is above `kGroundTolerance` (1 px) in the `covers` it hands to `AreaHits::collect`. `covers` gets only a `Volume`, so it can't tell who flies from who jumped.
  `ConeSystem` uses `collect` as well.
- `collect` asks in this order: an opponent not yet in `area.hit`, the overlap in height, `covers`, a clear way. Then it puts the target in `area.hit` and adds a `MoveHit`.
- Who flies: `LocomotionComponent::mode` holds a `Flying`; with `landing` it is still on its way down.
- In a battle a flyer hovers at 0.1 tiles, give or take 0.04 (4 to 9 px). Whirlpool is 0.3 tiles high (19 px), so they overlap. But out of a battle it hovers at 0.75 tiles (48 px) and eases down when the battle starts.
- **The type.** `BattleDirector::apply` makes a ×0 hit a `CombatantDamaged` with 0 and then calls `hurt(target)`, which interrupts its move. No shipped type uses `immune`.
- `CombatantDamaged` has two subscribers: `FeedbackPopups` (number and the move's hit effect) and `GameplayState` (the shake).
- `DamagePopup::withImmunity` makes "No effect"; the popup goes above the health bar by the event's `position` and `head` (`drawnHeadHeight`), as the target may be gone by then.

**What to change, in this order** (the build is green after each):

1. **`MoveHit`** says whether it hit or had no effect, and why: an enum with a default, so the other systems that make one needn't change.
2. **`BurstSystem`** reports a flyer within the ellipse of a `groundOnly` burst, with a clear way to it, as a `MoveHit` without effect (reason `Flying`), and puts it in `hit`, so it is told once per burst.
3. **The event** `MoveHadNoEffect { attacker, target, used, reason, position, head }` in `BattleEvents.h`. `BattleDirector::apply` publishes it for such a `MoveHit`, and for ×0 (reason `Type`) in place of `CombatantDamaged`. Neither damages
   or calls `hurt`. The checks at the top of `apply` (sides, alive, HP) hold for both.
4. **`FeedbackPopups`** shows it: `DamagePopup::of({0, 0.f})`, so the words and the look stay in one place. Share the placing above the bar with the damage's handler.

**To decide while doing it, and to say in the report** (proposals): a flyer that is landing counts as flying until it touches down; a hit without effect doesn't play the move's hit effect; a flyer still higher than
the burst (the first moment of a battle) is told too, so who flies is asked before the overlap in height.

**Watch out:**

- A flyer in `hit` that lands while the burst still grows isn't hit by it any more. Whirlpool hits at once (`grow` 0), so it can't happen with it.
- A jumper and one on a rock stay silent: `BurstSystemTests` has the case with a hoverer, a jumper and a raised one. Its fighters have no `LocomotionComponent`, so the hoverer needs one.
- Every event needs a producer and a row in `game-events.md`. `TestEvents::drain<MoveHadNoEffect>` is how a test reads it.
- The AI must not change: `AIMovesTests`.

**Tests:** `Burst` (a hoverer is reported once and not hurt; the same one landed is hit; a jumper and one on a rock give nothing), `BattleDirector` (both reasons; no HP lost, no `CombatantDamaged`, its move goes on), `FeedbackPopups`
("No effect" above the bar), `GameplayState` or `BattleState` (no shake).

**Documents to correct:** `game-events.md`, `game-battle.md`, `game-state-ui.md` (`FeedbackPopups`), `game-ecs.md` if it names `MoveHit`, FORMAT (`groundOnly`, `immune`).

**For the owner to run then:**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="Burst,Cone,BattleDirector,FeedbackPopups,AIMoves,GameSession,SessionSchedule,ShippedContent"
build-debug\PokemonRPG.exe
```

In the game, viridian_forest: F8, then Whirlpool (key 2) on the flock: "No effect", and the birds go on. Jump over the Politoed's Whirlpool: no text.

**After it:** EI06, Surf is a thin front ⚑.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| EI01 | The splash on the target | done | e6fd67e | 2026-12-19 | `ProjectileSystem`: `Contact::body`, `endOn`. Three new tests. Both builds without warnings |
| EI02 | One white flash when hurt | done | 071079d | 2026-12-19 | `HitFlash::whiteOf`, `battle.hitFlash`. A new suite, `HitFlash`. Both builds without warnings |
| EI03 | The camera shakes when the player is hit | done | 5ae6a16, dfe974f | 2026-12-19 | `CameraShake`, `CombatantDamaged::hpLost` and `hpMax`, `RenderSystem::cameraView()`, `game.json` `cameraShake`. A new suite, `CameraShake`. Both builds without warnings |
| EI04 | Popups with decorators | done | 1148599, 8a1e042 | 2026-12-19 | `DamagePopup::kDecorators`, `withBorder` (the owner's wish), `TextEdge`, `textLeft`, `HeadHeight.h`, `CombatantDamaged::head`; engine: `TextOutline`, `stretchX`. Both builds without warnings |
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
| EI02 | The blow that beats the player doesn't flash: they aren't hurt then, and have no picture. The same for an opponent that stays in the world after its defeat (a tame one, without a venue) | None: since EI03 that blow shakes the picture, and the owner is content with how it feels |
| Planning | A hit of a type that does nothing (×0) would still hurt its target and interrupt its move. No shipped type has one | EI05 |

## Session log

| Date | Step | What happened |
|---|---|---|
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
