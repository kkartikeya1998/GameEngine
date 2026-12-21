# Swarms

A **swarm** is a group of wild Pokemon that stays together: its members rest near each other and travel together. A
**led** swarm gathers around its leader, and the next member leads when the leader faints. A **leaderless** one goes
from place to place as a group. A swarm is content: a new one needs no C++.

| Document | Role |
|---|---|
| [PLAN.md](PLAN.md) | Steps W01–W05: the model, the numbers, the fixed step, the smoke test |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D118–D126 (shared log) |

How the code does it now: [game-ecs](../01_architecture/modules/game-ecs.md) (`SwarmSystem`, `CreatureAISystem`),
[game-session](../01_architecture/modules/game-session.md) (the checks, the spawn, the fixed step). The content format:
[FORMAT §7](../04_assets/FORMAT.md#7-components).

## In short

- `SwarmSystem` decides **where** a swarm gathers (its focus); `CreatureAISystem` decides **how** each member goes there.
- The focus is the leader's target while it walks, else its position. Without a leader it is a new tile every 6–10 s.
- A member more than `spread` plus 0.25 tile from the focus is called: it sets off within 0.4 s, or turns if it walks.
- A swarm walks or flies together: its members land and take off with the leader within 0.4 s. A leaderless one rolls 1
  in 4 each time it goes on.
- Everything stays in the territory, a box of `roam` tiles to each side of the swarm's position.
- A swarm with `battle` fights together: a battle with any of them is one with all, `atOnce` at a time
  ([group battles](../13_group_battle/README.md)). Without it a battle is one against one. The survivors come back
  to the others after it.

## The shipped swarm

`forest_swarm` in viridian_forest, at (8, 3.1875) with `roam` [2, 0.75], so the tiles x 6–10, y 2.4375–3.9375. The Fearow
(levels 6–7, battles on a press) leads four Spearow (levels 2–4, ambush within 1.25 tiles) (D125, D133). They fight
together, three at a time, so a Spearow's ambush brings the Fearow too ([group battles](../13_group_battle/README.md)).

## Add one

1. Place its wild Pokemon in the map (`games/pokemon_rpg/maps/<id>.tmj`), each with a name, without
   `wander.allowedTiles`.
2. Add a point of class `swarms/flock` at the centre of the territory, with the string properties `swarm.members`
   (`["spearow_1", "spearow_2"]`), `swarm.roam` (`[2, 0.75]`) and, for a led one, `swarm.leader`. Keep a flyer's
   territory 0.8 tiles and the height of its largest picture below the top of the map (1 to 2.4 tiles together), or it is drawn over the edge. With the int property
   `swarm.battle.atOnce` they fight together.
3. Run `python games/pokemon_rpg/scripts/import_tiled.py`. A mistake stops the game's start with its path.
