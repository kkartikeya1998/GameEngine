# Wild Pokemon and a team of one's own: plan

Status: agreed (owner, 2026-12-21), running. Progress: [PROGRESS.md](PROGRESS.md). The Pokemon, their data and the list to download: [POKEMON.md](POKEMON.md).
Branch: `wild_pokemon`, from `main`. Commits: `[WildPokemon WPNN] <summary>`. The general step rules are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).

## Goal

1. Each of the five biomes has seven kinds of Pokemon of its own, in four rarities, in place of the dummies.
2. A Pokemon is drawn, and blocks, by its real height: a last stage is clearly larger than a first one.
3. The types and the moves that the new Pokemon need.
4. P throws a Pokeball. It flies in an arc, hits a wild Pokemon, bounces with it inside, and it is caught, always.
5. Who is caught joins the player's team. In a battle the team fights one after the other, as the Politoed's does.

**Not in it:** a chance to break free, other balls, a storage box, several of the team in the field at once, changing Pokemon by hand during a battle, saving the game.

## What the code has already

| Needed | There |
|---|---|
| Sizes | `sprite.scale` scales the picture, the collider, `sortOffset` and the health bar's place together. An evolution puts the new form on, and `FreeSpot` moves a larger box out of a wall. So a size is one number in the generated prefabs |
| New Pokemon | No C++: a folder, `import_pokemon.py`, a species file. New types and moves too, as long as a move uses a motion there is |
| Placing them | `s.wild` and `s.flyer` in the blueprints of the sceneries |
| The ball | The item `pokeball`, its picture and pickups. `DropBounce` bounces by a list of arcs; `FaintEffect` shows a picture of a Pokemon that has left the world |
| A team | Only for opponents. The player is one entity, a Pokemon itself. `PlayerCarryOver` takes its creature, HP, exp and stats from map to map |

## Sizes

A Pokemon's sprites are made for one size of tile, so all bodies are nearly as large: a Charmander's is 0.31 tiles, a Charizard's 0.43, though it is almost three times as tall. The sheets' frame sizes
say nothing about it. The size comes from the species' height instead:

```
body  = clamp(0.5 * height ^ 0.6, 0.28, 1.5)     tiles, height in metres
s     = body / drawn body
scale = s up to 1, above it 1 + tanh(s - 1)      written as sprite.scale; never reaches 2 (D220)
```

- **Drawn body**: the square root of width times height of what is opaque in the first `Idle` frame, averaged over the eight directions. So a long Pokemon isn't made huge for being low, nor one with
  much empty space in its frame.
- **The tanh** (owner): art that is drawn small for its height isn't blown up without end. Dragonair would need 2.52 and gets 1.91. Around 1 it changes nothing, so small Pokemon keep their exact size, and
  a larger one of two alike stays the larger.
- **The power 0.6** keeps the order and shows the difference, but squeezes it: at a true scale an Onix (8.8 m) would be 29 times a Spearow (0.3 m), and either wouldn't fit the view of 8 x 4.5 tiles
  or couldn't be seen. Here it is about five times.
- **The limits**: nothing is smaller than a Spearow is today, or larger than a third of the view's height.
- Pictures stay the owner's files. They are drawn larger with hard edges, as the tiles are (3.2 times).

| | Height | Body now | Then |
|---|---|---|---|
| Bulbasaur, Ivysaur, Venusaur | 0.7, 1.0, 2.0 m | 0.30, 0.32, 0.39 | 0.40, 0.49, 0.68 |
| Aron, Lairon, Aggron | 0.4, 0.9, 2.1 m | 0.28, 0.36, 0.48 | 0.29, 0.47, 0.75 |
| Squirtle, the player | 0.5 m | 0.30 | 0.33 |
| Snorlax, Onix | 2.1, 8.8 m | 0.41, 0.75 | 0.70, 1.32 |

