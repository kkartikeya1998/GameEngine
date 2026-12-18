# Swarm plan

Status: **accepted** (owner, 2026-12-18: D118, D124 and D125 as recommended, D121 changed to "the next bird leads").
Progress: [PROGRESS.md](PROGRESS.md). Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) D118–D126. Branch: `swarm` (from
`main`, `78403bb`). Commits: `[Swarm WNN] <summary>`. ⚑ marks a public API or content format change. The general step
rules (definition of done, sizes) are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).

## Goal

A **swarm** is a group of wild Pokemon that stays together: its members rest near each other and travel together. It
comes in two kinds:

- **Led:** it has a leader. The leader goes where it likes and the others gather around it. The Fearow leads the four
  Spearow of viridian_forest.
- **Leaderless:** nobody leads. The whole group picks its next place and moves there.

When a leader faints, the next member leads.

Any wanderer can be in a swarm, walking or flying. A swarm is content: a new one needs no C++.

**Unchanged:** how an actor moves (intent, `MovementSystem`, locomotion, hover), wild Pokemon outside a swarm (same
rules and same number of random draws), battles (one opponent), the ambush triggers, the engine.

**Not in this plan:** a battle against several members at once (a plan of its own, see
[actor_state *Discovered issues*](../11_actor_state/PROGRESS.md)); swarms that chase or flee from the player; formations.

## The owner's decisions (2026-12-18)

| Decision | Question | Answer |
|---|---|---|
| D118 | Where is a swarm written down? | One map object per swarm that names its leader and members |
| D121 | What happens when the leader faints? | The next bird leads: the next living one in the order of `members` |
| D124 | Do the members land and take off with the leader? | Yes, as the last step (W05) |
| D125 | Does the Fearow move in with the Spearow? | Yes: it leads, so reaching it means passing the Spearow's ambushes |

The others (D119, D120, D122, D123, D126) are proposed defaults the owner can veto.

## What is there today (checked against the source, 2026-12-18)

- **The flock is five separate wanderers.** D117 chose no flocking AI. The four Spearow stay near each other only
  because each has the same ten `wander.allowedTiles` (x 4–8, y 0–1). The Fearow is apart, at (1.5, 2), with no
  restriction, so nothing ties it to them.
- **`CreatureAISystem`** is the only thing that decides where a wanderer goes: idle 2–4 s, then change locomotion (1 in
  4, flyers that can land), hop (1 in 5), or walk to a random tile within 2 tiles of **its own** tile. It writes the
  creature's `ActorIntentComponent` and nothing else (D95), and skips combatants.
- **Walks are short.** A wanderer moves at 60 px/s and a tile is 128 px, so a walk of 2 tiles takes 4.3 s, but a walk
  gives up after 2 s (`MOVING_TIMEOUT`), about 0.94 tile. A group that travels needs more.
- **A pushed-out wanderer can stay out.** With `allowedTiles`, a target is tried 8 times within 2 tiles. A Spearow that
  followed the player further than that in a battle finds no allowed tile and stays where it is.
- **Bodies block.** Creature colliders have no height, so members block each other at any z (D112). They are small: 16 ×
  8 px for a Spearow and 28 × 12 px for a Fearow. A dash also stops at a bystander's body
  (`MoveMotionSystem::isFree`).
- **A fainted wild opponent is destroyed** (`BattleDirector::finish`), and entering a scene clears the registry.
  `EntityID` is generational, so a kept id of a fainted member is seen as dead, never as another entity.
- **Ids across entities** already have a pattern: `SceneSpawner` fills in `InteractableComponent::targetKey` after the
  spawn, and `SceneParser` knows every entity id of the scene.

## The model

A swarm decides **where** its members gather. The wander AI still decides **how** each one goes there (D119).

```mermaid
flowchart LR
    M["Map object 'forest_swarm'<br/>swarm: leader, members,<br/>spread, spacing, roam"]
    M -->|"SceneSpawner resolves the ids"| S
    subgraph ecs["ecs/npc"]
        S["SwarmComponent<br/>(on the swarm's own entity)<br/>leader, members, focus, rest"]
        SM["SwarmMemberComponent<br/>(on each bird)<br/>swarm: EntityID"]
        SS["SwarmSystem<br/>(new stage, before CreatureAI)"]
        CA["CreatureAISystem"]
    end
    SS -->|"writes focus"| S
    S -->|"read through swarm id"| CA
    SM --> CA
    CA -->|"move, jump, locomotion"| I["ActorIntentComponent"]
    I --> MS["MovementSystem<br/>(unchanged)"]
```

