# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI05, "No effect" as a fact of the battle ⚑

**First:** the owner's run of EI04 (below). If something failed, that comes before EI05.

**Goal.** A move that does nothing says so, and hurts nobody: a flyer over a Whirlpool, and a type that is immune (×0). Plan: [EI05](PLAN.md#ei05-no-effect-as-a-fact-of-the-battle--m-). Decision: D193. Size M. ⚑ A new event, and `MoveHit` changes.

**Read in the source (2026-12-19):**

- `BurstSystem`'s `advance` drops whoever is above `kGroundTolerance` in the `covers` it hands to `AreaHits::collect`. `covers` gets only a `Volume`, so it can't tell who flies from who jumped: it needs the id too, or
  `collect` a third answer. `ConeSystem` uses `collect` as well.
- `collect` asks for the overlap in height first, then `covers`, then a clear way, and then puts the target in `area.hit`. A flyer told "No effect" belongs in `area.hit` too, so it is told once per burst.
- Who flies: `LocomotionComponent::mode` holds a `Flying`. With `landing` it is still in the air on its way down.
- `BattleDirector::apply` is where a ×0 hit becomes a `CombatantDamaged` with 0 and then `hurt(target)`. Both must stop for it.
- `CombatantDamaged` has two subscribers, `FeedbackPopups` (number and the move's hit effect) and `GameplayState` (the shake). Neither hears of a hit without effect then.
- `DamagePopup::withImmunity` (EI04) makes "No effect". `FeedbackPopups` can ask `DamagePopup::of({0, 0.f})` for the new event, so the words stay in one place.

**To decide or to ask:** whether a flyer that is landing counts as flying (proposal: yes, until touchdown); whether a ×0 hit still plays the move's hit effect (proposal: no).

**After it:** EI06, Surf is a thin front ⚑.

## To be run by the owner: EI04

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="DamagePopup,FeedbackPopups,GameplayRenderer,BattleHudRenderer,BattleDirector,HealthBar*,GameSession,Presence,ShippedContent"
build-debug\engine\tests\engine_tests.exe -ts="RenderSystem"
build-debug\PokemonRPG.exe
```

In the game, route_1: Water Gun (key 3) at the wild Bulbasaur: a small dull blue number, "Not very effective" below it. F8, then Ember (key 1): a larger gold one, "Super effective!". Its Tackle on you: the white number
alone. All three with a dark border of 1 px, which fades with them. Every popup is 1.4 times as wide as the font (`kPopupStretch`). They start just above the health bar, also at the last blow and over a
hovering bird, and no bar covers a popup. The exp, a potion picked up and the "+N HP" of one used are centred, with a shadow and no border. The "!" of an alert is centred over the head.
"No effect" can't be seen before EI05.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| EI01 | The splash on the target | done | e6fd67e | 2026-12-19 | `ProjectileSystem`: `Contact::body`, `endOn`. Three new tests. Both builds without warnings |
| EI02 | One white flash when hurt | done | 071079d | 2026-12-19 | `HitFlash::whiteOf`, `battle.hitFlash`. A new suite, `HitFlash`. Both builds without warnings |
| EI03 | The camera shakes when the player is hit | done | 5ae6a16, dfe974f | 2026-12-19 | `CameraShake`, `CombatantDamaged::hpLost` and `hpMax`, `RenderSystem::cameraView()`, `game.json` `cameraShake`. A new suite, `CameraShake`. Both builds without warnings |
| EI04 | Popups with decorators | done, tests pending | 1148599 | 2026-12-19 | `DamagePopup::kDecorators`, `withBorder` (the owner's wish), `TextEdge`, `textLeft`; engine: `TextOutline`. Both builds without warnings |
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
