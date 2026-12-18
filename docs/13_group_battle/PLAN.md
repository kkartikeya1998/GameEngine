# Group battle plan

Status: **accepted** (owner, 2026-12-18, with the proposals D129, D134, D136–D138).
Progress: [PROGRESS.md](PROGRESS.md). Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) D127–D138. Branch:
`group_battle` (from `main`, `bfd3598`, which now holds the swarm work). Commits: `[Group GNN] <summary>`. ⚑ marks a
public API or content format change. The general step rules (definition of done, sizes) are in
[docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).

## Goal

A wild swarm fights the player together. Any bird's battle brings the others: three fight at a time, one of them
attacks while the others circle, and when one faints the next flies in, the leader last. The screen lists them all
with name, level and HP.

**Playable first: G01–G05.** After G05 the flock of viridian_forest fights as a flock. G06 and G07 add the HUD.

**Unchanged:**

- A battle against one opponent: the same steps, the same random draws, the same end. Only the HUD shows more (G06,
  G07).
- Wild Pokemon without a swarm, and swarms that don't say they fight together.
- Damage, the dash, the dodge, Hurt, the kept press (D99–D108) and the flight heights (D114).
- The engine.

**Not in this plan:** trainer battles (kept possible, see *Trainers later*), several Pokemon on the player's side, moves
that hit several targets, paths around walls, an easier press on the Fearow (it isn't needed any more: a Spearow's
ambush brings it).

## The owner's decisions (2026-12-18)

| Decision | Question | Answer |
|---|---|---|
| D127 | Who joins? | Three at a time: the starter and the nearest. When one faints the next joins, the leader last |
| D128 | What starts it? | Any member's battle, by ambush or press. The Fearow stays press-only |
| D129 | How do they attack? | In turns: one attacks, the others circle |
| D130 | When does it end? | Won when all have fainted. Fled when the nearest bird in the fight is more than 6 tiles away. Survivors keep their damage |
| D131 | When is exp given? | As each one faints |
| D132 | Where does content say it? | On the swarm |
| D133 | Which levels? | Spearow 2–4, Fearow 6–7 |
| D134 | What does the screen show? | A list bottom right: name, level and HP bar of every bird, the waiting ones dimmed; one line for a single opponent. The player's HUD gets an HP bar, always shown |
| D135 | What do the lines say? | Lines of their own for a flock |

Proposed and accepted with the plan: the tuning values in D129, the HUD bars without easing (D134), the shape of the
code (D136), how the waiting birds behave (D137), the commit prefix (D138).

## What is there today (checked against the source, 2026-12-18)

- **The director knows two entities.** `BattleSetup {player, opponent}`, and `start`, `useMove`, `update`, `fled`,
  `finish` and `abort` name them. `BattleStarted` and `BattleEnded` carry both. Nothing in the game subscribes to
  `BattleStarted`; `ProgressionService` is the only subscriber to `BattleEnded`.
- **The first faint is the end.** `apply` (a hit) and `update` (HP changed by other code) both call `finish`, and only
  `finish` destroys a wild opponent. Exp comes from `BattleEnded`, which carries that one's species, level and
  wildness.
- **The rest is per combatant already:** `CombatantComponent` (side, cooldown), `BattleAISystem`, the bars, Hurt, the
  kept press. Hits between creatures of one side are ignored.
- **Bodies block allies too.** A bird's dash that meets another bird turns back without a hit
  (`MoveMotionSystem::isFree`).
- **Every hit interrupts.** Tackle stands 0.35 s before it rushes, and a hit in that time cancels it (D101–D107).
  Against one opponent that is a duel. Against several at once the player can hardly finish a Tackle (*The numbers*).
- **A loss costs nothing.** It restores the player's HP where they stand, and an opponent keeps its damage, so every
  flock falls after enough tries.
- **The swarm waits for a fighting leader:** the focus stays still while the leader is a combatant, and the next
  member leads when it is gone (D121).
- **Battles need a script.** The `battle` step calls `start({actor, target})`. While a script runs, other ambushes are
  ignored and evolution waits (D48, D69).
- **The HUD** shows the player's name, level and exp bar, but no HP. Nothing shows an opponent's name or level.

## The model

A battle has a **roster**: every opponent, in the order they join. The first `atOnce` of them **fight**. The others are
the **reserve**: part of the battle, but not yet in the fight.