- **The focus** is the point the swarm gathers around (D120). It is the only thing `SwarmSystem` decides.

  | Swarm | Focus |
  |---|---|
  | Led, leader walking | the leader's target, so the others set off with it instead of trailing behind |
  | Led, leader standing | the leader's position |
  | Led, leader in a battle | stays where it was when the battle began |
  | Led, leader fainted | the next member's, by the rows above: it leads from that step on (D121) |
  | Leaderless | a random tile within 2 tiles of the last focus, inside the territory, every 6–10 s |

- **The territory** is a box around the swarm object's position: `roam` tiles to each side. Every target of every
  member, the leader's too, is inside it, and so is the focus, so a leader that strays doesn't pull the others out. It
  replaces the copied `allowedTiles`: a swarm's creature that has them is a load error. A leader outside it is called
  back, as a member is (rule 2).
- **A member** has its place (its target while it walks, else its position) and follows three rules:
  1. *Near the focus* (within `spread`, plus 0.25 tile of slack): it behaves as a wanderer does today, but its walks go
     to a random point within `spread` of the focus.
  2. *Called*, when its place is further than that: it sets off within 0.4 s (a random delay, so they don't all start in
     one step) without rolling for a hop or a landing. If it is already walking, it turns to a new point at once.
  3. *Spacing:* a new point is at least `spacing` from every other member's place. After 8 tries it takes the one with
     the most room.

```
 Led swarm, top view (F Fearow, s Spearow, x the leader's target, . territory)

 1. at rest             2. F picks x, the others     3. together again
                           are called within 0.4 s
 .............          .............                .............
 . s  s      .          . s→ s→     .                .      s  s .
 .  F        .          .  F ───→ x .                .        F  .
 . s  s      .          . s→ s→     .                .      s  s .
 .............          .............                .............
```

**Invariants**

1. **One writer.** Only `SwarmSystem` writes `SwarmComponent`'s runtime state, only `CreatureAISystem` writes a
   member's `WanderAIComponent` and intent. The swarm never touches velocity, position or locomotion.
2. **At most one leader**, by construction: the swarm names it, members don't claim it. A led swarm has a
   leader as long as it has a member.
3. **Ids, not pointers.** Members are `EntityID`s checked with `alive` each step. A dead one is dropped.
4. **A combatant belongs to its battle.** It keeps its place in the swarm but isn't steered by it. Afterwards it is far
   from the focus, so rule 2 brings it back.
5. **No draw for others.** A wanderer without a swarm draws exactly the random numbers it draws today.

### Alternatives considered

