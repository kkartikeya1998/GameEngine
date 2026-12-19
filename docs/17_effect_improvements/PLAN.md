# Effect improvements plan

Status: **settled**, EI01 to EI04 built (2026-12-19). Progress and the handover for the next step: [PROGRESS.md](PROGRESS.md). Decisions: D189–D195 in
[DECISIONS.md](../02_refactor/DECISIONS.md). Branch: `effect_improvements`. Commits: `[Effects EINN] <summary>`.
⚑ marks a change of a public API or of the content format. The general step rules are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).
It builds on the [move effects](../15_move_effects/README.md) and the [battle state](../16_battle_state/README.md).

## Goal

Hits that can be seen and read: the splash is on the target, a hit flashes, a blow to the player shakes the camera, a popup says why a move did
little or nothing, Surf is a wave that passes, and a dropped item bounces.

## Feasibility

All of it can be done with the engine as it is; nothing needs a new library or shader. Sizes: S is a small step, M a medium one.

| | Wish | Feasible | Size | Step |
|---|---|---|---|---|
| 1 | Splash at the middle of the target | Yes. The hit itself stays at the edge, only the art moves | S | EI01 |
| 2 | Surf: shoreline foam, a thin box | Yes. Two parts: the box, then the art. The foam gets brighter colours and a second line | M + S | EI06, EI07 |
| 3 | One white flash when hurt | Yes, nearly free: the flash shader is there since the evolution (D67) | S | EI02 |
| 4 | Camera shake by the share of health lost | Yes. Only the picture shakes, not the aim | S | EI03 |
| 5 | Popups with decorators | Yes. By value, not as a class chain. "No effect" from Whirlpool needs a new fact from the battle | M + M | EI04, EI05 |
| 6 | Dropped items bounce | Yes. An item can't be picked up until it has landed | S | EI08 |

## Decided by the owner (2026-12-19)

| | Question | Answer |
|---|---|---|
| Q1 | The grey text | **"No effect"**: "Not effective" is too close to "Not very effective" |
| Q2 | Decorators by value, or the classic class chain? | Whatever fits the design. It is **by value**; EI04 says why |
| Q3 | Which foam for Surf? | **Two lines, recoloured** (last row of the picture in EI07) |
| Q4 | Who gets "No effect" from Whirlpool? | **Only who flies.** Whoever jumped or stands on a rock dodged it, and sees nothing |
| Q5 | "Bound animation"? | **A bounce**, and an item can be picked up from its first landing on |
| – | Where does the splash go? | **Its pivot on the middle of the target**, for every projectile (middle column of the picture in EI01). The art isn't centred |

## What is there today (checked against the source, 2026-12-19)

