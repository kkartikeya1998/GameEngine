# Battle state plan

Status: **in progress**: all steps done (2026-12-19); the tests of BS07 and the game are still to be run. Progress: [PROGRESS.md](PROGRESS.md). Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md)
D179–D188. Branch: `battle_state`. Commits: `[BattleState BSNN] <summary>`. ⚑ marks a public API change. The general step rules (definition of done,
sizes) are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).

## Goal

While a battle runs, the stack is

```
[GameplayState] [BattleState]                                  the world runs, BattleState has the controls
[GameplayState] [BattleState] [Pause / Inventory / Dialogue]   everything is frozen, as under any overlay
```

- **The world goes on.** `BattleState` lets `GameplayState` update below it.
- **Who isn't in the battle doesn't interfere with it.** A wandering Pokemon leaves the battle's circle and stays out of it until the battle is over.
- **Each state has only the systems it needs.** The battle's don't run in exploration, nor the other way round.
- **The battle's controls, menus and HUD are in one place,** and exploration has no attack keys.
- **A beaten Pokemon may drop an item** (new), which can be picked up in the battle; what lies on the map already can't (BS07).

**Playable first: BS03**, the part a player notices most.

**Unchanged:** the battle's rules, AI, moves and numbers, and its phases but for the `Ending` (BS02b); `BattleDirector`, `IBattleStage` and the venue; which battles have a transition
(only one with a venue: a led team; a wild Pokemon or a flock has none). Content files, but for the drops of BS07.

**Not in this plan,** but easier after it: another transition than the fade to black, a bag of its own for battles, E for something in a battle
(throwing a ball, switching), a dialogue in the middle of a battle, music, the separate battlefield.

## How it came to this

The owner asked for a battle state for three reasons: others shouldn't disturb a battle, a transition for team battles, and systems that belong to
battles only. D146 (2026-12-18) had said no, because such a state would have to run the world itself or share the input with the state below. The
first answer was a state that runs the session and freezes everyone else. The owner chose instead (2026-12-19): **the battle state allows updates on the
gameplay state, so the others don't freeze, but they don't take part or interfere either** (D179, D181).

That settles D146's objection in the simplest way: the world has one ticker, `GameplayState`, and only the controls change hands (D180).

| The owner's reason | What this plan does with it |
|---|---|
| Keep the others out of it | BS03: they leave the circle and stay out. They don't freeze |
| A transition for a team, none in the open world | It is so already (Intro and Outro exist only with a venue, D146, D152). BS06 puts its look into `BattleState` |
| Systems of its own | BS02: every system belongs to the world, to exploration or to the battle, and runs only then (D184). Controls, menus and HUD are the battle's own too |
| No battle during a dialogue | It is so already: a dialogue freezes the session, and one script runs at a time |

## What is there today (checked against the source, 2026-12-19)

**States and the stack**

- `GameplayState` owns the `GameSession`, ticks it, polls every key and draws everything. `PauseState`, `InventoryState`, `DialogueState`, `ChoiceState` and
  `EvolutionState` are pushed over it. All of them block updates below.
- `StateMachine::update` goes from the top down, and asks `blocksUpdateBelow()` **after** a state's `update`. So a state may answer differently
  from frame to frame. No RPG state returns false yet; the engine's tests cover it.
- `pop()` removes whatever is on top when it is applied, at the end of `update`. Nothing can remove a certain state.
- Events are dispatched after `update` and before `render` (`Application::run`, `PokemonGame::onFrameEnd`).

**How a battle starts and ends.** Only a script's `battle` step starts one (`StepHandlers.cpp`). The call comes from one of three places: the event
dispatch (E on a wild Pokemon), `session.tick` (the timer of an `alert`), or a dialogue's end (`DialogueState::finish`). It ends inside `session.tick`, and
**a loss or a flight pushes its dialogue in that same tick**. A map change (F5) ends it in the event dispatch.

**Controls.** `GameplayBindings::makeDefault` holds all keys. Attacks are polled in exploration and dropped by the session. E is polled in a battle and
its request ignored, as a script is running. The aim needs the camera view of the last frame (`GameplayState::lastView_`).

**Who gets in the way of a fight**

