# Trainer battle plan

Status: **finished**, T01–T08 (the owner asked for T01 on 2026-12-18; the owner's answers of the same day are in the tables below).
How to use it: [README.md](README.md).
Progress: [PROGRESS.md](PROGRESS.md). Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) D141–D159. Branch:
`trainer_battle`. Commits: `[Trainer TNN] <summary>`. ⚑ marks a public API or content format change. The general step
rules (definition of done, sizes) are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).

## Goal

**A "trainer" here is a Pokemon that leads a team, not a person** (the owner, D156): the game has no people, at least for
now. The plan's name, branch and commits keep the word.

You talk to the leader. The screen fades, and you stand on one side of a marked field with the leader on
the other. Nobody leaves the field and nothing comes in. When it faints the next of its team comes in. It ends
when one side has lost; then everything is back where it was.

The battle runs inside the game, in phases. Where it takes place is a part of its own, so a **separate battlefield** (a
map of its own, as in the classic games) can be added later without changing the rules, the AI or the scripts.

**Playable first: T08**, the first led team in the game. Until then no shipped content uses the new parts.

**Unchanged:** every fight in the open world: the same steps, the same random draws, the circle that goes with the
player, no edge, fleeing beyond 6 tiles. Damage, dash, Hurt and turns. The engine.

**Not in this plan:** the separate battlefield itself (only its place is kept), people, leaders that see you from afar, several
Pokemon on the player's side, teams that use items or switch, prize money, teams with two Pokemon in the field at
once. Several on either side must stay possible, though (D158): see *More than one per side, later*.

## The owner's decisions (2026-12-18)