- **The splash.** `ProjectileSystem` stops the projectile where its cube (0.25 tiles) touches the target's box, and the impact is drawn at that point. In art pixels that
  is 8 (half the cube) + 7 (half the box) = 15 from the middle, while a Charmander's body ends about 10 from it. The pack's impacts also lie wholly on the shooter's side of
  their pivot. Both together make the gap. Only projectiles have it: `hit` (Tackle's spark) is at the middle of the body already.
- **Surf.** The box is a square of 1.5 tiles that moves 1.5 tiles, so it covers 3 tiles and whoever stands in its first half is hit at once. The art is a wave **seen from the side**,
  turned with the aim (D160). Straight up or down it stands on its side: that is why it looks weird, and no other side view would be better.
- **The flash.** `ResolvedSprite::flash` and `SpriteFlashComponent` exist. Only `EvolutionService` uses them.
- **The camera.** `GameSession::cameraView()` is read by three: the world's picture, the aim of an attack and the aim marker. Nothing shakes.
- **Popups.** `DamagePopup::of` builds one line of text and a colour. "no effect" and "not very effective" have the same grey. The text starts at the target and runs to the right.
- **No effect by type can't happen yet.** `immune` is in the type format, but none of the six types uses it: that needs a type like Ghost, Ground or Electric. If it did happen,
  the target would still be hurt and its move interrupted.
- **No effect by flying is silent.** `BurstSystem` skips whoever is above the ground (`groundOnly`, D178), so nobody hears of it.
- **Drops.** `DropService` puts the item on a free spot, at once and still.

## Steps

Each is playable by itself. The order is from the cheapest and most visible to the largest; only EI05 needs EI04, and EI07 needs EI06.

### EI01: The splash on the target · S

![The impact now, with its pivot on the middle, and with its art on the middle](img/impacts.png)

- The owner chose the middle column: the pivot on the middle of the target.
- When a projectile hits somebody, it ends at the middle of the target's footprint instead of where it touched it, and its z is kept within the target's body (for one who hovers or jumps). That
  happens in the step of the hit, as a beaten target is gone before the art is made. What it hits, and when, doesn't change.
- A wall, its range, the field's edge, its user leaving the battle: where it stopped, as now.
- No effect's `clips.json` changes, and nothing in `MoveEffectSystem`: it draws the impact where the projectile ended. A steep shot's two halves (D165) meet on the target too.
- Tests: a hit from each side and at a slant ends at the middle; z for a hoverer; a target destroyed after the hit; a shot at a wall ends at the wall.

### EI02: One white flash when hurt · S

- For the first 0.08 s of `Hurt` the sprite is white, fading to its own colours (`game.json` `battle.hitFlash`, 0 turns it off). Once per hit.
- **No new component and no timer.** How white somebody is follows from how long they have been hurt: a pure function `HitFlash::whiteOf`, which `GameplayRenderer` asks. So nothing
  can be left white when a battle ends, and the evolution's flash can't be overwritten: the renderer takes the larger of the two.
- The last hit flashes too: the beaten one is a picture with a `hurt` part of its own (`FaintEffect`), and the function knows it.
- Tests: the curve; a second hit starts it again; a faint; the player during an evolution.

### EI03: The camera shakes when the player is hit · S

- `CombatantDamaged` gets `hpLost` and `hpMax`, as `amount` may be more than was left.
- `CameraShake` (`state/`): a small value class with `hit(share)`, `update(dt)` and `offset()`. `GameplayState` owns it and feeds it from the event. A quick sine that dies away, without random
  numbers, so it can be tested.
- Strength: 2 px for a scratch, rising to 10 px when half the health or more is lost, over 0.3 s (`game.json` `cameraShake`). The view is 1024 px wide. A new hit never makes a running shake weaker.
- **Only what is drawn moves.** `cameraView()` stays still, so an attack goes where the mouse points. The HUD is screen space and stays still too. The offset is in whole pixels (no
  seams between tiles) and stops at the map's edge.
- It also runs on under a dialogue (`updateBlocked`), so it can't stick.

### EI04: Popups with decorators · M

A popup starts as the plain number, and each decorator adds what it knows:

| Hit | Number | Line below |
|---|---|---|
| Plain | `-12`, white | none |
| Super effective | `-24`, larger, gold | `Super effective!`, gold |
| Not very effective | `-5`, smaller, dull blue | `Not very effective`, dull blue |
| No effect | none | `No effect`, grey |

```cpp
struct HitPopup { std::string number; std::string label; engine::Color color; unsigned size; };
using Decorator = HitPopup (*)(HitPopup, const HitFacts &);

// A new rule is one function and one entry here.
constexpr std::array<Decorator, 3> kDecorators{&withEffectiveness, &withBorder, &withImmunity};
```

**Why by value and not the classic pattern (D192).** The classic one is an interface `IPopup`, with each decorator a class that owns the one inside it through a `unique_ptr`. It is worth that
when what is wrapped has *behaviour* and is wrapped differently while the game runs. A popup is a few values, made once. By value it has the same idea and the same way to grow (critical hits,
"Blocked", "Resisted by its ability"), without an allocation per layer or virtual calls, and the order is in one list. It also fits how the code already works: `DamagePopup` is pure and tested without a session.

Also in this step, since every popup gains from it:

- Text is **centred** over its owner. Only the renderer can measure text, so it's a flag on `TextRenderComponent`.
- A thin dark shadow behind it, as grey on grass is hard to read.
- Damage popups have a dark border of 1 px instead, by the decorator `withBorder` (the owner's wish, 2026-12-19).
- Exp and item popups stay as they are, but centred.

### EI05: "No effect" as a fact of the battle · M ⚑

- `MoveHit` says whether it was a hit or had no effect, and why. `BurstSystem` reports a flyer inside a `groundOnly` burst that way, once per use, instead of saying nothing.
- `BattleDirector` publishes a new event, `MoveHadNoEffect { attacker, target, used, reason, position }`, with the reason `Type` or `Flying`. `FeedbackPopups` shows it.
- A type that does nothing (×0) becomes the same event, instead of a `CombatantDamaged` with 0.
- **Behaviour change:** whoever a move has no effect on isn't hurt: no flash, no shake, and their own move isn't interrupted. Today a ×0 hit would do that.
- One who jumped or stands on a rock dodged it: no text.
- Tests: a hovering bird gives the event once and loses no HP; the same bird once landed is hit; a jumper gives nothing; a ×0 type interrupts nobody.
- Trying it: Whirlpool on the flock in viridian_forest. The type's "No effect" is only in the tests until a type uses `immune`.

### EI06: Surf is a thin front · M ⚑

- The motion `wave` gets `width` (across its way) and `depth` (along it) in place of `size`. Proposed:

| | Now | New |
|---|---|---|
| Box | 1.5 x 1.5 | 1.3 wide, **0.25** deep |
| Range and speed | 1.5 at 3 tiles/s | 2.75 at 4.5 tiles/s |
| Reaches | 3 tiles | 3 tiles |
| Over after | 0.5 s | 0.61 s |

- **The box turns with the aim.** Today it is always upright, which a square can afford; a thin one can't. Along its way a turned box sweeps a longer box of the same direction, so the test is
  one turned box against an upright one: `HitShape::triangleOverlaps` made to take any convex shape. Nothing can slip through between two steps.
- `BattleAISystem` asks the same shape for its reach, so opponents go on hitting what they aim at (`AIMovesTests` checks every side). The magenta debug box shows the turned front.
- **Balance:** a hit now comes when the front arrives, nearest first, not all at once. It passes somebody in about 0.1 s instead of 0.5 s or more, so a jump over it becomes much easier and
  is no longer a matter of landing in it. Surf gets fairer, and a little weaker. Power 90 and the cooldown stay.

### EI07: Surf's new art · S (needs EI06)

![Surf's art in five directions: now, shoreline foam, two lines of it, and recoloured](img/surf.png)

**The owner's idea, the shoreline foam, suits it better than the art there is:** the foam is a line on the ground seen from above, so it can be turned any way. Three things follow from the art:

- **It is dark and thin.** It comes from version 0.10 of the pack, with its own dull palette. So it is two lines, one behind the other, in the blues of Water Gun (the owner's choice, the last row).
- It is drawn **across** its way, not along it. So the script turns it by a quarter, and it points right like all art (done so in EI07; the plan was an exception to D160 in the code).
- It is a loop that rises and falls. Surf plays frames 0 to 11 on its way (0.6 s) and 12 to 15 as its end: it swells, passes and runs out.

How: a small script, `scripts/make_surf_foam.py`, makes the sheet `water/surf-foam` from the pack's (two lines, the second the mirror image of the first (the owner's wish), five colours swapped) in the layout that `import_fx.py` reads. So neither the importer nor the
game has to learn anything. The old version's licence is CC0 as well, so it may be changed. `tidal-wave` is deleted from the assets.

To be looked at in the game: a wave to the side is 1.3 tiles tall on the screen but has one depth, so it covers some and is covered by others. If that looks wrong, it is drawn on the ground, below everyone.

**Looked at and not recommended:** `water/healing-wave` (a fine curl, but a side view with healing crosses), `wind/wind-slash-wave` (turns well, but is a blade of wind and will be wanted for a
Flying move), `water/frost-mist-spray` (ice), `water/water-jet` (a beam: a good Hydro Pump later).

### EI08: Dropped items bounce · S

- `DropBounceComponent` (its age) and a pure `DropBounce::heightAt(t)`: up 0.4 tiles and down in 0.4 s, then two smaller bounces, still after about 0.8 s. Numbers in `game.json` `dropBounce`.
- The item's place is fixed from the start, so pickup, collision and depth don't change: only the drawing is raised, with a shadow below. It gets no `ElevationComponent`: that marks creatures.
- `ItemPickup` leaves it until its first landing. It goes on under a dialogue (`RunsIn::Overlay`). Items of the map and from scripts lie still.
- Tests: the curve ends at 0; no pickup before the landing, one after it; nothing left over once it lies still.

## Further recommendations (not in the plan)

| Idea | Why | Cost |
|---|---|---|
| A short freeze (0.05 s) on strong hits | With flash and shake the third part of a hit that feels heavy. The fixed steps and the AI's timing need care, so after EI03 | M |
| `ui/coin-pickup` sparkle when an item is picked up | Fits the bounce; one copied effect and one call | S |
| A splash on each one Surf hits (`effects.hit`) | The format can do it already. See first whether flash and number are enough | content |

## Risks

- **Too much at once:** flash, shake, splash and number come in the same frame. That is why every strength is a number in `game.json` that can be 0.
- **EI06 is the only one that changes the rules of a fight.** It is a step of its own, so it can be taken back without the art.
- **Positions in tests:** EI01 moves impacts and EI06 the wave; tests in `ProjectileSystem`, `MoveEffectSystem`, `WaveSystem`, `AIMoves` and `ShippedContent` will have to change with them.

## Smoke test

1. route_1: Water Gun at the wild Bulbasaur from all four sides and at a slant. The splash is on it; a shot at a wall splashes there.
2. Every hit flashes once, the last one too. Let it hit you: small hits shake little, big ones more, and the aim stays under the mouse.
3. Water Gun on the Bulbasaur: "Not very effective". F8, then Ember: "Super effective!".
4. viridian_forest: Whirlpool on the flock says "No effect"; jump over the Politoed's: no text.
5. Surf in all directions, with the debug box on: the box lies on the foam. Two opponents in a row are hit one after the other.
6. Beat the Bulbasaur until a potion drops: it bounces, then can be picked up.