```mermaid
flowchart LR
    T["A member's battle step<br/>(ambush or press)"] --> Q["setupAgainst(player, target)<br/>its swarm, if it fights together"]
    Q --> R["Roster, in joining order:<br/>starter, nearest ..., leader"]
    R -->|"first 3"| F["Fighting<br/>Combatant, BattleAI, health bar"]
    R -->|"the rest"| W["Reserve<br/>circles at 2 tiles"]
    W -->|"one faints: the next joins"| F
    F -->|"faints"| D["OpponentDefeated: exp<br/>a wild one is removed"]
    D -->|"nobody left"| E["Won"]
```

**Joining order** (D127): the starter, then the swarm's other members by their distance to the player when the battle
starts, then the leader. If the leader starts it, it is in from the first moment. The order never changes during a
battle, so the list on the screen doesn't jump.

**A reserve** (D137) isn't a combatant. It can't be hit and doesn't attack. It circles the player at 2 tiles, outside
the fight, at its normal flying height (0.75 tile, against 0.1 in the fight), so you can see that it isn't in yet. When
it joins it comes down within about 0.3 s, as an opponent does today (D114). It doesn't wander during the battle.

**Turns** (D129). When more opponents fight than may attack, each is in one of these states:

| State | What it does | Until |
|---|---|---|
| On its turn | What a single opponent does today: flies in, stops in reach, attacks once its cooldown and jitter are over | its move is over, or was cut short by a hit, or 3 s pass without one |
| Lingering | Stands where its attack ended | 1 s has passed: time to answer its attack |
| Circling | Keeps 1.5 tiles from the player and flies around them; turns round when something is in its way | its turn comes |

The turn goes to the one that has waited longest; a tie goes to the earlier one in the roster. While no more opponents
fight than may attack, all have the turn and none lingers or circles. That is exactly today's code path, so one
opponent, or the last bird of a flock, fights as today.

```
 Top view: P player, A on its turn, L lingering, c circling, r reserve

 1. A attacks             2. the turn passes       3. a Spearow faints
       r                        r                        .
    c                        A                        c
          P ← A                  P    L                   P ← A
    c                        c                        c  ← the first r joins
       r                        r                        r
```

**The end** (D130):

| Outcome | When | Then |
|---|---|---|
| Won | no opponent is left, and the last one fainted | the step's `won` list |
| Lost | the player has no HP, and an opponent is left | HP back to max; survivors keep their damage |
| Fled | every *fighting* opponent is more than 6 tiles away (reserves don't count) | survivors keep their damage |
| Aborted | the player is gone, the last opponent was removed by other code, or the map changed | no list |

An opponent removed by other code just leaves the roster, and the next one joins. If the player and the last opponent
are both out of HP in one step, the player wins, as today. Afterwards the survivors fly back to their swarm by its own
rules ([swarm PLAN](../12_swarm/PLAN.md), rule 2).

**Exp** (D131). An opponent's faint is a fact of its own, `OpponentDefeated {player, opponent, species, level, wild}`.
`ProgressionService` grants the exp from it, in the frame of the faint. A level up takes effect in the fight. Evolution
still waits for the end of the battle and its dialogue (D69).

**Invariants**

1. **One opponent is the same battle as before:** a roster of one, always on its turn, no extra random draws.
2. **One writer.** Only `BattleDirector` changes the roster and adds or removes `CombatantComponent`,
   `BattleAIComponent`, `HealthBarComponent` and `ReserveComponent`. Only `BattleAISystem` decides turns and steers
   opponents, and it writes intents, never velocity (D95).
3. **At most `atOnce` fight**, and nobody waits while there is room.
4. **At most `battle.attackers` have the turn** while more than that fight.
5. **Every opponent leaves once:** fainted, released at the end, or gone. `OpponentDefeated` is published once per
   faint, before the entity is destroyed.
6. **The director doesn't know a swarm's rules, nor the swarm a battle's.** The party of a member comes from one pure
   query.

### The code

```cpp
struct BattleSetup
{
    engine::EntityID player;
    std::vector<engine::EntityID> opponents; // in the order they join, the starter first
    std::size_t atOnce = 1;                  // how many of them fight at a time
};

// BattleDirector
BattleSetup setupAgainst(EntityID player, EntityID target) const; // target alone, or its swarm if that fights together
std::span<const Opponent> opponents() const;                      // {id, fighting} in joining order, for the HUD

// ecs/battle/ReserveComponent.h: an opponent of the running battle that hasn't joined yet. Runtime only.
struct ReserveComponent {};
```

- `SwarmQuery::partyOf(registry, member, near)` (ecs/npc, pure) returns the members in joining order and `atOnce`, or
  nothing. It leaves out members without HP.
- The `battle` step's handler becomes `battles().start(battles().setupAgainst(actor, target), onOutcome)`.
- `BattleAIComponent` gains the turn: its place in the order, whether it has the turn and has struck, how long it has
  held it or waited, the linger time left and which way round it circles.
- `useMove` refuses a reserve as it refuses a bystander (`NotInBattle`).

### Alternatives considered

| Alternative | Why not |
|---|---|
| Everyone attacks on its own cooldown (no new AI) | Four to eight seconds to a loss for every play style (*The numbers*) |
| The whole swarm fights, without a reserve | The owner chose a limit |
| Reserves stay ordinary wanderers until they join | They wander through the fight, and a body blocks the player's Tackle |
| Reserves are combatants that may not act | They could be hit while waiting, and every system would have to ask which kind it is |
| A key on the `battle` step | Every bird would need the right script. The swarm already says who belongs together (D132) |
| `BattleEnded` with a list of the defeated | Exp would come only at the end |
| A turn manager in `BattleDirector` | Who attacks next is the opponents' behaviour. The director stays the rules: who is in, what a hit does, when it ends |

### Trainers later

Not planned, but nothing here blocks them. A trainer's party is a roster with `atOnce` 1: the next one joins when one
faints, and exp comes per faint. Such a plan adds its own way to build a `BattleSetup`, a way to spawn a party member
as it joins (here all of them already exist in the world), and what happens to a defeated one that isn't wild (it is
kept, as today).

