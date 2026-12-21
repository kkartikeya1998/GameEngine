# Trainer battles

A **trainer** here is a Pokemon that leads a team, not a person (D156). You talk to the leader, the screen fades, and you face it
in a field that nobody leaves and nothing enters. It fights first; when it faints, the next of its team comes in. After the last
one, or when you faint, everything is back where it was. A team is content: a new one needs no C++.

| Document | Role |
|---|---|
| [PLAN.md](PLAN.md) | Steps T01–T08: the model, the phases, the risks, the smoke test; how a separate battlefield or several on a side would be added |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D141–D159 (shared log) |

How the code does it now: [game-battle](../01_architecture/modules/game-battle.md) §5.6. The content format:
[FORMAT](../04_assets/FORMAT.md) §6 and §6.1 (`areas`), §7 (`team`), §8.5 (`beaten`) and §8.6 (the leader's script).

## In short

- **The order:** the leader, then its members as listed, one at a time. Only who fights is in the field (D157).
- **The field:** a rectangle in the map. Its edge stops both sides, also a dash or a jump (D142). Nobody can run (D143).
  Wild Pokemon and NPCs in it disappear until the battle is over (D144); props stay, as obstacles.
- **The places:** the sides face each other along the field's longer side, each a quarter of it from its edge, the opponents on the
  leader's side (`BattleVenue::inField`).
- **The screen:** a fade in and out; in a field of up to 8 × 4.5 tiles the camera rests on its middle; "Charmander joins in!" at
  the next one; the list at the bottom right shows the whole team, who waits dimmed.
- **Exp:** each of them gives it as it faints, the leader too, as wild ones do (D153).
- **Won:** the leader is beaten until the game is closed, and its script can ask for it. **Lost:** your HP is full again, and it fights
  again with a whole team, also giving its exp again (D154). The leader has full HP after either.

## The shipped team

`politoed_1` at the left edge of viridian_forest (level 7) leads a Charmander (level 5) and a Bulbasaur (level 6). Its field is the meadow
beside it, where `bulbasaur_2` walks: that one disappears for the battle (D159).

| What | Where |
|---|---|
| The field, the leader's place and level, the team and its levels | `games/pokemon_rpg/maps/viridian_forest.tmj`, then `python games/pokemon_rpg/scripts/import_tiled.py` |
| The lines | `games/pokemon_rpg/assets/interactions/teams/politoed_battle.interaction.json` |
| How long a fade and the wait for the next one take | `battle.fade` and `battle.sendOut` in `games/pokemon_rpg/assets/game.json` |
| The exp | Levels in the map; `baseExp` in `games/pokemon_rpg/assets/species/<id>.species.json`; `experience.scale` in `game.json` for all |
| The look of the field's line | `battleArea` in `game.json`, as for the circle ([group battles](../13_group_battle/README.md#change-the-area)) |

`ShippedContentTests` knows this team: its species, levels, lines and place. Change it there too.

## Make a team

1. **The field.** In Tiled, in the object layer `areas` (add it if the map has none), draw a plain rectangle and give it a name, such as
   `meadow_field`: no class, no properties. At least 3 × 2 tiles; up to 8 × 4.5 the whole of it is in view.
2. **The leader.** In the layer `entities`, a point of class `pokemon/<id>` with a name, beside the field: its collider may touch the field, not
   reach into it. Its custom properties:

   | Property | Type | Value |
   |---|---|---|
   | `wild` | string | `null`: a leader isn't wild |
   | `wander` | string | `null`: it stands in its place |
   | `movement` | string | `{}`: it walks in the battle, at `game.json` `movement.npcSpeed` |
   | `creature.level` | string | `[7, 7]` |
   | `interactable.name` | string | `Politoed`, for the menu if something else is in reach too |
   | `interactable.interaction` | string | `teams/politoed_battle`, its script |
   | `team.field` | string | `meadow_field`, the rectangle's name |
   | `team.members` | string | `[{"species": "charmander", "level": 5}, {"species": "bulbasaur", "level": 6}]`, in the order they come in, without the leader; `"moves"` and `"slotWeights"` are optional |

3. **The script.** Copy `assets/interactions/teams/politoed_battle.interaction.json` and change the lines. Keep `"repeatable": true` and the `if`
   with `"beaten": true`: without them the leader never fights again after a loss, or fights again after a win. It needs no `fled`.
4. Run `python games/pokemon_rpg/scripts/import_tiled.py`. A mistake in the map or the script stops the game's start with its path.

**A good place,** which no check asks for:

- No props in the field: opponents don't walk round them, and could get stuck. One at a starting place moves that side beside it.
- The field's top at least half a tile below the map's top, for a tall Pokemon more: it is drawn above its feet, and its health bar above that.
- The leader out of reach of a swarm or an ambush, or whoever comes to talk is attacked.
- Free ground beside the leader, as that is where the player stands before and after the battle.

## Not there yet

Several at a time (`team.atOnce`), a team for the player, a separate battlefield, flyers in a team (a member walks), prize money, and people. What
is kept open for them: [PLAN.md](PLAN.md), *A separate battlefield, later* and *More than one per side, later*.
