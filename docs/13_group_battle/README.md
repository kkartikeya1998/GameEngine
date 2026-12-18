# Group battles

A wild swarm can fight the player together: a battle with any of its members is one with all of them. A few fight at a
time, one of those attacks while the others circle, and when one faints the next flies in, the leader last. Which swarm
does so, and how many at a time, is content.

| Document | Role |
|---|---|
| [PLAN.md](PLAN.md) | Steps G01–G09: the model, the numbers, the risks, the smoke test |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D127–D141 (shared log) |

How the code does it now: [game-battle](../01_architecture/modules/game-battle.md) §5.4 (the roster) and §5.5 (the
turns). The content format: [FORMAT](../04_assets/FORMAT.md) §2 (`battle`, `playerHud`, `opponentList`, `battleArea`), §7 (`swarm`) and §8.6 (the `battle` step).

## In short

- **Who is in** is decided once, when the battle starts: the one that started it, the others by their distance to the
  player, the leader last (`SwarmQuery::partyOf`). `BattleDirector` holds them as a roster.
- **Fighting or waiting:** the first `atOnce` fight. The others circle farther out and higher up, and can't be hit.
- **Turns:** one attacks, then stands for a second, so a dodge can be answered. The others circle (`BattleAISystem`).
- **The end:** won when all have fainted, fled from the nearest that fights. Survivors keep their damage. Exp comes as
  each one faints.
- One opponent, or the last one left, fights as a single wild Pokemon does.
- **The screen:** bottom right every opponent's name, level and HP, the waiting ones dimmed (`OpponentListRenderer`);
  bottom left the player's HP, also outside battles (`PlayerHudRenderer`).

- **The area:** a circle on the ground around the player and everyone in the battle (`BattleDirector::area`). It goes
  with the player and changes no rule. A battle can be given a fixed one instead, a circle or a rectangle, whose edge nobody
  crosses ([trainer battles](../14_trainer_battle/README.md)).

## Change the area

| What | How |
|---|---|
| Its size | `battle.areaMargin` in `game.json`: tiles beyond the reserves' circle. More than 0.25 and its top and bottom leave the view |
| The line, the ground in it | `battleArea.lineWidth`, `colors.line`, `colors.fill`; alpha 0 turns one off |
| **The rest of the game dimmed** | `"outside": [0, 0, 0, 150]` in `battleArea.colors`. The health bars, the aim marker and the HUD stay bright |
| Something seen only in the circle (such as a drop) while a battle runs | In the code that draws or uses it: `const auto area = session.battles().area();`, then skip it `if (area && !area->contains(position))`. `area()` is empty without a battle, so afterwards everything shows |
| **A fixed field** | A Pokemon that leads a `team` is fought in one: a rectangle in the map's layer `areas`, which the team names ([docs/14_trainer_battle](../14_trainer_battle/README.md#make-a-team)). Its edge stops both sides and keeps others out (D142). For another kind of battle, in the code that starts it: `setup.venue`, whose `area` is `BattleArea::rectangle(box)` (world px) or `BattleArea::circle(center, radius)`. It has the same look, and `contains` works the same |
| Another shape or effect (a soft edge, a pulse) | `BattleAreaRenderer::submit`, the only code that draws it |

## The shipped flock

`forest_swarm` in viridian_forest: four Spearow (levels 2–4, ambush within 1.25 tiles) and the Fearow that leads them
(levels 6–7, on a press), three at a time.

| What | Where |
|---|---|
| How many fight at a time, the levels, the scripts | `games/pokemon_rpg/maps/viridian_forest.tmj`, then `python games/pokemon_rpg/scripts/import_tiled.py` |
| How many attack at a time, both circles, how long an attacker stands | `battle` in `games/pokemon_rpg/assets/game.json` |
| The size and the look of the circle | `battle.areaMargin` and `battleArea` in `games/pokemon_rpg/assets/game.json` |
| The look of the HUD | `playerHud` and `opponentList` in `games/pokemon_rpg/assets/game.json` |
| The lines | `games/pokemon_rpg/assets/interactions/swarm_ambush.interaction.json`, `swarm_battle.interaction.json` |

## Make a swarm fight together

Give its point in the map the int property `swarm.battle.atOnce`, and its members scripts with a `battle` step
(`swarm_ambush` on a `proximity` trigger, `swarm_battle` on a press). Every member needs a `creature`, as the wild
prefabs have. How to make a swarm: [docs/12_swarm](../12_swarm/README.md).
