# Effect improvements progress

Shared state across sessions. **Read this first** in every session, and **update it last**. Plan: [PLAN.md](PLAN.md).

## Next step: EI04, popups with decorators

EI01 to EI03 are tested and seen; nothing is open before this.

**Goal.** A popup says why a move did much or little: the number, larger or smaller, and a line below it; centred over its owner, with a thin dark shadow. Plan: [EI04](PLAN.md#ei04-popups-with-decorators--m).
Decision: D192 (by value, not a class chain; don't ask again). Size M. No change to a fight, to the content format or to the engine.

| Hit | Number | Line below |
|---|---|---|
| Plain | `-12`, white | none |
| Super effective | `-24`, larger, gold | `Super effective!`, gold |
| Not very effective | `-5`, smaller, dull blue | `Not very effective`, dull blue |
| No effect | none | `No effect`, grey |

**How it works today (read in the source, 2026-12-19):**

- `DamagePopup::of(amount, effectiveness)` (`state/`, pure) gives one text and a colour. `FeedbackPopups` passes them to `GameSession::popUp`, which calls `FloatingTextSystem::spawn` half a tile above the owner, always at 16 px.
- A popup is one entity with one `TextRenderComponent`. Its position is the **top left** of the text, so today it starts at the owner's middle and runs to the right.
- `FloatingTextSystem::update` fades it by writing `color.a`. `GameplayRenderer` draws every `TextRenderComponent` (its loop is near the end of `render`).
- The heal's "+N HP" calls `FloatingTextSystem::spawn` itself, not `popUp`. The alert's "!" comes from `spawnMarker` and is centred by hand, with `-0.15f * size` in `FeedbackPopups`.

**What to change, in this order** (the build is green after each):

1. **Drawing.** `TextRenderComponent` gets `centred` and `shadow`, both false by default. `GameplayRenderer` moves a centred text left by half of `RenderSystem::textWidth`, rounded, and submits the shadow just before the
   text: same layer and depth, so the order of submission holds. The shadow takes its alpha from the text's, or it stays when the text has faded.
2. **Spawning.** `FloatingTextSystem::spawn` sets both flags, so every popup gets them ("+N HP", exp and items too), and takes a character size (default `kPopupCharacterSize`); so does `popUp`, with an offset for the line
   below. `spawnMarker` can be centred too, without its `-0.15f`.
3. **The decorators.** In `DamagePopup.h`: `HitFacts` (amount, effectiveness), `HitPopup` and the list `kDecorators`, as in the plan. `of` starts with the plain number and applies each. Immunity comes last: it clears the number.
4. **`FeedbackPopups`** pops up the number and the line, each only if it isn't empty: two entities, which rise and fade alike.

**To decide while doing it, and to say in the report** (proposals): the sizes, 22, 16 and 13 px, and 13 for the line; the line where the popup is now, with the number above it, as lower down it would cover the
body; the dull blue, light enough to be read on grass.

**Watch out:**

- `textWidth` is 0 for the tests' placeholder font. So put the centring in a small pure function and test that; `ShippedContentTests` (near line 1674) shows how to get the real font.
- `FrameRecorder` doesn't keep the world's texts, only the call `"text"`. It needs a list of them (position, size, colour) for the tests of the shadow and of the order.
- A test that draws a dialogue or a menu on the fixture of `BattleStateTests` must set `content.manifest.uiFont` (EI03).
- "No effect" can't be seen in the game before EI05: no shipped type is immune, and a flyer over a Whirlpool isn't reported yet. Only the tests show it.

**Tests:** `DamagePopup` (all four rows; both texts are replaced), `FeedbackPopups` (the first case counts 2 popups and will have 3; the alert's place, if it is centred by the flag), `GameplayRenderer` (centred, the shadow before its
text and fading with it), `GameSession` (a popup's size and place).

**Documents to correct:** `game-state-ui.md` (the rows `DamagePopup`, `FeedbackPopups`, `GameplayRenderer`), `game-ecs.md` (`TextRenderComponent`, `FloatingTextSystem::spawn`), `game-session.md` if it names `popUp`.

**For the owner to run then:**

```
build-debug\games\pokemon_rpg\tests\pokemon_rpg_tests.exe -ts="DamagePopup,FeedbackPopups,GameplayRenderer,BattleHudRenderer,GameSession,ShippedContent"
build-debug\PokemonRPG.exe
```

In the game, route_1: Water Gun (key 3) at the wild Bulbasaur: "Not very effective". F8, then Ember (key 1): "Super effective!". Its Tackle on you: the number alone. The exp and a potion picked up are centred too.

**After it:** EI05, "No effect" as a fact of the battle ⚑.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| EI01 | The splash on the target | done | e6fd67e | 2026-12-19 | `ProjectileSystem`: `Contact::body`, `endOn`. Three new tests. Both builds without warnings |
| EI02 | One white flash when hurt | done | 071079d | 2026-12-19 | `HitFlash::whiteOf`, `battle.hitFlash`. A new suite, `HitFlash`. Both builds without warnings |
| EI03 | The camera shakes when the player is hit | done | 5ae6a16, dfe974f | 2026-12-19 | `CameraShake`, `CombatantDamaged::hpLost` and `hpMax`, `RenderSystem::cameraView()`, `game.json` `cameraShake`. A new suite, `CameraShake`. Both builds without warnings |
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
| EI02 | The blow that beats the player doesn't flash: they aren't hurt then, and have no picture. The same for an opponent that stays in the world after its defeat (a tame one, without a venue) | None: since EI03 that blow shakes the picture, and the owner is content with how it feels |
| Planning | A hit of a type that does nothing (×0) would still hurt its target and interrupt its move. No shipped type has one | EI05 |

## Session log

| Date | Step | What happened |
|---|---|---|
| 2026-12-19 | EI03 | The owner ran the tests again (all pass) and the game: the feel is perfect, so the numbers stay. The handover for EI04 written from the source |
| 2026-12-19 | EI03 | The owner ran the tests: all pass but one, "a shake runs out under a dialogue and a menu". The test was wrong, not the game: its manifest names no UI font. Fixed in dfe974f; to be run again |
| 2026-12-19 | EI03 | Done as planned, and two things the plan didn't have: the aim marker and the battle's area are drawn in the world, so they take the shaken view, from the new `RenderSystem::cameraView()`; and the shake runs out under the menus too, not only under a dialogue. A new hit starts it again with at least what was left. The tests weren't run, nor was the game |
| 2026-12-19 | EI02 | The owner ran the tests (all pass) and the game: the flash works |
| 2026-12-19 | EI02 | Done as planned. Read in the code: the `Ending` interrupts everyone, which ends a `Hurt`, so nobody stays white in it; and the blow that beats the player leaves neither a `Hurt` nor a picture, so it shows no flash (the plan's "the last hit flashes too" holds for opponents). The tests weren't run, nor was the game |
| 2026-12-19 | EI01 | The owner ran the tests (all pass) and the game: it looks better |
| 2026-12-19 | EI01 | Done as planned; only where the impact is drawn changes. Beyond the plan's tests: shots that only graze the target, and the height for a low body and one without a top. The tests weren't run, nor was the game |
| 2026-12-19 | Planning | The owner's answers (Q1–Q5 and the splash's place); D189–D195 written; the handover for EI01. No code changed, nothing built |
| 2026-12-19 | Planning | Plan written from the source and the pack; the pictures in `img/` are mock-ups made from the real sheets, not screenshots. No code changed, nothing built |