| | Today |
|---|---|
| Walking and dashing | **Any solid body blocks,** a wandering Pokemon too: it stops a dash, with no hit (`CollisionQuery::isAreaBlocked`) |
| Projectiles, bursts, cones, an opponent's line of fire | Pass every Pokemon that isn't an enemy: `MovePath::firstObstacle` skips who has an `ElevationComponent` |
| Damage | Only who has a `CombatantComponent` |
| Ambushes, warps, touch triggers | Ignored while a script runs, and unarmed by it. They must go on being tracked, or one fires at the battle's end |
| Items on the ground | **Picked up by walking over them, in a battle too.** No shipped map has one: the potion and the pokeball come from scripts |
| Dropped items | There are none: nothing in the code or the content drops anything |
| In a team's field | Nobody: they are away, and the edge keeps the rest out (D142, D144) |

Every creature has an `ElevationComponent`; the fox (an NPC) and props have none.

**The systems.** One list of 32, all run in every step. Ten have work only in a battle. But four things still happen after one: waves, projectiles, bursts and cones in the air
end (each system ends its abandoned ones), an unreleased cast effect goes, `BattleDirector::update` counts `faintLeft` down, and `MoveEffect` turns the ends into art.
(Since BS02b a battle won or lost leaves nothing behind.) `GameSession::playOutEffects` does nearly the same under a dialogue.

**The HUD.** `GameplayRenderer::render` draws six things of a battle beside the world: area, health bars, aim marker, opponents' list, the send-out line and the
fade. What is drawn is sorted by layer and depth, so it may be submitted from another state.

## The model

### Who does what (D179, D180)

| | `GameplayState` | `BattleState` |
|---|---|---|
| Owns | The session | Nothing of the session |
| Ticks the session | **Always, and only it,** once a frame | Never |
| Controls | When no `BattleState` is open | When open: move, sprint, jump, attacks and the aim |
| Menus | Pause and inventory, when no `BattleState` is open | Pause and inventory, when open |
| Debug keys (F5, F7, F8) | Always | None |
| Its systems (D184) | World and exploration | World and battle |
| Draws | The world, the player's HUD, the level-up line, popups | The battle's HUD, the send-out line, the fade |
| Opens and closes `BattleState` | Yes, by asking `session.battles().isRunning()` | Never itself |

```mermaid
sequenceDiagram
    participant SM as StateMachine::update
    participant B as BattleState
    participant G as GameplayState
    participant S as GameSession
    SM->>B: update: poll the battle's keys
    B->>S: steer(control)
    SM->>G: update (BattleState doesn't block)
    G->>G: no battle any more? remove it. A new one? push it
    G->>S: tick(frameTime)
    G->>G: the same question again
    SM->>SM: apply: push, remove
```

### Invariants

1. **One ticker.** Only `GameplayState` calls `tick`. A second one would run the world twice as fast.
2. **The director is the truth, the stack follows it.** Nothing in the domain knows of `BattleState`; no port, no event. The rules ask
   `BattleDirector`, never the stack.
3. **The stack may be a frame behind.** A battle can begin or end in the event dispatch. So `BattleState` must draw nothing and do no harm
   without a battle, and `GameplayState` must be able to tick with one before `BattleState` is there.
4. **A dialogue pushed as the battle ends stays.** So `BattleState` is taken out with `remove`, never with `pop` (D182).
5. **Opening a menu stops the world in that frame,** as today: `BattleState::blocksUpdateBelow()` returns true in a frame in which it opened one.
6. **Nothing in the tests that tick a `GameSession` directly changes.** The state layer is not needed to run a battle.

### Systems by group (D184)

Every system belongs to one group. The list stays one, in one order, as the order inside a fixed step matters (movement, then attacks, then hits).

| Group | Runs | Systems |
|---|---|---|
| World | Always | `SpatialIndex`, `PlayerIntent`, `PlayerMovement`, `Swarm`, `CreatureAI`, `AIMovement`, `Direction`, `VelocityIntegration`, `ItemPickup`, `Warp`, `TouchDetect`, `ProximityDetect`, `Lifetime`, `ConsumeInputPresses`, `InteractionDirector`, `MovementAnimation`, `FloatingText`, `MoveEffect`, `Animation`, `Camera` |
| Battle | While `BattleDirector::isRunning()` | `BattleAI`, `KeepClear` (new, BS03), `BattleCommands`, `MoveMotion`, `Wave`, `Projectile`, `Burst`, `Cone`, `CastEffect`, `BattleResolve`, `HealthBar` |
| Exploration | While it isn't | `InteractionDetect`, `EvolutionCheck`, `BattleAftermath` (new) |

