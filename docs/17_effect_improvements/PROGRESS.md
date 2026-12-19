# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI04, popups with decorators

**First:** the owner's run of EI03 (below). If something failed, that comes before EI04.

**Goal.** A popup says why a move did much or little: the number, larger or smaller, with a line below it; centred, with a shadow. Plan: [EI04](PLAN.md#ei04-popups-with-decorators--m). Decision: D192. Size M.

**Read in the source (2026-12-19):**

- `DamagePopup::of` (`state/`) makes one text and a colour from `amount` and `effectiveness`; `FeedbackPopups` hands it to `GameSession::popUp`, which takes no size. `DamagePopupTests` and `FeedbackPopupsTests`
  have the old wording.
- A popup is one entity with one `TextRenderComponent`, at half a tile above its owner's position (`FloatingTextSystem::spawn`). The line below can be a second one, with a lower offset: it rises and fades by itself.
- `FloatingTextSystem::update` fades by setting `color.a`. The shadow has to take its alpha from the text's, or it stays when the text is gone.
- `GameplayRenderer` submits the texts and has the font; `RenderSystem::textWidth` measures. Centred text must land on whole pixels, or it blurs.
- The alert's "!" is centred by hand in `FeedbackPopups` (`-0.15f * size`). With the flag it needn't be.

**After it:** EI05, "No effect" as a fact of the battle.

## To be run by the owner: EI03

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="CameraShake,GameplayRenderer,BattleHudRenderer,BattleState,BattleDirector,FeedbackPopups,ContentManifestLoader,SessionContent,ShippedContent"
build-debug\engine\tests\engine_tests.exe -ts="RenderSystem"
build-debug\PokemonRPG.exe
```

In the game, route_1: let the wild Bulbasaur hit you. The picture shakes for a moment, more the more health it took, also at the blow that beats you; the HUD at the screen's edges stays still. The marker stays under
the mouse meanwhile, and an attack goes there. Your own hits shake nothing. Near the map's edge nothing beyond it shows. `cameraShake` in `game.json` makes it stronger or weaker; `"strength": [0, 0]` turns it off.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| EI01 | The splash on the target | done | e6fd67e | 2026-12-19 | `ProjectileSystem`: `Contact::body`, `endOn`. Three new tests. Both builds without warnings |
| EI02 | One white flash when hurt | done | 071079d | 2026-12-19 | `HitFlash::whiteOf`, `battle.hitFlash`. A new suite, `HitFlash`. Both builds without warnings |
| EI03 | The camera shakes when the player is hit | done, tests pending | 5ae6a16, dfe974f | 2026-12-19 | `CameraShake`, `CombatantDamaged::hpLost` and `hpMax`, `RenderSystem::cameraView()`, `game.json` `cameraShake`. A new suite, `CameraShake`. Both builds without warnings |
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
| EI02 | The blow that beats the player doesn't flash: they aren't hurt then, and have no picture. The same for an opponent that stays in the world after its defeat (a tame one, without a venue) | EI03 covers the player: that blow shakes the picture. Ask the owner whether it is enough |
| Planning | A hit of a type that does nothing (×0) would still hurt its target and interrupt its move. No shipped type has one | EI05 |

## Session log

| Date | Step | What happened |
|---|---|---|
| 2026-12-19 | EI03 | The owner ran the tests: all pass but one, "a shake runs out under a dialogue and a menu". The test was wrong, not the game: its manifest names no UI font. Fixed in dfe974f; to be run again |
| 2026-12-19 | EI03 | Done as planned, and two things the plan didn't have: the aim marker and the battle's area are drawn in the world, so they take the shaken view, from the new `RenderSystem::cameraView()`; and the shake runs out under the menus too, not only under a dialogue. A new hit starts it again with at least what was left. The tests weren't run, nor was the game |
| 2026-12-19 | EI02 | The owner ran the tests (all pass) and the game: the flash works |
| 2026-12-19 | EI02 | Done as planned. Read in the code: the `Ending` interrupts everyone, which ends a `Hurt`, so nobody stays white in it; and the blow that beats the player leaves neither a `Hurt` nor a picture, so it shows no flash (the plan's "the last hit flashes too" holds for opponents). The tests weren't run, nor was the game |
| 2026-12-19 | EI01 | The owner ran the tests (all pass) and the game: it looks better |
| 2026-12-19 | EI01 | Done as planned; only where the impact is drawn changes. Beyond the plan's tests: shots that only graze the target, and the height for a low body and one without a top. The tests weren't run, nor was the game |
| 2026-12-19 | Planning | The owner's answers (Q1–Q5 and the splash's place); D189–D195 written; the handover for EI01. No code changed, nothing built |
| 2026-12-19 | Planning | Plan written from the source and the pack; the pictures in `img/` are mock-ups made from the real sheets, not screenshots. No code changed, nothing built |
