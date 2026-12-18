# Group battles

A wild swarm can fight the player together: a battle with any of its members is one with all of them. A few fight at a
time, one of those attacks while the others circle, and when one faints the next flies in, the leader last. Which swarm
does so, and how many at a time, is content.

| Document | Role |
|---|---|
| [PLAN.md](PLAN.md) | Steps G01–G07: the model, the numbers, the risks, the smoke test |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D127–D138 (shared log) |

How the code does it now: [game-battle](../01_architecture/modules/game-battle.md) §5.4 (the roster) and §5.5 (the
turns). The content format: [FORMAT](../04_assets/FORMAT.md) §2 (`battle`, `playerHud`, `opponentList`), §7 (`swarm`) and §8.6 (the `battle` step).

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

## The shipped flock

`forest_swarm` in viridian_forest: four Spearow (levels 2–4, ambush within 1.25 tiles) and the Fearow that leads them
(levels 6–7, on a press), three at a time.

| What | Where |
|---|---|
| How many fight at a time, the levels, the scripts | `games/pokemon_rpg/maps/viridian_forest.tmj`, then `python games/pokemon_rpg/scripts/import_tiled.py` |
| How many attack at a time, both circles, how long an attacker stands | `battle` in `games/pokemon_rpg/assets/game.json` |
| The look of the HUD | `playerHud` and `opponentList` in `games/pokemon_rpg/assets/game.json` |
| The lines | `games/pokemon_rpg/assets/interactions/swarm_ambush.interaction.json`, `swarm_battle.interaction.json` |

## Make a swarm fight together

Give its point in the map the int property `swarm.battle.atOnce`, and its members scripts with a `battle` step
(`swarm_ambush` on a `proximity` trigger, `swarm_battle` on a press). Every member needs a `creature`, as the wild
prefabs have. How to make a swarm: [docs/12_swarm](../12_swarm/README.md).