- The groups are three functions, each adding its own systems, and each system's line says which. The states match them: `GameplayState` is world and exploration, `BattleState` world and battle.
- **The session switches them, by asking the director** (invariant 2), not the states: else a frame in which the stack is behind would run a battle without hits, and no test could fight without a screen.
  It is asked at each system, so the rest of the step in which a battle ends is exploration's.
- `BattleAftermath` stands just before `BattleCommands` and does what is left of a battle: ends what is in the air, drops casts. `playOutEffects` shares its code. Since BS02b there is something only after a flight.
- `Warp`, `TouchDetect` and `ProximityDetect` stay in the world: they must go on tracking where the player stands, or one fires at the battle's end.

### Who isn't in the battle (D181)

They go on living: wander, hop, fly, follow their swarm. But they keep clear of it:

1. **They leave.** `KeepClear`, a battle system after `CreatureAI` and before `AIMovement`, changes the move intent of every wanderer outside the battle: inside the circle it walks straight out; at its edge
   the part of its way that leads in is taken off, so it walks along it. The wander AI isn't changed: it gives up a target it can't reach, as ever. The circle is `BattleDirector::area()`.
2. **Until they are out, they are no obstacle.** The circle goes with the player, who is at least twice as fast as a wanderer, so it will run over some. Bodies of which exactly one belongs to the battle
   (`CombatantComponent` or `ReserveComponent`) and the other is a Pokemon outside it pass through each other, both ways. Fighters still block each other, outsiders too, and props and the fox block
   everyone: the same line projectiles draw already (`ElevationComponent`). The rule is in one place, `CollisionQuery::isAreaBlocked`.

- Who never walks stays: the fox, and a team's leader who stands in the circle of another fight (it can be walked through).
- Nobody gets stuck when the battle ends with two bodies overlapping: a mover may always leave one it overlaps (`isStepBlocked`, `from`).
- In a team's field nothing changes: who stood in it is away, the edge keeps the rest out (D142, D144).

### Items (D185)

`ItemPickup` takes, while a battle runs, only items with a `DroppedComponent`, which a drop gets as it is made. What lies on the map already stays there; one you stand on as the battle ends is picked up then.
Until BS07 there are no drops, so nothing is picked up in a battle.

### The code

```cpp
// engine/state/StateMachine.h (BS01). Queued as push and pop are. Takes `state` off wherever it is in the stack, with
// its onExit; nothing if it isn't there when the operation is applied. The states above stay and aren't told.
void remove(const State *state);

// session/GameSession.h (BS04)
void steer(const ActorIntentComponent &input);  // this frame's controls; presses are kept until a fixed step used them
void tick(const engine::FrameTime &frameTime);  // the world goes on by the last steer
void tick(const engine::FrameTime &frameTime, const ActorIntentComponent &input); // both, as today

// state/GameplayBindings.h (BS04): makeExploration(), makeBattle(), makeDebug() in place of makeDefault()

// state/BattleState.h (BS05)
class BattleState : public engine::IGameState
{
public:
    // The session is GameplayState's, which is below on the stack and so outlives this.
    BattleState(GameContext ctx, GameSession &session, engine::FontHandle font);
    void update(const engine::FrameTime &) override;                          // steer, menus
    void render(engine::RenderSystem &, const engine::FrameTime &) override;  // the battle's HUD (BS06)
    bool blocksUpdateBelow() const override { return openedMenu_; }           // of this frame's update
};

// state/GameplayState (BS05)
engine::IGameState *battle_ = nullptr; // the BattleState it pushed; taken off only by it, so never dangling
void followBattle();                   // pushes or removes BattleState, by session_->battles().isRunning()
```

`BattleState` holds a `GameSession &`. The rule is that overlays get services, never `Registry &`; this is the one exception (D180). It uses only `steer`,
`battles()`, `inventory()`, `player()` and what its renderer reads.