## Content

```jsonc
// maps/viridian_forest.tmj, the point "forest_swarm": a new int property swarm.battle.atOnce = 3
"swarm": { "leader": "fearow_1", "members": [...], "roam": [2, 0.75],
           "battle": { "atOnce": 3 } }          // left out: its members fight one by one, as today

// game.json, the four new keys all optional
"battle": { "attackBuffer": 0.25, "hurtTime": 0.2,
            "attackers": 1,                     // how many have the turn at a time
            "circle": 1.5, "reserveCircle": 2,  // tiles from the player
            "linger": 1 }                       // s an attacker stands after its turn
```

Load errors: `atOnce` below 1; a swarm with `battle` whose member has no `creature`; `attackers` below 1; `circle`,
`reserveCircle` or `linger` not above 0; `reserveCircle` not above `circle`. `import_tiled.py` needs no change: dotted
properties already nest, and ints are read as they are.

Two new scripts for the flock's birds, with the steps of `wild_ambush` and `wild_battle` and their own lines (D135):

| Outcome | `swarm_ambush`, `swarm_battle` |
|---|---|
| won | "The flock is beaten!" |
| lost | "You ran back to safety..." |
| fled | "You got away from the flock!" |

## The numbers

Simulated with a throwaway script (not in the repository): the game's damage formula, boxes, dash, Hurt, cooldowns and
AI jitter, a Squirtle (levels 5 and 6) or Wartortle (levels 7 and 8) against the flock. Left out: props, the hover
height, the reserves' bodies, sprinting and potions. Three play styles: a **masher** attacks whenever it can, an
**average** player also jumps over half the tells it is free to jump, a **careful** one waits for the tell, jumps and
answers. Read the figures as a comparison between rules, not as a forecast.

