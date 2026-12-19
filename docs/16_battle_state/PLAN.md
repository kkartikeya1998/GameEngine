# Battle state plan

Status: **planned** (2026-12-19), no step begun. Progress: [PROGRESS.md](PROGRESS.md). Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md)
D179–D183. Branch: `battle_state`. Commits: `[BattleState BSNN] <summary>`. ⚑ marks a public API change. The general step rules (definition of done,
sizes) are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).

## Goal

While a battle runs, the stack is

```
[GameplayState] [BattleState]                                  the world runs, BattleState has the controls
[GameplayState] [BattleState] [Pause / Inventory / Dialogue]   everything is frozen, as under any overlay
```

- **The world goes on.** `BattleState` lets `GameplayState` update below it.
- **Who isn't in the battle doesn't interfere with it.** A wandering Pokemon walks through the fight without stopping a walk or a dash.
- **The battle's controls, menus and HUD are in one place,** and exploration has no attack keys.

**Playable first: BS02**, the part a player notices most.

**Unchanged:** the battle's rules, phases, AI, moves and numbers; `BattleDirector`, `IBattleStage` and the venue; which battles have a transition
(only one with a venue: a led team; a wild Pokemon or a flock has none); content files.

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
| Keep the others out of it | BS02: bodies pass through each other. They don't freeze |
| A transition for a team, none in the open world | It is so already (Intro and Outro exist only with a venue, D146, D152). BS05 puts its look into `BattleState` |
| Systems of its own | The world runs on under a battle, so there is one list of systems (Q3). Controls, menus and HUD are the battle's own |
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
| Items on the ground | **Picked up by walking over them, in a battle too** |
| In a team's field | Nobody: they are away, and the edge keeps the rest out (D142, D144) |

Every creature has an `ElevationComponent`; the fox (an NPC) and props have none.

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

### Who isn't in the battle (D181)

They go on as always: wander, hop, fly, follow their swarm. **Bodies** of which exactly one belongs to the battle (`CombatantComponent` or `ReserveComponent`) and the
other is a Pokemon outside it pass through each other, both ways. Fighters still block each other, outsiders too, and props and the fox block everyone:
the same line projectiles draw already (`ElevationComponent`).

- The rule is in one place, `CollisionQuery::isAreaBlocked`, which every walk, dash and free spot asks.
- Nobody gets stuck when the battle ends with two bodies overlapping: a mover may always leave one it overlaps (`isStepBlocked`, `from`).
- In a team's field nothing changes.

### The code