The order in `GameplayState::update`: remember whether `battle_` was open (then `BattleState` has steered this frame); `followBattle()`, before any menu is pushed, so
the menu lands on top; poll its own keys only if it was not open; `tick`; `followBattle()` again.

## The owner's decisions and questions

| | Answer |
|---|---|
| D179 | A battle is a state of its own, above a gameplay state that goes on updating |
| D181 | The others don't freeze, don't take part and don't interfere |

| Q1 → D181 | The others leave the battle's circle and stay outside as long as it lasts |
| Q2 → D185 | In a battle you can pick up what a beaten Pokemon dropped, but not what lies on the map |
| Q3 → D184 | Each state has only the systems it needs |
| D186 | A battle won or lost goes on until its effects are over; nobody moves from the last faint until the next state. A flight ends at once, and the player runs on |

**For BS07,** answered on 2026-12-19 (D187, D188).

| | Question | Answer |
|---|---|---|
| Q4 | What drops, and how often? | A potion at 25 % for every species. A list in the species file, each entry with an item, a quantity and a chance |
| Q5 | Do a team's Pokemon drop too? | Yes: the leader drops what its species does, the others coins, as many as their level, at 50 %. Coins are an item. That a team beaten in part drops again after a loss is all right |
| Q6 | Does a drop stay? | Until picked up or the map changes. Nothing on the map is saved today either |
| | What does an item on the ground look like? | Simple pixel art of its own for each, made by a script; better art may replace it |
| | Does the player see that they got one? | Yes, "+1 Potion" over the player, also for what a script gives |

## Steps

Every step leaves Debug and Release building without warnings. The owner runs the tests and the game.

### BS01: Take a certain state off the stack ⚑ `[S]`

- Engine only: `StateMachine::remove(const State *)`.
- Tests (StateMachine): from the top, from the middle (the one above stays, without `onEnter` or `onExit`); one that isn't there, or null, is nothing; push A, push B, remove A in
  one update leaves B, and so does remove A before push B; a `remove` queued from `onExit`; `clear` drops it.
- Docs: `engine-core.md`.
- No behaviour change.

### BS02: Systems by group `[M]`

- `SessionSchedule`: three functions, a group for each system, the question to the director at each call. No change in the engine: the group is in the function that is added.
- `BattleAftermath`, shared with `playOutEffects`.
- Tests (SessionSchedule): the order test names the new one, and each system's group; without a battle none of the battle's runs, in one none of exploration's; a wave in the air, a cast and `faintLeft` end after a battle;
  a battle that ends in the middle of a step. Tests that put a `CombatantComponent` on by hand without a battle may need a real one.
- Docs: ARCHITECTURE.md §5.3, `game-session.md`.
- Behaviour change: none meant. What is in the air when a battle ends may end one step (1/60 s) later.

### BS02b: The battle ends when its effects do `[M]`

Added by the owner on 2026-12-19 (D186), after BS02.

- `BattlePhase::Ending`, after every `Won` and `Lost`, with or without a venue: `battle.ending` (1.5 s, `game.json`), and longer while a move is in the air, its art plays or a faint is seen.
  Everyone is in the battle still, but it is decided: no walking, no attack, no hit. `BattleEnded`, the script's next step (a dialogue), an evolution and the Outro's fade come after it.
- `Fled` and `Aborted` have none. The player isn't stopped.
- `BattleDirector::faintLeft()` and the delay of `enterOnDone` go: nothing has to wait beside the battle any more.
- A cast cut short by the end vanishes, as it did (`updateCasts`, `decided`).
- Tests: won, lost, fled, a side gone; each kind of effect; a map change; nobody walks until the dialogue; the content key.
- Docs: FORMAT, `game-battle.md`, `game-session.md`, `game-domain.md`, ARCHITECTURE.md.
- **Behaviour change (intended).** `BattleState` (BS05) needs nothing for it, as it follows `isRunning()`.

### BS03: Who isn't in the battle keeps clear of it `[M]`