All of them: [POKEMON.md](POKEMON.md#7-sizes). The four numbers are constants in `import_pokemon.py`; changing one and running it again changes every Pokemon.

**What larger bodies break:** in a group battle opponents circle at 1.5 tiles (`battle.circle`) between the middles, which must be out of Tackle's reach (1 tile) between the edges. Two Venusaur need
0.71 of it for their bodies. So WP01 measures this distance from the edges, before WP02 changes the sizes. The reserves' circle (`reserveCircle`, 2 tiles) stays from middle to middle: reserves don't
attack, and the battle's area, which must stay in view, follows from it (D139).

## Throwing and catching

```
P -> aim -> flight (arc) -> hits a wild one -> it turns red and shrinks into the ball -> the ball falls to the ground and bounces -> caught: in the team
                        \-> hits nobody     -> the ball falls to the ground and bounces -> it lies there as an item
```

- **The arc** is a parabola from the thrower's middle to the aim: higher the farther it goes. The aim is the mouse, as for attacks, at most 4 tiles away.
- **One ball at a time**, and one that comes down where nobody can walk lies at the nearest free spot (D227).
- **It hits** the first wild Pokemon whose box, with its height, the ball touches. Trained ones, and the fox, are not wild: the ball falls off them, and bounces on the ground.
- **Decided at the hit.** The Pokemon leaves the world and is in the team in that step; the rest is a picture (as a faint is, D176), so a map change or a dialogue can't lose it.
- **A ball that reaches the ground always bounces**, whether it hit a Pokemon or not (owner). It is the same bounce in every case.
- **The rule for the chance** is one function that says "always" today. A capture rate later changes that function, and the picture.
- **In a battle** the caught one leaves the roster without a defeat: no exp and no drops. If it was the last one, the battle ends as `Caught`.

## The player's team

The player's entity stays the same one, and **changes its Pokemon**: species, form, level, exp, HP and moves, as an evolution does with the species. The others wait as records in a `PartyComponent` on
it. So the camera, the inventory, the input and every system that knows the player go on as they are.

*Alternative:* an entity for each member, as the opponents' teams have. Every place that holds the player's id (the session, the camera, the battle, the scripts) would have to follow it.

## Decisions

In [DECISIONS.md](../02_refactor/DECISIONS.md) too. **Bold**: answered by the owner on 2026-12-21. The others are the session's proposals, in the plan the owner agreed to.

| No. | Question | Proposal | Step |
|---|---|---|---|
| D208 | Sizes by height, with the rule above | Yes | WP02 |
| D209 | Does the distance at which opponents circle count from the edges of the bodies? | Yes, 1.25 tiles in place of 1.5 from middle to middle: the same for two of today's usual bodies. Never farther than the reserves' circle | WP01 |
| **D210** | The four rarities and who lives where | As in [POKEMON.md](POKEMON.md#2-who-lives-where), with the owner's three swaps | WP04 |
| D211 | Where is a rarity written down? | In each blueprint's table of its biome; `make_sceneries.py` stops if the placements don't match. The game doesn't need it yet | WP06 |
| D212 | Do caught or beaten ones come back? | Yes, all, when the map is entered again, as today; the ultra rare too | WP06 |
| **D213** | Does a throw use up a Pokeball? | Yes, one from the inventory; one that misses can be picked up again. 10 at the start, from the fox in `viridian_forest` (D226). Every ball bounces on the ground, hit or miss | WP08, WP09 |
| D214 | Where can one throw? | Everywhere: at Pokemon that walk about and in a battle. Not during a dialogue | WP08, WP10 |
| **D215** | How large is a team? | Six with the one you play. With a full team no ball is thrown, and a line says why; the team screen can release one | WP07, WP11 |
| D216 | The player's entity changes its Pokemon, or an entity for each? | It changes (above) | WP07 |
| D217 | Who gets the exp? | Who fights when the opponent faints | WP12 |
| **D218** | What of those who fainted, after a battle that was won? | They stand up with 1 HP, since nothing can revive yet; the leader leads again. When all fainted, the battle is lost, and all are healed, as the one is today | WP12 |
| D219 | The 25 other stages the owner downloaded: do they live in a biome? | No. The wild ones evolve into them, at the levels in [POKEMON.md](POKEMON.md#evolutions) | WP04a |
| **D220** | Art drawn small for its height (Dragonair) would be blown up to 2.5 times | The scale bends towards 2 with a tanh and never reaches it: `1 + tanh(s - 1)` above 1 | WP02 |

## Steps

Each fits one session with room to spare. S is a few files, M is a system with its tests; there is no L.

### Part 1: sizes

| Step | What | Size |
|---|---|---|
| **WP01** | **The circle from the edges.** `battle.circle` is the room between two bodies, at most up to the reserves' circle. `BattleAISystem`, `GameConfig`, `game.json`, FORMAT. Tests: a large opponent circles farther out than a small one, and never beyond the reserves; the largest bodies stay out of every dash's reach. The details: [PROGRESS.md](PROGRESS.md) | S |
| **WP02** | **Sizes by height.** `height` in the species files (`Species::read`, checked); `import_pokemon.py` measures the body and writes `sprite.scale`; all 70 Pokemon. The scale bends towards 2 (D220), and a box stays high enough after it (`MIN_HEIGHT`: Geodude's scale is below 1). Tests: each stage is taller than the one before, but for Dragonite; no box is wider than a path; every move of a Pokemon reaches past its own body. Look: F7 up to Blastoise, the Fearow's flock, the Politoed's team | M |

### Part 2: the biomes

| Step | What | Size |
|---|---|---|
| **WP03** | **Moves.** Ten moves with their art, added to the species that know them ([POKEMON.md](POKEMON.md#4-species-data)). The types came with WP04a. Tests: each type has a move; opponents can use each | M |
| **WP04a** | **The species data,** brought forward when the owner had the sprites (2026-12-21): a sprite folder without its species fails a test. The nine types and the entries in the six there are, 53 species files with their evolutions, the import. The import script follows an animation that copies another (Zubat's `Hover`, Dragonair's `Idle`) | M |
| **WP04** | **Countryside and swamp: looked at.** Their data is in (WP04a). Each one's size, box and clips beside the player | S |
| **WP05** | **Frozen, cave and volcano: looked at.** The same | S |
| **WP06** | **They live in the biomes.** The table of each biome and its check in `make_sceneries.py`; the 15 maps with four to nine each; an own spot for each ultra rare; the signposts and items stay. `preview_scene.py --check` for the largest body too, as the player may be one. Tests: seven in each biome, in as many maps as their rarity says. Split point: after two biomes | M |

### Part 3: catching

| Step | What | Size |
|---|---|---|
| **WP07** ⚑ | **The team as data.** `PartyComponent` and `PartyService` (`add`, `lead`, `release`, the limit), the only code that changes it; it goes from map to map. Changing the leader changes the player's Pokemon, with `FreeSpot`. Event `PartyChanged`. Debug F9 adds one and F10 changes the leader, to try it before there is a ball | M |
| **WP08** | **The throw.** P in both keymaps, `throwBall` in the actor's intent, `ThrownBallComponent` and `ThrownBallSystem` (pure): the arc, the spin, the shadow, the hit, the bounce on the ground. For now it falls off everyone it hits, and lies there. Uses up a ball; `capture` in `game.json` | M |
| **WP09** | **Catching outside a battle.** `CaptureService`: takes the hit one out of the world and into the team. The picture: red for half a second (D228), into the ball, which falls and bounces as any other, "Caught Mareep!". A member of a flock too: another one leads then | M |
| **WP10** ⚑ | **Catching in a battle.** Who waits in reserve too (D229). `BattleDirector::withdraw`, `BattleOutcome::Caught`, an optional branch `caught` of the step `battle` and its line in the wild scripts. Who waits in reserve joins, as after a faint. A trained one can't be caught | M |

### Part 4: the team

| Step | What | Size |
|---|---|---|
| **WP11** | **The team screen,** on T, like the inventory: picture, name, level and HP of each; make one the leader, change the order, release one (asked first). Closed in a battle. A state with a `UiContext` and `PartyService` | M |
| **WP12** ⚑ | **The team fights.** When the player's Pokemon faints and another can fight, it comes in: a pause (`SendOut`, which so far only a battle in a field has), "Go, Mareep!", the opponents wait. Lost only when nobody is left. Exp and evolution go to the right one. The HUD shows how many are left | M |
| **WP13** | **The whole way.** Played from the start: levels, how many balls lie about, the time a battle takes. `docs/01_architecture`, FORMAT, a README on adding a Pokemon to a biome, the skill's recipes | S |

**Order.** Nothing is needed from the owner any more. Part 3 needs only WP02.

## Risks

| Risk | Then |
|---|---|
| A large Pokemon as the player doesn't fit somewhere a small one does: a path, a doorway, an arrival beside a warp | WP06 checks every map with the largest box. The widest, Dragonair, is 0.66 tiles, and paths are 1 wide |
| Rock and steel take half from Tackle, so the cave is slow for a Squirtle that only tackles | Water Gun and Surf do double damage to rock. WP13 looks at it |
| An evolution waits for the player's entity, and the leader changes before it plays | WP07: a change of leader drops the mark, and the check is made again for whoever leads |
| The ball hits in the step in which a script starts a battle with the same Pokemon | WP09: who is caught is gone before the detection, which runs later in the step. A test for it |
| Tests that name today's dummies and counts (Lava Plume's three users, species without an evolution) | Changed in the step that changes the content, and listed in its commit |

## Smoke test

In addition to [the general one](../02_refactor/PLAN.md#smoke-test), after each part:

1. Sizes: F7 until Blastoise; it is clearly larger than Squirtle was, walks through `route_1`, and stands beside the Politoed without overlapping it.
2. Biomes: F5 through all maps; each has its Pokemon, none stands in a wall or behind a tree; one battle in each.
3. Catching: throw at one that walks, at one in a battle, at the Politoed (falls off it), at nothing: the ball bounces on the ground every time, and one that caught nobody can be picked up. Then with no ball and with a full team.
4. Team: catch two, change the leader, change the map; lose with the first and win with the second; lose with all.