| Decision | Question | Answer |
|---|---|---|
| D141 | Where is it fought? | A fixed rectangle. Fights in the open world keep the circle that follows |
| D142 | What does the edge do? | It stops both sides, and keeps everything else out |
| D143 | Can you run? | No |
| D144 | Who stands in the field when it starts? | Wild Pokemon and NPCs disappear until it ends |
| D145 | Where is the field defined? | A rectangle in the Tiled map, beside the leader |
| D146 | A battle state? | No: phases inside the running game, open to a separate battlefield later |
| D156 | Who is a "trainer"? | A Pokemon with a team, so a kind of group battle. No people in the game for now |
| D157 | Does the leader fight (Q6)? | Yes, and it fights **first**; then its team, in order. (A flock's leader still joins last, D127) |
| D157 | Who is seen (Q7)? | Only the active fighters of both sides are on the field. Who waits its turn isn't there, the leader too |
| D158 | How many at once (Q8)? | One against one for now. 1 against 2, 2 against 2 or any number must stay possible |
| – | The first team (Q5)? | A Politoed (level 7, in no map yet) leads a Charmander (level 5) and a Bulbasaur (level 6), in viridian_forest |

D147–D155 are this plan's proposals.

### Questions for the owner

The plan goes on with the default if you don't mind it. Q5–Q8 are answered (above).

| | Question | Default |
|---|---|---|
| Q1 | Do a team's Pokemon give exp? | Yes, as much as a wild one (D153) |
| Q2 | Can you fight the team again? | After a loss yes, against the full team; after a win no, the leader only talks (D154) |
| Q3 | How do both sides get into the field? | A short fade, both placed; afterwards you are back where you stood (D152) |
| Q4 | Does the list show the Pokemon still to come? | Yes, dimmed, as with the flock. The alternative hides them until they are sent out |

## What is there today (checked against the source, 2026-12-18)

- **The director has no phases.** `start` makes everyone a combatant at once; `finish` releases them, publishes
  `BattleEnded` and calls the script, all in one step. A next opponent joins in the step the last one faints.
- **A party fits the roster** (D136): opponents in joining order, `atOnce` 1. But `start` wants entities that exist and
  have HP, and those in reserve circle the player in the open.
- **A fixed area can be given** (`BattleSetup::area`, G09) and is drawn. It is only drawn: no rule uses it.
- **Every walk and dash asks `INavigationQuery`:** `isBlocked(volume, self)`. It knows who asks.
- **Whatever acts in the world needs a `PositionComponent`:** sprites, shadows, texts, the spatial index, movement,
  presses, touch and proximity triggers, the place a swarm gathers around. Without one an entity isn't there.
- **`World::replaceMap` clears the registry**, so every id dies. But the `Map` is assigned in place: references to it
  stay valid.
- **A battle belongs to a script** (the `battle` step). While one runs, warps, ambushes and evolution wait (D48, D69).
- **A script that isn't repeatable is done once it ends, also after a loss.** A leader needs more than that.
- **Only wild opponents give exp,** and only they are destroyed when beaten.
- **Nothing tells an NPC from a prop:** the fox is a sprite, a collider and an interactable, like the treasure chest.
- **`import_tiled.py` reads points only;** a rectangle is an error. A scene has no areas.

## The model

Three parts, each with one job:

| Part | Layer | Decides |
|---|---|---|
| `BattleDirector` | domain | The rules: who fights, what a hit does, which phase it is, when it ends |
| `BattleVenue` | domain, data | Where: the area, the two places to start from. None: the open world |
| `BattleStage` | session | The world around it: who is there, who stands where, the edge. The only code that changes these for a battle |

The director calls the stage through a port, `IBattleStage` (as `IInteractionPresenter`), and knows nothing of maps,
prefabs or bystanders. The stage knows nothing of hits or turns.

### Phases

```mermaid
stateDiagram-v2
    [*] --> Intro: start, with a venue
    [*] --> Fighting: start, in the open world
    Intro --> Fighting: fade over
    Fighting --> SendOut: an opponent faints, more to come
    SendOut --> Fighting: the next is in the field
    Fighting --> Outro: over, with a venue
    SendOut --> Outro: over
    Outro --> [*]: stage.leave, BattleEnded, the script
    Fighting --> [*]: the open world ends at once
```

| Phase | What happens | What the two sides can do |
|---|---|---|
| Intro | The screen fades out; at black `stage.enter`: bystanders go, both sides take their places, the field is there; it fades in | Nothing |
| Fighting | As today | Everything |
| SendOut | 1 s; then the next one appears at the opponents' place, or the nearest free spot (`FreeSpot`) | The player may walk |
| Outro | Fade out; at black `stage.leave`: everything back; fade in, then the script goes on | Nothing |

Settled in T01: a battle with a venue leaves through the Outro however it ends (also fled, or a side destroyed by other code), except
at a map change. A lost player's HP is back as the Outro begins, not at black, so no map change can carry 0 HP over. "Nothing"
holds for the player too: the `PlayerIntent` stage gives them an empty intent. `area()` is there from `enter` to `leave`.

**Invariants**

1. **The open world is the same battle as before.** Without a venue there is no Intro, SendOut or Outro: not a phase of
   0 s but none, so no step is added or moved.
2. **Nothing is left over.** After `enter` or `makeParty`, `leave` runs (once for a battle; a refused start may call it again, which does nothing more), before `BattleEnded` and before the script's next step, so a
   dialogue never sees a half-restored world. After a map change (`Aborted`) the stage only forgets: the registry is new. `GameSession` tells it as it enters the scene (T06a), the director again at `MapLoaded`.
3. **One writer.** Only the stage hides, brings back or places anyone for a battle.
4. **The area has one source,** `BattleDirector::area()`, as today: the drawing, the edge and anything seen only inside ask it.
5. **The edge knows two kinds.** Who fights may not leave, all others may not enter. Nobody can be stuck on it, as the
   stage places the one kind inside and has hidden the other.

### Being away (D148)

Who disappears isn't destroyed: the stage takes its `PositionComponent` and keeps it in an `AwayComponent`. So it isn't
drawn, hit, moved or triggered, with no check in any system, and keeps its id, HP, level, AI and place in its swarm. To
come back is to get the position back, and then the nearest free spot if someone stands there now. Its triggers start
unarmed (D48), so an ambush needs you to walk away from it first.

The same serves a team: its Pokemon exist from the start, away, and are brought in as they are sent out. The leader itself
stands in the map until `enter` puts it at the opponents' place, as the first to fight. Beaten, it goes away as the others do,
but isn't destroyed; `leave` puts it back where it stood with full HP (D157).

Settled in T02: two things do ask whether someone is there. Who is away can't fight in its swarm (`SwarmQuery::partyOf`), and
its "!" goes with it, while a popup finishes where it was. `comeBack` reads the spatial index as it is, so whoever the stage
moves first (the player) must be re-indexed first. To bring someone in at another place, set `AwayComponent::position` before.

Who disappears: a creature or an `npc` (a new marker component) whose box touches the field and who isn't in the battle.
Props, items and signs stay, and a tree in the field is an obstacle for both sides.

### The code

```cpp
// domain/battle/BattleVenue.h: where a battle takes place when not simply where it began
struct BattleVenue
{
    BattleArea area;           // D141; closed (D142)
    engine::Vec2f playerPlace; // where each side starts, world px
    engine::Vec2f opponentPlace;
    // Later, a separate battlefield: the id of the map it is on. None: the current one.
};

struct BattleSetup
{
    engine::EntityID player;
    std::vector<engine::EntityID> opponents;
    std::size_t atOnce = 1;
    std::optional<BattleVenue> venue; // replaces `area` (G09); none: the open world
    bool canFlee = true;
    bool team = false; // a leader and its team: each gives exp (T06a, D153)
};

// domain/battle/IBattleStage.h: implemented by session/BattleStage
class IBattleStage
{
    // The leader's team in the order sent out, itself first; the others are made, away: start wants opponents
    // that exist and have HP. Those made go with leave; with forget they are gone already. start calls leave too if it refuses
    // (not while the stage holds a running battle: that one's leave does it).
    virtual std::vector<engine::EntityID> makeParty(engine::EntityID leader) = 0;
    virtual void enter(const BattleSetup &setup) = 0;                        // the world makes room
    virtual void bringIn(engine::EntityID opponent, engine::Vec2f place) = 0; // the next one is in the field
    virtual void takeOut(engine::EntityID opponent) = 0;                     // beaten: it leaves the field at once (T06a)
    virtual void leave() = 0;                                                // as it was before enter; may come twice
    virtual void forget() = 0;                                               // the map changed: nothing to restore
};

// BattleDirector
BattlePhase phase() const;   // None, Intro, Fighting, SendOut, Outro
float phaseProgress() const; // 0..1, for the fade
bool atVenue() const;        // from enter to leave: area() is the venue's (T06b)
```

## A separate battlefield, later

Not built here. This is what it would take, to show that nothing in this plan has to be undone:

1. `BattleVenue` gets the id of a battle map (`"battlefield": "fields/grass"` on the leader, or per scene).
2. `World` gets a way to put another `Map` in place **without** clearing the registry. The map is already assigned in
   place, so whoever holds a reference sees the new one.
3. `BattleStage::enter` makes **everything** away but the fighters, instead of only those in the field, puts the battle map
   in and spawns its props. `leave` does the reverse. The spatial index is rebuilt, as after a scene change.
4. The fade is there already. It hides the swap.

Unchanged by it: the director, the phases, the AI, the moves, the edge, the HUD, the scripts, the leader's team. It
would serve open-world fights just as well: it only needs a venue in their setup.

**Rules that keep this possible,** for every step and later change:

- Nothing but `BattleStage` may assume that a battle is on the scene's own map.
- The places come from the venue, never from "where the player stands" or the leader's position.
- Nobody reads the position of something outside the battle while one with a venue runs. (The leader too may be away.)
- What must come back is kept by the stage, not worked out again at the end.
- T01 tests the director with a stand-in stage, so the port stays the only way between them.

## More than one per side, later

Not built here (D158): every led battle is one against one. This is where it stands, and what keeps it open:

| | Today | Still to do for several |
|---|---|---|
| The opponents' side | `BattleSetup::opponents` and `atOnce`: the director fights any number, as against a flock | A number in the content (`team.atOnce`, default 1) |
| The player's side | One: `BattleSetup::player`. The player has no team | A team, who steers the others, whom an opponent attacks, when the side has lost: a plan of its own |
| The edge | `BattleBounds::fighters` is a list and doesn't ask for the side | Nothing |
| The places | One per side. `FreeSpot` finds the next free one beside it | Perhaps a row of places, from the field and the number |

**Rules that keep this possible,** for every step and later change:

- One at a time is the number `atOnce`, never an assumption: no code outside the setup says "the opponent" for the first one.
- The stage handles each side as a list, also where it has one entry today: who is placed, kept inside, restored.
- A place belongs to a side, not to a Pokemon.
- The content key `atOnce` comes with the first team that needs it, not before.

## Content

```jsonc
// The map: a rectangle named "meadow_field" in a new object layer "areas" (Tiled), which becomes in the scene
"areas": { "meadow_field": { "at": [1, 0.5625], "size": [4, 2.25] } }  // tiles: top left corner, size (as shipped, T08)

// The leader: a pokemon on its point in the map, without "wild" and "wander", with its own "creature" (species, level)
// and "movement" in place of "wander": its speed in the battle (T05)
"team": {
  "field": "meadow_field",
  "members": [ { "species": "charmander", "level": 5 },                // in the order sent out, after the leader; "moves" optional
               { "species": "bulbasaur",  "level": 6 } ]
}

// Its script: repeatable, and the new condition "beaten" tells the two visits apart
{ "repeatable": true,
  "steps": [
    { "type": "if", "beaten": true,
      "then": [ { "type": "dialogue", "text": "You two are strong!" } ],
      "else": [
        { "type": "dialogue", "text": "Let's see what you can do!" },
        { "type": "battle",
          "won":  [ { "type": "dialogue", "text": "Well fought!" } ],
          "lost": [ { "type": "dialogue", "text": "Come back when you're ready." } ] } ] } ] }

// game.json, all optional
"battle": { ..., "fade": 0.3, "sendOut": 1 }                         // seconds: one fade, the wait for the next one
```

- **The places** follow from the field: each side starts a quarter of its longer side from the edge, the opponent on the
  leader's side. No keys for them until a field needs it.
- **What the leader says is the script's,** before and after the battle. The battle itself adds one line at the next
  Pokemon, "Charmander joins in!" (the leader has fainted by then, so it doesn't send anyone out), shown like the level-up notice, without stopping the fight.
- A leader's script needs no `fled`: it can't happen.
- **`beaten`** may also be `false`: "not beaten yet" (T07).

Load errors: an area outside the map, less than 3 tiles wide or less than 2 high; two areas with one name (seen by `import_tiled.py` only: the JSON parser keeps the last of two equal keys); a leader that is no `creature`, is `wild`, or is without an
`interactable` or `movement`; a team with an unknown field, without members, an unknown species, one without a form, or a level outside 1–100;
the leader's own box inside its field; `beaten` with another condition, or not true or false; `fade` below 0; `sendOut` not above 0.

Fields up to 8 × 4.5 tiles fit the view. In such a field the camera rests on its middle, so all of it is seen; in a
larger one it follows the player as always.

## Steps

Every step leaves Debug and Release building without warnings. The owner runs the tests and the game.

### T01: Phases, and a port for the stage ⚑ `[M]`

- `BattlePhase`, `phase()`, `phaseProgress()`; `IBattleStage`; `BattleVenue` and `BattleSetup::venue` in place of `area`;
  `canFlee`. The director steps the phases, and calls the stage only with a venue. Outside Fighting no attack, hit or AI turn.
- A stage that does nothing until T06, given by `GameSession`.
- Tests: BattleDirector with a stand-in stage that records its calls: the order of the phases and calls for won, lost and
  a map change; `leave` before `BattleEnded` before `onDone`; no fleeing; a battle without a venue never calls it. All older
  cases pass unchanged.
- No behaviour change.

### T02: Being away ⚑ `[M]`

- `AwayComponent` and `Presence::leave / comeBack` (ecs). The marker component `npc`, on `characters/fox`.
- Check every system that looks an entity up by id for a missing position: swarms, floating texts, the alert mark.
- Tests: one who is away isn't drawn, isn't in the index, doesn't move, blocks nobody, sets nothing off, stays in its
  swarm; it comes back as it was, or beside whoever took its place, with its triggers unarmed.
- No behaviour change.

### T03: The edge `[S]`

- `BattleBounds` (the area and who fights), a member of `GameSession` written by the stage and read by `SessionNavigation::isBlocked`:
  a fighter's box must stay wholly inside, anyone else's wholly outside. Rectangles and circles.
- Tests: BattleBounds; a walk and a dash stop at the edge from inside; a wanderer stops at it from outside; sliding along it;
  nothing changes without bounds.
- No behaviour change: nothing sets bounds yet.

### T04: Areas in a scene ⚑ `[M]`

- `import_tiled.py`: rectangles in the object layer `areas`. `SceneParser`, `Scene::areas`. FORMAT §6, §6.1.
- Tests: SceneParser (good, and each error), `import_tiled.py --check` on the shipped maps.
- No behaviour change: no shipped map has one yet.

### T05: A team and its leader in content ⚑ `[M]`

- `team` (`TeamDef`, `TeamComponent`, on the leader) and its checks: in `SceneParser` against the scene's areas, in
  `SessionContent` against species and forms.
- A party member's parts: the species' form, its creature (level, moves) and a walking speed, from a new template
  `creatures/trained_base`. No `wild`, no `wander`, no `interactable`.
- Tests: GameComponents, SceneParser, SessionContent.
- No behaviour change.

### T06: The stage ⚑ `[L]`, split

- **T06a: enter, send out, leave.** `session/BattleStage`: bystanders away, the party made and brought in one by one, both
  sides placed, the bounds set; all undone in `leave`, the team destroyed but for its leader, who is back with full HP. `setupAgainst` builds a leader's setup: the
  team (`makeParty`), the venue, `atOnce` 1, no fleeing. A beaten one goes away at once. Exp for a team's Pokemon (D153).
  Tests: GameSession, a whole battle: won against two, lost, a map change in the middle, a start that is refused; who was where before and after;
  the player's HP after a win is what is left, after a loss full.
- **T06b: what is seen.** The fade (screen space, over everything), the camera at rest, the line at the next Pokemon;
  `battle.fade`, `battle.sendOut`.
  Tests: GameplayRenderer, the camera stage, ContentManifestLoader.

### T07: Beaten, and fighting again ⚑ `[S]`

- The session remembers beaten leaders by the target's key, across map changes (beside `InteractionFlags`). Set on Won only.
  The `if` condition `beaten`.
- Tests: StepRegistry, InteractionDirector: lost and back for the same battle, won and only the talk.
- Settled (D154): in `InteractionFlags` itself; only a leader counts, not a wild Pokemon or a flock; it counts from the end of
  the Outro, so a map change before that leaves it unbeaten. After a loss the ones beaten before it give their exp again.

### T08: The first team ⚑ `[S]`

- `maps/viridian_forest.tmj`: a Politoed as the leader, its field in the meadow at the top left, where `bulbasaur_2` walks: it
  disappears for the battle (D144). Then `import_tiled.py`. The script `teams/politoed_battle`.
- Docs: a README for this plan, *Make a team*; `game-battle.md`.
- Tests: ShippedContent: the leader, its team and lines; its field in the view, free of props at both places.
- **Behaviour change (intended): the first team battle.** The point to judge levels and field size, all of it content.
- Settled (D159): the field is 4 wide, not 4.25, so the chest beside it isn't in it, and begins a little lower, so the Politoed's health
  bar stays in view. The leader stands left of it, away from the flock. No prop at all stands in the field, not only at the places.

T01, T02 and T04 stand alone. T03 needs T01 (the venue). T05 needs T04. T06 needs T01–T05. T07 needs T05. T08 needs all.

## Risks

- **An entity without a position is new.** Each system skips it today, but code that looks up one certain entity by id may
  not expect it. T02 looks for those before anything relies on it.
- **Phases touch the director's heart.** Invariant 1 and the 80-odd cases of BattleDirector guard the open world. A changed older test
  in T01 is a sign of a mistake, not something to adapt.
- **Small maps.** Both are 11 × 7 tiles, and a field needs open ground. A prop inside is allowed, but not at a starting place.
- **One against one in a closed field can get stuck in a corner:** opponents don't path around props. The 3 s turn limit
  doesn't apply to a single opponent. Judge it in T08; a field without props is the simple cure.

## Alternatives considered

| Alternative | Why not |
|---|---|
| A `BattleState` on the stack | It would have to run the world itself or let it run below and share the input (D50, D146) |
| A scene of its own now | The owner wants it possible, not yet. `replaceMap` clears every entity, so it needs *being away* first in any case |
| Destroy bystanders and spawn them again | They would lose level, HP, AI and their place in a swarm |
| A flag `hidden` that each system checks | Every system, now and later, would have to remember it |
| Walls (solid entities) around the field | They can't tell who may pass, and they show up in every collision query |
| The director hides and places | It would need maps, prefabs and forms: rules and world in one class, and no way to swap the place |
| Walk to the places instead of a fade | Needs scripted walking around obstacles. The fade also serves the separate battlefield |

## Smoke test

Run `build-debug\PokemonRPG.exe`:

1. (Every step) Fight the flock and a wild Pokemon, win and flee: as before.
2. (T08) Talk to the Politoed at the meadow: a fade, you and the Politoed face each other in the field, the wandering Bulbasaur is gone.
3. Walk and dash against every edge: you stay in. So does the opponent.
4. A wild Pokemon from outside doesn't come in.
5. Beat the first: exp at once, a second later the next one appears, with its line.
6. Win: a fade, you stand where you talked, the Bulbasaur is back, the Politoed speaks. Talk again: no battle.
7. Lose instead: your HP is full, and you can try again against the full team.
8. Pause in every phase, and go on.
9. `game.log`: no `ERROR`/`FATAL`.