- One function for "is in a battle" (`CombatantComponent` or `ReserveComponent`) in `ecs/battle/`, used by `CollisionQuery`, and by `SwarmSystem` and `CreatureAISystem`, which each have their own.
- `CollisionQuery::isAreaBlocked`: the rule above. `floorUnder` needs nothing: nobody stands on a Pokemon.
- `KeepClear` (`ecs/npc/`): a pure function, given the circle as a centre and a radius, as ecs may not include the domain's `BattleArea`. Nothing for a venue's field, whose edge does it.
- `ItemPickup` in a battle: only with a `DroppedComponent` (D185).
- Tests. CollisionQuery: each pair (fighter or reserve and outsider, both ways; two fighters; two outsiders; fighter and prop; fighter and an NPC without
  elevation). SessionSchedule or GameSession: a dash passes a wandering Pokemon and hits the opponent behind it; a wanderer walks through a fighter; after a battle that
  ends in an overlap both can walk away; an item on the map is picked up at the end, not before, one with `DroppedComponent` at once; an ambush zone entered in the battle doesn't fire at its end (as today).
- Tests of KeepClear: who is inside walks out, also from the very middle; who is at the edge walks along it and never in; fighters and reserves aren't touched; the circle moves over one: it walks out again; after the battle it wanders as before.
- Docs: `game-ecs.md`, `game-battle.md`.
- **Behaviour change (intended).** Stands alone: it is worth having without the rest.

### BS04: The controls can come from another state ⚑ `[S]`

- `GameSession::steer` and `tick(frameTime)`; the old `tick` is both.
- `GameplayBindings` in three maps. `GameplayState` polls exploration and battle as one until BS05, so nothing changes yet.
- One function for the camera view of a session's camera entity, for `GameplayRenderer` and the aim. It replaces `lastView_` if the aim stays the same: the camera component between two
  ticks is what the last frame was drawn with.
- Tests: GameSession (a press steered in a frame without a fixed step is kept; the last `steer` counts), GameplayBindings (what each map has and hasn't: no attack in
  exploration, no E in a battle).
- No behaviour change.

### BS05: `BattleState` ⚑ `[M]`

- `BattleState` with controls, aim, pause and inventory; `StateFactory::makeBattle`; `GameplayState::followBattle`. The HUD is still drawn by `GameplayRenderer`.
- Log lines in `onEnter` and `onExit`, as the other states have.
- Tests (a new BattleState suite with the `GameContext` of StateStackPresenterTests; battles start through a script, as in GameSessionTests):
  opened when a battle starts from each of the three places; closed when it ends; the world ticks **once** a frame under it; lost: `[Gameplay, Dialogue]` is left,
  with the dialogue open; `onDone` starts the next battle: it stays; a map change closes it; a menu opened in a battle freezes it from that
  frame on, and closing it goes back to `BattleState`; a dialogue over it freezes the battle; `clear` in the middle of a battle.
- Docs: `game-state-ui.md`, `game-battle.md`, `project-overview.md`, ARCHITECTURE.md (§7 lifetimes, the states, §9), `docs/05_battle/ARCHITECTURE.md` §9 (*No battle screen state*).
- Behaviour change: none that can be seen. Attack keys outside a battle and E in one had no effect before; now they aren't even polled.

### BS06: The battle's HUD moves into it `[M]`

- `BattleHudRenderer` (state/): area, health bars, aim marker, opponents' list, send-out line, fade, with the wait for the field (D152). `BattleState` calls it and owns the `SendOutNotice`, which
  is updated by the world's time, so it holds under a pause. `GameplayRenderer` keeps the world and the player's HUD.
- The transition's look is then `BattleState`'s alone: it asks `phase()` and `phaseProgress()`. The timing stays the director's, as the stage changes the world at black.
- Tests: the battle cases of GameplayRenderer move with it; a whole frame of both states draws what it drew before, in the same order; without a battle it draws nothing.
- Docs: as BS05; README: what is where, how to change the transition.
- Behaviour change: none that can be seen. The HUD of a battle that starts with E appears one frame later.

### BS07: Drops ⚑ `[M]`

- Content: `drops` in the species file (Q4), checked at load: a known item, a quantity from 1, a chance above 0 and at most 1. FORMAT §4.
- Who makes them: a service in `domain/` that listens to `OpponentDefeated`, as `ProgressionService` does for exp. The event says the species and whether it was wild, but not where: it needs the position, as the Pokemon is
  gone when the event arrives. The item is spawned from a prefab with its picture, at the place or the nearest free spot, with a `DroppedComponent`.