**How they attack** (player level 7, today's levels, 3 in the fight, the Fearow last, 100 fights each). Birds beaten
before the first loss, of 5:

| Rule | Masher | Average | Careful | The first try lasts |
|---|---|---|---|---|
| Today, one after another | 3.1 | 3.2 | 5.0 | 8 s (careful: 26 s) |
| **One has the turn (chosen)** | **1.7** | **2.5** | **4.0** | **13–36 s** |
| Two have the turn | 0.6 | 0.6 | 0.3 | 5–10 s |
| All attack | 0.7 | 0.6 | 0.4 | 4–8 s |

More attackers hurt the careful player most: two tells overlap, and one jump (0.55 s) can't clear both.

**Levels** (the chosen rule, 300 fights each). Won on the first try, and birds beaten before the first loss:

| Player | Flock | Masher | Average | Careful |
|---|---|---|---|---|
| Squirtle 5 | today, one by one | 0%, 1.6 | 0%, 1.7 | 68%, 4.5 |
| Squirtle 5 | Spearow 3–5, Fearow 6–8 | 0%, 0.6 | 0%, 1.0 | 26%, 3.4 |
| Squirtle 5 | **Spearow 2–4, Fearow 6–7** | 0%, 1.2 | 0%, 1.9 | 33%, 3.7 |
| Wartortle 7 | today, one by one | 3%, 3.1 | 3%, 3.2 | 98%, 5.0 |
| Wartortle 7 | Spearow 3–5, Fearow 6–8 | 0%, 1.8 | 3%, 2.5 | 53%, 4.0 |
| Wartortle 7 | **Spearow 2–4, Fearow 6–7** | 4%, 3.0 | 13%, 3.5 | 46%, 3.9 |
| Wartortle 8 | **Spearow 2–4, Fearow 6–7** | 19%, 3.9 | 38%, 4.2 | 65%, 4.3 |

- The damage formula takes `2 · level / 5` in whole steps, so damage jumps at levels 5 and 8. Against a level 5
  Squirtle (19 HP) a Spearow hits for 3–4 at level 4 and 6–7 at level 5, a Fearow for 7–9 at level 7 and 10–12 at level
  8. The new ranges stay below both jumps.
- The wild starters of one round trip already bring the player to level 7 (`ShippedContentTests`), so level 7 is the
  case to judge by. At level 5 the flock is too strong for most players, as it is today.
- As the survivors keep their damage, a masher needs about 2.4 tries at level 7 and about 4 at level 5.
- **Lingering matters.** In a first version an attacker went back to its circle as soon as its cooldown ended. It left
  Tackle's range before the answer landed, and the careful player beat almost nothing. Hence 1 s.
- With three in the fight about 1.4 s lie between two tells (1.05 s on average against one opponent): the next bird has
  some 55 px to fly at 60 px/s. Enough to land from a jump and answer.

| Value | Where | Default | Why |
|---|---|---|---|
| `atOnce` | swarm | 3 (shipped) | The owner's choice |
| `attackers` | `game.json` | 1 | See above |
| `circle` | `game.json` | 1.5 tiles | Outside a bird's reach (0.9 tile between the boxes), near enough to take its turn quickly |
| `reserveCircle` | `game.json` | 2 tiles | Outside the fight, and still in view (2.25 tiles above and below the player) |
| `linger` | `game.json` | 1 s | Covers the player's landing (0.73 s after the tell) and the answer |
| A turn is given up after | code | 3 s | A bird that can't reach the player passes the turn on |

## The fixed step

No new stage. `BattleAI` decides the turns first, then steers everyone in the battle, the reserves too.

```
... → Swarm → CreatureAI → BattleAI → AIMovement → BattleCommands → MoveMotion → BattleResolve → ...
```

`BattleCommands` and `BattleResolve` may now remove an opponent while the battle goes on, and let the next one join.
Both already drop destroyed combatants from the spatial index (`afterCombatantsStep`). A joining bird acts from the
next step.

## Steps

### G01: A defeat is its own fact ⚑ `[S]`

- `BattleEvents.h`: `OpponentDefeated {player, opponent, species, level, wild}`, published by the director whenever an
  opponent is out of HP, by a hit or by other code, before a wild one is destroyed. `BattleEnded` becomes
  `{player, outcome}`.
- `ProgressionService` subscribes to `OpponentDefeated` instead of `BattleEnded`.
- Docs: `game-battle.md`, `game-progression.md`, `game-domain.md`, `game-events.md`.
- Tests: BattleDirector (the order Damaged, Fainted, OpponentDefeated, Ended; what it carries; HP lowered by other code
  publishes it too; a tame opponent; none on Lost, Fled, Aborted), ProgressionService (its cases move to the new event).
- No behaviour change.

### G02: Several opponents in the director ⚑ `[M]`

- `BattleSetup` as above, with the roster, `ReserveComponent`, joining after a faint, the outcomes of the table, and
  `opponents()`. `BattleStarted` carries the list. New error `NoOpponent`; `start` checks every opponent and refuses
  without side effects.
- `update`, `useMove` and the end walk the roster. The order inside a step stays: cooldowns and Hurt, defeats, the end
  checks, then the presses, the player first.
- The battle step still passes one opponent, so nothing in the game uses it yet.
- Docs: `game-battle.md`, `game-domain.md`, battle ARCHITECTURE §11, ARCHITECTURE §5.3 and §9.
- Tests: BattleDirector: all existing cases with a list of one, plus: three fight and two wait; a faint lets the next
  join, with its AI's reach; Won only after the last; two faints in one step; a hit by one that just fainted is
  ignored; the player wins a double knock-out only against the last; Fled by the nearest, a near reserve ignored; a
  removed opponent is replaced, the last one removed aborts; survivors keep their HP; the end releases fighters and
  reserves; a reserve can't use a move; a map change clears the roster; each refusal of `start`.
- No behaviour change.

### G03: Taking turns ⚑ `[M]`

- `BattleAISystem`: the turns, lingering and circling, for fighters and reserves. It gets the tuning (in world px) as an
  argument. `game.json` `battle`: the four keys, through `BattleTuning` into `BattleConfig`.
- `CreatureAISystem` skips a reserve as it skips a combatant. `SwarmSystem` keeps the focus while the leader is a
  reserve, and `placeOf` uses a reserve's position.
- Docs: FORMAT `battle`, `game-battle.md`, `game-ecs.md`, `game-core.md`.
- Tests: BattleAISystem (**one opponent: the same intents as before, step for step, for the same seed**; one turn at a
  time; the longest waiting next, ties by the roster; a turn ends with the move, when a hit cuts it short, and after
  3 s; lingering; the circle from inside, outside and on it; turning round when blocked; `attackers` 2; the last one
  left is on its turn at once; a reserve keeps its circle and never attacks), CreatureAISystem and SwarmSystem (a
  reserve), ContentManifestLoader (defaults, set, each bad value), GameSession (three opponents: over 60 s never two in
  a move at once).
- No behaviour change: no shipped battle has more than one opponent yet.

### G04: A swarm that fights together ⚑ `[S]`

- `swarm.battle.atOnce` (`SwarmDef`, `SwarmComponent`), the `creature` check in `SceneParser`, `SwarmQuery::partyOf`,
  `BattleDirector::setupAgainst`, and the battle step's handler.
- Docs: FORMAT §7 and §8.6, `game-battle.md`, `game-ecs.md`.
- Tests: GameComponents (absent, set, below 1), SceneParser (a member without `creature`), SwarmQuery (the order:
  starter, nearest, leader last; the leader starts; after a succession; a member without HP is left out; no swarm; a
  swarm without `battle`), GameSession (a member's script starts the group; without `battle` one opponent, as today).
- No behaviour change: no shipped swarm has the key yet.

### G05: The flock of viridian_forest fights ⚑ `[S]`

- `maps/viridian_forest.tmj`: `swarm.battle.atOnce` 3, Spearow levels 2–4, Fearow 6–7, and the flock's scripts. Then
  `import_tiled.py`. New: `interactions/swarm_ambush` and `interactions/swarm_battle`.
- Docs: `game-battle.md` (the shipped battles), the README of docs/12_swarm, a README for this plan.
- Tests: ShippedContent (the swarm's limit, levels and scripts; the two scripts' steps and lines; `circle` is outside
  every dash's reach and `reserveCircle` inside the view).
- **Behaviour change (intended): the flock fights together.** This is the first playable flock battle, and the point
  to judge the numbers. Every value but the 3 s is content, so tuning needs no C++.

### G06: The player's HP in the HUD ⚑ `[S]`

- `PlayerHudRenderer`: an HP bar between the name and the exp bar, always shown, in the colours of the health bars. It
  shows the real HP without easing, as nothing eases it outside a battle. `game.json` `playerHud.hpBarSize`, 160 × 6.
- Docs: FORMAT `playerHud`, `game-state-ui.md`.
- Tests: PlayerHud (the layout with two bars; the fraction at full, half and no HP; the colours; the level-up notice
  still above the name), ContentManifestLoader.
- Behaviour change (intended): the HUD is one bar taller, also outside battles.

### G07: The opponents' list ⚑ `[M]`

- `OpponentListRenderer` (state/): bottom right, one entry per opponent in joining order, from
  `battles().opponents()`: name, level and HP bar; a reserve's entry dimmed. The last entry is at the bottom, so the
  others stay where they are when the first one leaves. One entry in a battle against one. `game.json` `opponentList`:
  margin, text size (18), bar size, gaps, the dimmed alpha.
- The bars over the heads stay: they tell which bird is which.
- Docs: FORMAT, `game-state-ui.md`, `game-battle.md`.
- Tests: the layout (one and five entries fit 1024 × 576), the order, dimmed or not, nothing without a battle, only the
  bars without a font, ContentManifestLoader.
- Behaviour change (intended): every battle shows its opponents at the bottom right.

### G08: The battle's area ⚑ `[M]` (added 2026-12-18, the owner's wish after G07)

- Engine: `RenderSystem::submitRing`, `IRenderer::drawRing(RingDraw)`.
- `BattleDirector::area()` → `optional<BattleArea>`: the circle around the player and everyone in the battle (D139);
  `BattleArea::contains(point)`. `game.json` `battle.areaMargin`.
- `BattleAreaRenderer` (state/): its line, its fill and the outside, each a colour of `game.json` `battleArea`; the line
  alone by default (D140).
- Docs: FORMAT, `engine-render.md`, `game-battle.md`, `game-state-ui.md`, the README (*Change the circle*).
- Tests: RenderSystem (rings), BattleArea, BattleDirector (`area`), GameplayRenderer (its place in the frame),
  ContentManifestLoader, ShippedContent (the circle is in view).
- Behaviour change (intended): every battle has a circle on the ground.
- **Not in this step:** drops, or anything hidden outside the circle.

### G09: A fixed area, also a rectangle ⚑ `[S]` (added 2026-12-18, the owner's answer to D139)

- `BattleSetup::area`: given, the battle's area stays there; without it the circle goes with the player, as in G08
  (D141). `BattleArea` is a circle or a rectangle (`BattleArea::circle`, `::rectangle`).
- `BattleAreaRenderer` draws a rectangle's line, fill and outside with rects, with the same `battleArea` look.
- Tests: BattleArea, BattleDirector. No behaviour change: no shipped battle gives an area.
- **Not in this step:** a key in content, or an edge that stops anyone. Both belong to the trainer battles' plan.

G02 needs G01, G03 needs G02, G04 needs G03 (without turns a group is too hard), G05 needs G04. G06 stands alone. G07
needs G02 and shares its bar with G06.

## Risks

- **The numbers are a model.** It has no props and no real hands. G05 is the place to check them.
- **Walls, props and corners.** Birds don't path around obstacles. One that is stuck turns round on its circle or passes
  its turn after 3 s, so in a corner the fight should get slower, not broken.
- **Ambushed again at once.** After a loss the player stands among birds that fly home, and can set off the next ambush
  by meeting one. The trigger rule already asks them to be apart first (D48). If it is annoying, a short pause after a
  battle is a small step of its own.
- **Removing an opponent in the middle of a battle** is new. Ids, never pointers, are kept across a faint, and G02's
  tests cover it.
- **A script that isn't repeatable** would be marked done only for the bird that started it. The flock's are repeatable.

## Smoke test

Run `build-debug\PokemonRPG.exe` (PowerShell):

1. (Every step) Fight the Bulbasaur of route_1 and win, and flee from the Charmander: as before.
2. (G05) Walk into a Spearow's ambush in viridian_forest: three birds come down and fight, two circle further out and
   higher up.
3. Only one attacks at a time. Jump at its tell and hit it before it goes back to circling.
4. Beat one: "+N Exp" at once, and the next flies in. The Fearow comes last.
5. Level up during the fight: the HP goes up, and an evolution waits until after the dialogue.
6. Beat all five: "The flock is beaten!".
7. Run away after beating one: "You got away from the flock!", the others fly home, and the next ambush brings the same
   birds with their damage.
8. Lose: your HP is full, and the survivors keep their damage.
9. Press on the Fearow when you can reach it: it is in from the start.
10. Fight in a corner of the map and beside the treasure chest: no bird is stuck for long.
11. (G06) Your HP bar shows outside battles, and a Potion fills it.
12. (G07) The list shows five birds, two dimmed, and shrinks as they faint. Against the Bulbasaur it has one line.
13. (G08) A thin white circle lies on the ground around every battle, goes with you but not with your dash, and is gone
    when the battle ends. The birds are inside it.
14. `game.log`: no `ERROR`/`FATAL`.