```cpp
// engine/state/StateMachine.h (BS01). Queued as push and pop are. Takes `state` off wherever it is in the stack, with
// its onExit; nothing if it isn't there when the operation is applied. The states above stay and aren't told.
void remove(const State *state);

// session/GameSession.h (BS03)
void steer(const ActorIntentComponent &input);  // this frame's controls; presses are kept until a fixed step used them
void tick(const engine::FrameTime &frameTime);  // the world goes on by the last steer
void tick(const engine::FrameTime &frameTime, const ActorIntentComponent &input); // both, as today

// state/GameplayBindings.h (BS03): makeExploration(), makeBattle(), makeDebug() in place of makeDefault()

// state/BattleState.h (BS04)
class BattleState : public engine::IGameState
{
public:
    // The session is GameplayState's, which is below on the stack and so outlives this.
    BattleState(GameContext ctx, GameSession &session, engine::FontHandle font);
    void update(const engine::FrameTime &) override;                          // steer, menus
    void render(engine::RenderSystem &, const engine::FrameTime &) override;  // the battle's HUD (BS05)
    bool blocksUpdateBelow() const override { return openedMenu_; }           // of this frame's update
};

// state/GameplayState (BS04)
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

The plan goes on with the default if you don't mind it.

| | Question | Default |
|---|---|---|
| Q1 | How do the others not interfere? | They and the fighters walk through each other. The alternative: they also walk out of the battle's circle and stay out. It looks tidier, but is a new behaviour in the wander AI, and the circle goes with the player |
| Q2 | Can you pick up items during a battle? | No; one you stand on as it ends is picked up then. Today you can |
| Q3 | A list of systems for battles only? | No. The world runs on under a battle, so both need nearly all of them, in one order. The battle's own already find nothing to do without one, and some must still run after it, for waves in the air and the faint |

## Steps

Every step leaves Debug and Release building without warnings. The owner runs the tests and the game.

### BS01: Take a certain state off the stack ⚑ `[S]`

- Engine only: `StateMachine::remove(const State *)`.
- Tests (StateMachine): from the top, from the middle (the one above stays, without `onEnter` or `onExit`); one that isn't there, or null, is nothing; push A, push B, remove A in
  one update leaves B, and so does remove A before push B; a `remove` queued from `onExit`; `clear` drops it.
- Docs: `engine-core.md`.
- No behaviour change.

### BS02: Who isn't in the battle doesn't get in its way `[M]`

- One function for "is in a battle" (`CombatantComponent` or `ReserveComponent`) in `ecs/battle/`, used by `CollisionQuery`, and by `SwarmSystem` and `CreatureAISystem`, which each have their own.
- `CollisionQuery::isAreaBlocked`: the rule above. `floorUnder` needs nothing: nobody stands on a Pokemon.
- The `ItemPickup` stage does nothing while a battle runs (Q2).
- Tests. CollisionQuery: each pair (fighter or reserve and outsider, both ways; two fighters; two outsiders; fighter and prop; fighter and an NPC without
  elevation). SessionSchedule or GameSession: a dash passes a wandering Pokemon and hits the opponent behind it; a wanderer walks through a fighter; after a battle that
  ends in an overlap both can walk away; an item is picked up at the end, not before; an ambush zone entered in the battle doesn't fire at its end (as today).
- Docs: `game-ecs.md`, `game-battle.md`.
- **Behaviour change (intended).** Stands alone: it is worth having without the rest.

### BS03: The controls can come from another state ⚑ `[S]`

- `GameSession::steer` and `tick(frameTime)`; the old `tick` is both.
- `GameplayBindings` in three maps. `GameplayState` polls exploration and battle as one until BS04, so nothing changes yet.
- One function for the camera view of a session's camera entity, for `GameplayRenderer` and the aim. It replaces `lastView_` if the aim stays the same: the camera component between two
  ticks is what the last frame was drawn with.
- Tests: GameSession (a press steered in a frame without a fixed step is kept; the last `steer` counts), GameplayBindings (what each map has and hasn't: no attack in
  exploration, no E in a battle).
- No behaviour change.

### BS04: `BattleState` ⚑ `[M]`

- `BattleState` with controls, aim, pause and inventory; `StateFactory::makeBattle`; `GameplayState::followBattle`. The HUD is still drawn by `GameplayRenderer`.
- Log lines in `onEnter` and `onExit`, as the other states have.
- Tests (a new BattleState suite with the `GameContext` of StateStackPresenterTests; battles start through a script, as in GameSessionTests):
  opened when a battle starts from each of the three places; closed when it ends; the world ticks **once** a frame under it; lost: `[Gameplay, Dialogue]` is left,
  with the dialogue open; `onDone` starts the next battle: it stays; a map change closes it; a menu opened in a battle freezes it from that
  frame on, and closing it goes back to `BattleState`; a dialogue over it freezes the battle; `clear` in the middle of a battle.
- Docs: `game-state-ui.md`, `game-battle.md`, `project-overview.md`, ARCHITECTURE.md (§7 lifetimes, the states, §9), `docs/05_battle/ARCHITECTURE.md` §9 (*No battle screen state*).
- Behaviour change: none that can be seen. Attack keys outside a battle and E in one had no effect before; now they aren't even polled.

### BS05: The battle's HUD moves into it `[M]`

- `BattleHudRenderer` (state/): area, health bars, aim marker, opponents' list, send-out line, fade, with the wait for the field (D152). `BattleState` calls it and owns the `SendOutNotice`, which
  is updated by the world's time, so it holds under a pause. `GameplayRenderer` keeps the world and the player's HUD.
- The transition's look is then `BattleState`'s alone: it asks `phase()` and `phaseProgress()`. The timing stays the director's, as the stage changes the world at black.
- Tests: the battle cases of GameplayRenderer move with it; a whole frame of both states draws what it drew before, in the same order; without a battle it draws nothing.
- Docs: as BS04; README: what is where, how to change the transition.
- Behaviour change: none that can be seen. The HUD of a battle that starts with E appears one frame later.

BS01, BS02 and BS03 stand alone. BS04 needs BS01 and BS03. BS05 needs BS04.

## Risks

- **The dialogue after a loss** is the case that goes wrong first (invariant 4). Its test comes before the code in BS04.
- **Two states, one session.** A second `tick`, or a `playOutEffects` beside a `tick`, would show as a world that is too fast. BS04 counts the fixed steps.
- **A frame without `BattleState`.** The frame a battle starts in has exploration keys. Harmless, as E is ignored while the script runs, but a test should pin it.
- **Bodies that overlap.** A wild Pokemon may be seen inside a fighter, drawn by depth as ever. If it looks bad, Q1's alternative is the cure.
- **The flock.** A swarm that fights together is wholly in the battle, as fighters and reserves, so its members block each other as before. BS02 mustn't change that.

## Alternatives considered

| Alternative | Why not |
|---|---|
| `BattleState` ticks the session, with systems of its own, and everyone else freezes | Proposed first; the owner wants the world to go on |
| Both tick: the battle's systems in one, the world's in the other | The order inside a fixed step matters (movement, then attacks, then hits). Two lists run one after the other, for all of a frame's steps at once, would break it |
| `BattleState` closes itself with `pop()` | It would close the dialogue a loss has just opened |
| A port `showBattle`, as for dialogues | The domain would have to know of the screen, and every test of a battle would need a presenter. Asking the director is enough |
| Replace `GameplayState` by `BattleState` | `onExit` destroys the session |
| Bystanders away in the open world too, as in a team's field | They would vanish before your eyes without a fade, and the circle goes with the player |
| Make bystanders not solid | It would also let them walk through props and each other, and has to be undone |

## Smoke test

Run `build-debug\PokemonRPG.exe`:

1. (Every step) Fight a wild Pokemon, the flock and the Politoed's team; win, lose and flee.
2. (BS02) Fight near a wandering Pokemon: it goes on walking, walks through you, and your Tackle goes through it to the opponent. Trees and the fox still stop you. Walk over an
   item in a battle: it stays until the battle is over.
3. (BS04) Lose a battle: the dialogue opens, closes, and you can walk.
4. (BS04) Pause and open the inventory in a battle, in every phase: all stands still, and goes on after it.
5. (BS04) Keys 1–4 outside a battle do nothing. F5 in a battle: the new map, no battle, you can walk.
6. (BS05) Bars, list, marker, circle and fade are as before; after the battle they are gone.
7. `game.log`: one `BattleState` enter and one exit per battle, no `ERROR`/`FATAL`.