- Settled with the owner (Q4–Q6): a team drops too, its leader as a wild one, its members coins (`game.json` `teamDrops`, a new item `coin`).
- One prefab per item, `prefabs/items/<item>`, checked at load, and its picture in `textures/items/items.png` (`make_items.py`).
- The "+1 Potion" popup (D188).
- Tests: each load error; who drops what, with which chance and where; picked up in the battle that goes on; a team's in its field; a map change in the same tick; the popup; ShippedContent.
- **Behaviour change (intended).** Random draws are added, so a test with a seed may see others.

BS01, BS02 and BS04 stand alone. BS02b needs BS02. BS03 needs BS02. BS05 needs BS01 and BS04. BS06 needs BS05. BS07 needs BS03.

## Risks

- **The dialogue after a loss** is the case that goes wrong first (invariant 4). Its test comes before the code in BS05.
- **Two states, one session.** A second `tick`, or a `playOutEffects` beside a `tick`, would show as a world that is too fast. BS05 counts the fixed steps.
- **A frame without `BattleState`.** The frame a battle starts in has exploration keys. Harmless, as E is ignored while the script runs, but a test should pin it.
- **Bodies that overlap.** A wild Pokemon may be seen inside a fighter for a moment, drawn by depth as ever, until it has walked out.
- **Nowhere to go.** The maps are 11 × 7 tiles and the circle is 4.4 wide, so one may be caught between it and a corner or a prop. Then it stands there, and is no obstacle.
- **A system in the wrong group** shows only in some moment of a battle. BS02 comes early and alone, so that the older tests guard it.
- **The flock.** A swarm that fights together is wholly in the battle, as fighters and reserves, so its members block each other as before. BS03 mustn't change that.

## Alternatives considered

| Alternative | Why not |
|---|---|
| `BattleState` ticks the session, with systems of its own, and everyone else freezes | Proposed first; the owner wants the world to go on |
| Each state runs its own systems itself | The order inside a fixed step matters (movement, then attacks, then hits). Two lists run one after the other, for all of a frame's steps at once, would break it. Groups in one list give the same separation |
| `BattleState` switches the battle's systems on | It may be a frame behind the battle, and every test of a battle would need the stack |
| An edge around the circle, as a team's field has | Who is inside couldn't move any more, and the circle moves over them |
| `BattleState` closes itself with `pop()` | It would close the dialogue a loss has just opened |
| A port `showBattle`, as for dialogues | The domain would have to know of the screen, and every test of a battle would need a presenter. Asking the director is enough |
| Replace `GameplayState` by `BattleState` | `onExit` destroys the session |
| Bystanders away in the open world too, as in a team's field | They would vanish before your eyes without a fade, and the circle goes with the player |
| Make bystanders not solid | It would also let them walk through props and each other, and has to be undone |

## Smoke test

Run `build-debug\PokemonRPG.exe`:

0. (BS02b) Beat a wild Pokemon with a ranged move: you stand still until the blink and the numbers are over, then the dialogue opens. The same after a loss. Run away: no stop.
1. (Every step) Fight a wild Pokemon, the flock and the Politoed's team; win, lose and flee.
2. (BS03) Fight near a wandering Pokemon: it leaves the circle and stays out. Run after it: you walk through it, and your Tackle goes through it to the opponent. Trees and the fox still stop you.
   (Items on the map can't be tried in the game, as no map has one: tests cover them.)
3. (BS05) Lose a battle: the dialogue opens, closes, and you can walk.
4. (BS05) Pause and open the inventory in a battle, in every phase: all stands still, and goes on after it.
5. (BS05) Keys 1–4 outside a battle do nothing. F5 in a battle: the new map, no battle, you can walk.
6. (BS06) Bars, list, marker, circle and fade are as before; after the battle they are gone.
7. (BS07) Beat wild Pokemon until one drops a potion (25 %): pick it up, also while the rest of the flock still fights: "+1 Potion", and it is in the inventory.
   Beat the Politoed's team: its members leave coins (50 %) in the field, which stay there after the battle.
8. `game.log`: one `BattleState` enter and one exit per battle, no `ERROR`/`FATAL`.