| Alternative | Why not |
|---|---|
| Boids: cohesion, separation and alignment forces each step | Needs constant motion and tuning against the idle/walk cycle, hops, landings and tile collision. Five birds that rest and travel don't need it. `SwarmSystem` is where it would go if a large swarm ever does |
| `swarm: {id, leader}` on each member | No new map object, but two members can both claim to lead, and the tuning and the shared focus have no home (D118) |
| Only the leader matters: followers pick targets near it (D117's alternative) | No leaderless swarm, and nothing keeps the list the next leader comes from |
| Followers chase the leader's position | They trail behind it. Its target is already known |

## Content

```jsonc
// prefabs/swarms/flock.prefab.json: a template, like triggers/warp
{ "template": true, "components": { "swarm": {} } }

// placed in the scene (generated from a Tiled point of class "swarms/flock")
{ "id": "forest_swarm", "prefab": "swarms/flock", "at": [8, 2.75],
  "components": { "swarm": {
    "leader": "fearow_1",                                              // left out: leaderless
    "members": ["spearow_1", "spearow_2", "spearow_3", "spearow_4"],   // without the leader
    "roam": [2, 0.75]                                                  // tiles to each side of "at"
    // "spread": 1, "spacing": 0.6                                     // tiles, the defaults
  } } }
```

`import_tiled.py` needs no change: it already reads a list written as a string property, as `wander.allowedTiles` is.

Load errors, each with its path: an id that isn't in the scene, a member without `wander`, an id listed twice or in two
swarms, fewer than two creatures in all, `roam`, `spread` or `spacing` not above 0, `spacing` above `spread`, a
territory that leaves the scene.

### The numbers (D122, D123)

| Value | Default | Why |
|---|---|---|
| `spread` | 1 tile | Keeps the group in view as one; room for five birds |
| `spacing` | 0.6 tile | About 77 px, wider than a Spearow's 48 px frame |
| Slack | 0.25 tile | So a member at the edge isn't called back and forth |
| Delay when called | 0–0.4 s | At 60 px/s the last one is at most 0.19 tile behind |
| Leaderless rest | 6–10 s | Time for most walks. One from the far side can be 4.8 tiles (10 s): the focus moves up to 2.8, and the member may be 1 tile from the old one and go 1 beyond the new one. If the focus moves on first, the member turns in flight |
| A swarm walk gives up after | `distance / speed × 1.5 + 0.5` s | Lets a 2-tile walk finish; other wanderers keep 2 s |

Members don't sprint to catch up: everyone moves at 60 px/s and the leader rests for 2–4 s between walks. After the
longest chase in a battle (`fleeDistance`, 6 tiles) a member is back in about 13 s.

**Checked in a simulation** of these rules (a throwaway script, not in the repository; 12 seeds of 10 minutes, the
territory above, no body collisions):

| | Today's four Spearow | Led | Leaderless |
|---|---|---|---|
| Mean distance from the group's centre | 0.85 tile | 0.51 | 0.52 |
| The same, 95th percentile | 1.32 tiles | 0.65 | 0.69 |
| The group's centre travels, per minute | 7.3 tiles | 10.6 | 10.2 |
| Time with two birds closer than 0.35 tile, both at rest | 16% | 1–4% | under 1% |
| The same at any moment, flying past included | 37% | 46% | 26% |

So the group is clearly tighter, travels more and rests without overlapping. Birds still pass close to each other in the
air, in a led swarm more than today, as the leader crosses the group it sets off from. Real bodies block each other, which the simulation leaves out: watch for birds that get stuck (smoke test 2).

## The fixed step

One new stage, `Swarm`. Nothing else moves.

```
SpatialIndex → PlayerIntent → PlayerMovement → Swarm (new) → CreatureAI → BattleAI → AIMovement → ...
```

It runs before `CreatureAI` so members act on this step's focus. The leader picks its target in `CreatureAI`, so the
others hear of it one step later (17 ms).

## Steps

### W01: A swarm in content ⚑ `[M]`

- `ecs/npc/SwarmComponent.h`: `SwarmComponent { EntityID leader; std::vector<EntityID> members; float spread, spacing;
  Vec2f roam; Vec2f focus; }` (world px; the leaderless rest timer comes with W03) and `SwarmMemberComponent { EntityID swarm; }`.
- `GameComponents`: `SwarmDef` with parse, check and spawn. Tiles become world px with `assets().tileSize()`, as
  `interactable.radius` does.
- `SceneParser`: the checks that need the whole scene (ids, `wander`, duplicates, the territory).
- `SceneSpawner`: after every entity exists, fills in the ids, gives the leader and members a `SwarmMemberComponent`,
  and sets the focus to the leader's position or the swarm's own.
- `prefabs/swarms/flock.prefab.json`. No scene uses it yet.
- Docs: FORMAT §7 (`swarm`), `game-ecs.md`, `game-session.md`.
- Tests: GameComponents (defaults, each bad value), SceneParser (each scene error), SceneSpawner (ids resolved, also
  when the swarm is placed before its members; leaderless).
- No behaviour change.

### W02: A led swarm `[M]`

- `ecs/npc/SwarmSystem.h/.cpp`: `update(Registry &)` (W03 adds the random source and the time): drops dead members, passes
  the lead to the next living member if the leader is dead (D121), then sets the focus from the leader. The `Swarm` stage in `SessionSchedule`.
- `CreatureAISystem`: a member picks points around the focus (rules 1–3); the leader picks tiles as today, but inside
  the territory, and heads back when it is outside. `WanderAIComponent` gets the time its walk gives up after (2 s
  unless in a swarm).
- Docs: `game-ecs.md`, `game-session.md`, ARCHITECTURE §5.3.
- Tests: SwarmSystem (the focus for a walking, standing and fighting leader; a dead member dropped; the leader
  destroyed, also mid-walk: the next living member leads, down to the last one), CreatureAISystem
  (called: sets off within 0.4 s, no hop; turns when the focus moves; spacing; stays in the territory; from outside it
  comes back; a leader outside too; a combatant left alone; **a wanderer without a swarm takes the same path as before
  for the same seed**), SessionSchedule (the stage order), and over 60 s of steps every member ends within
  `spread` + slack of the focus.

### W03: A leaderless swarm `[S]`

- `SwarmSystem`: the rest timer and the next focus, for a swarm whose map object names no leader. `update` gets the
  config, the random source and the time. The first rest is drawn before the focus moves. The next tile is picked as the
  leader's targets are (`tileInTerritory`, shared with `CreatureAISystem`), so it can be the same tile again.
- Tests: the focus moves every 6–10 s and stays in the territory; the same seed gives the same places; members
  head for each new focus, also in flight, and all arrive once it rests for long enough; the last member left alone
  still wanders; an empty or a led swarm draws no random numbers.

### W04: The swarm of viridian_forest ⚑ `[S]`

- `maps/viridian_forest.tmj`: the `forest_swarm` point as above; the Spearow lose `wander.allowedTiles`; the Fearow
  moves from (1.5, 2) to (7.75, 2.75) and leads (D125). Then `import_tiled.py`.
- The territory is x 6–10, y 2–3.5. A hovering Fearow is drawn up to 1.9 tiles above its position (its frame and
  `flight.height`), so nothing higher up fits in the map; the first one, x 4–9, y 0.5–2, was too high (found in the
  game). It starts right of the treasure chest at (5.5, 2.4), which would block the birds. Its lowest edge plus the
  1.25-tile ambush ends at y 4.75, so the arrival at (5.5, 6.25) stays safe.
- Docs: `game-battle.md` (the shipped battles), this plan's README, the project README if it names the flock.
- Tests: ShippedContent: the scene spawns 14 entities, not 13; the Fearow leads the four; the test of M07d that expects
  the Spearow's tiles and a Fearow apart is rewritten; everyone starts inside the territory.
- Behaviour change (intended): the birds move as one group, and the Fearow is among the Spearow.

### W05: Landing and taking off together `[S]`

- Before it each flyer rolled for itself, so a swarm was a mix of flying and walking birds. With this step only the
  leader rolls. `SwarmSystem` writes how the swarm travels (`SwarmComponent::mode`): as its leader, on foot once that
  lands. In a leaderless swarm it rolls once when the focus changes, if a member can both walk and fly.
- A member that can asks for that mode within 0.4 s, not only when its idle ends (up to 4 s later). It takes off where
  it is, also as it walks. A called member lands only after it has arrived, so it comes back flying.
- Refused as today where a walker can't stand (water); the member asks again.
- Tests: members follow a landing and a take-off; a member that can't fly stays on foot; over water it stays up; a
  wanderer without a swarm still rolls for itself.

W02 needs W01. W03 needs W02. W04 needs W02 and W03. W05 needs W04, so you can judge the flock first.

## Risks

- **More birds around a fight.** Members near a battle can block the opponent's walk or a dash (bodies block, see
  above), and their ambushes follow one after another, as today. If the smoke test shows it, the fix is small: members
  keep clear of a running battle (the swarm's focus moves away from it). Not built ahead of need (D126).
- **Reaching the Fearow** now means walking through up to four ambush zones. That is the point of D125, but it makes
  the Fearow harder to fight. If it is too hard, only some Spearow ambush (a content change).
- **The same seed, another forest.** A swarm draws random numbers, so in viridian_forest the other wild Pokemon make
  other random choices than before. Scenes without a swarm don't change.

## Smoke test

Run `build-debug\PokemonRPG.exe` (PowerShell) and go to viridian_forest:

1. The five birds stay together. When the Fearow flies off, the Spearow set off with it within half a second.
2. Watch for a minute: at rest no two birds sit on top of each other, and none hangs at an edge or behind another.
3. Let a Spearow ambush you, lead it a few tiles away and flee: it flies back to the others.
4. Beat a Spearow: the rest carry on.
5. Fight the Fearow: the Spearow stay around the place where it began. Beat it: `spearow_1` leads
   and the others follow it.
6. Leave and come back: the swarm is complete again.
7. The Bulbasaur and Charmander of both maps wander as before.
8. (W05) The Fearow lands: the Spearow land around it, and take off with it.
9. `game.log`: no `ERROR`/`FATAL`.
