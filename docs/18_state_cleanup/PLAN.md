# State cleanup plan

Status: **in progress** (2026-12-20): SC01 to SC04 are built. Progress and the handover for the next step: [PROGRESS.md](PROGRESS.md). Decisions: D196–D200 in
[DECISIONS.md](../02_refactor/DECISIONS.md). Branch: `state_cleanup`. Commits: `[StateCleanup SCNN] <summary>`. ⚑ marks a public API change of the engine.
The general step rules (definition of done, sizes) are in [docs/02_refactor/PLAN.md](../02_refactor/PLAN.md).
It builds on the [battle state](../16_battle_state/README.md).

## Goal

1. **A state can touch only what it uses,** and its constructor says what that is.
2. **One table says when each system runs:** in exploration, in a battle, under an overlay.
3. **An overlay says itself how much it freezes.**
4. **Who hosts the world and who steers the player are two things:** `GameplayState` hosts, `ExplorationState` or `BattleState` steers.

**Unchanged:** every system and its order, the rules, the content, the keys, what is drawn. What little differs is named at its step.

## What is there today (checked against the source, 2026-12-20)

**What each state uses.** Every state is given the whole `GameContext`: input, assets, states, clock and resources (`EngineServices`), and events, config, random, the manifest and the scenes.

| State | Uses | Is given besides |
|---|---|---|
| `PauseState`, `DialogueState`, `ChoiceState` | Input, states, resources, the UI font's path | Assets, events, config, random, scenes, clock |
| `InventoryState` | The same, assets, `InventoryService` | Events, config, random, scenes, clock |
| `EvolutionState` | Input, states, `config.evolution`, `EvolutionService` | Everything else |
| `BattleState` | Input, states, assets, events, config; of the session `steer`, `cameraView`, `inventory`, `player`, and for its HUD `world` and `battles` | Random, scenes, clock; the session's `tick`, `requestMapChange`, `teachPlayer` and writable `world()` |
| `GameplayState` | Everything but the clock | – |

**When a system runs is said in three places.**

| Place | What it says |
|---|---|
| `SessionSchedule`, `SystemGroup` | 20 systems always, 11 in a battle, 3 outside one (D184) |
| `GameSession::playOutEffects` | A second list, by hand, for a frame under an overlay: `BattleAftermath::endMoves`, `MoveEffect`, `Lifetime`, `FloatingText`, and the one-shots' animation. Nothing while a battle runs |
| `GameplayState::menuOpen_` | Not even that under a menu it opened itself |

So a new effect has to be added twice. EI08, the bouncing items, would be the next one.

**`GameplayState` does two jobs.** It hosts the world (the session, the tick, the drawing, popups, shake, the level-up line, the debug keys), and outside a battle it also has the player's keys and menus.
`BattleState` has those in a battle. Both open Pause and Inventory, each with its own code. Four overlays each load the font at their first draw, with the same code.

## The model

```
 Overlays   Pause · Inventory · Dialogue · Choice · Evolution
            each has its own service and no more, and says how much it freezes
 Control    ExplorationState  or  BattleState: exactly one, right above GameplayState
            keys, menus, the HUD of its mode; steers, never ticks
 Host       GameplayState: owns the session, ticks it, draws the world
 World      GameSession → one schedule: every system, its order, and when it runs
```

### When a system runs (D198)

| Mode | When | What asks for it |
|---|---|---|
| Exploration | No battle runs | `GameSession::tick` |
| Battle | `BattleDirector::isRunning()` | `GameSession::tick` |
| Overlay | No battle runs, and an overlay blocks `GameplayState` without stilling it | `GameSession::tickUnderOverlay` |

| Systems | Exploration | Battle | Overlay |
|---|---|---|---|
| `Lifetime`, `FloatingText`, `MoveEffect` | ✔ | ✔ | ✔ |
| The other 17 of today's World group | ✔ | ✔ | |
| The 11 of the Battle group | | ✔ | |
| `BattleAftermath` | ✔ | | ✔ |
| `InteractionDetect`, `EvolutionCheck` | ✔ | | |
| `OneShotAnimation` (new: `OneShotEffect::animate`) | | | ✔ |

`Animation` plays everyone's clips, so it can't run under an overlay. `OneShotAnimation` is the line of `playOutEffects` that stood in for it.

### Invariants

1. **One ticker.** In a frame `GameplayState` calls `tick` or `tickUnderOverlay`, never both, and nobody else calls either.
2. **The director is the truth, the stack follows it** (D182). Battle or exploration is asked anew at each system (D184), never of the stack.
3. **One state in control** (from SC05), right above `GameplayState`, at the latest when the update it was entered in is over.
4. **What is pushed stays on top.** A loss opens its dialogue in the tick that ends the battle, so the state in control is swapped **where it stands**. A pop would close the dialogue, and a push would land above it.
5. **The order in the table doesn't change.**
6. **The tests that tick a `GameSession` directly go on as they are.**

### The code

```cpp
// state/UiContext.h (SC01). What every screen needs. Built from a GameContext; only references, so cheap to copy.
struct UiContext
{
    engine::InputManager &input;                        // PauseState's Quit asks it to quit
    engine::StateMachine<engine::IGameState> &states;
    engine::ResourceCache &resources;
    const std::filesystem::path &uiFont;                // the manifest's
    engine::FontHandle font() const;                    // the cache loads it once, at the first call
};

// session/PlayerInput.h (SC02). The player's controls until a fixed step used them (D95). GameSession owns it.
class PlayerInput
{
public:
    void steer(const ActorIntentComponent &input);      // as GameSession::steer, which forwards to it
    ActorIntentComponent &pending();                    // for the schedule
};

// session/SessionSchedule.h (SC03), in place of SystemGroup: a set of modes
enum class RunsIn : std::uint8_t { Exploration = 1, Battle = 2, Overlay = 4, World = Exploration | Battle };

s.add(Stage::FixedUpdate, "Lifetime", RunsIn::World | RunsIn::Overlay, ...);

// session/GameSession.h (SC03), in place of playOutEffects
void tickUnderOverlay(const engine::FrameTime &frameTime);

// engine/state/IGameState.h (SC04)
virtual bool stillsBelow() const { return false; }                           // of one that blocks: what it freezes doesn't even play out
virtual void updateBlocked(const FrameTime &, bool stilled) {}               // `stilled`: the answer of the state that blocks

// engine/state/StateMachine.h (SC05). `state` takes the place of `which`, wherever that is in the stack: onExit, then onEnter.
// The states above stay and aren't told. If `which` isn't there when the operation is applied, `state` is dropped, never entered.
void replace(const State *which, std::unique_ptr<State> state);
```

## Steps

Every step leaves Debug and Release building without warnings, and the game playable. The owner runs the tests and the game.

### SC01: Overlays get a small context `[S]`

- `UiContext` and `uiContextOf(const GameContext &)`.
- `PauseState`, `DialogueState` and `ChoiceState` take a `UiContext`. `InventoryState` takes the `AssetDatabase` too, `EvolutionState` the `EvolutionConfig`. Their `StateFactory` functions follow.
- The four copies of the font's loading become `UiContext::font()`. The `fontPath` parameters of the overlays go: nobody passes one. `GameplayState`'s stays, as the tests use it.
- `StateStackPresenter` holds a `UiContext` and the `EvolutionConfig`. Its callbacks outlive the call, so they copy the context, as today.
- Tests: the calls of `StateFactory` in `BattleStateTests` and `StateStackPresenterTests`. New: an overlay that is never drawn loads no font (`ResourceCache` counts its file loads).
- Docs: `game-state-ui.md`.
- No behaviour change.

### SC02: `BattleState` can steer, but not run the world `[S]`

- `PlayerInput`. `GameSession::steer` stays and forwards, as many tests use it. `SessionContext::intent` stays an `ActorIntentComponent &`, now `pending()`. A map change clears its presses, as today.
- `BattleState` takes a `const GameSession &`, the `PlayerInput &` and the `InventoryService &`, and from the `GameContext` only the UI context, assets, events and config.
- `PlayerMenus` (state/): one function that opens what the intent asks for, Pause before Inventory, and says whether it did. Both `GameplayState` and `BattleState` call it.
- Tests: `PlayerInput` alone (the cases of `steer` in `GameSessionTests`: what is held is replaced, presses are kept, the last attack counts). `BattleStateTests` should pass without a change.
- Docs: `game-state-ui.md`, `game-session.md`. The exception "`BattleState` holds a `GameSession &`" (D180) becomes "reads it".
- No behaviour change.

### SC03: One table for when a system runs `[M]`

- `RunsIn` in place of `SystemGroup`, one `add` in place of the three functions, by *When a system runs* above. Each system's check asks the mode: overlay if the context says so, else the director.
- `SessionContext` gets the flag for the overlay, at its end and false by default. `tickUnderOverlay` does nothing while a battle runs, as `playOutEffects` didn't. Else it sets the flag, runs the schedule and clears the flag again, also if
  a system throws. It doesn't apply a pending map change.
- `playOutEffects` goes; `OneShotAnimation` joins the table, which has 35 systems then. `GameplayState::updateBlocked` passes the `FrameTime` on.
- The comment at `VelocityIntegration` is wrong: `FloatingText` places the popups. Say that nothing in the RPG drifts today and that the system is there for what will (D200).
- **What differs:** under a dialogue lifetimes run in fixed steps, as they do without one, no longer by the frame's dt. Over time it is the same. A frame without a fixed step ages nothing.
- Tests. `SessionScheduleTests`: the order, with the new system; the modes of each; under an overlay exactly the five run. `GameSessionTests`: the test of `playOutEffects` with the new call and a `FrameTime` that has fixed steps; new: the
  player's held keys move nobody under an overlay, their presses are still there after it, and a map change that was asked for waits.
- Docs: ARCHITECTURE.md §5.3, `game-session.md`, `game-battle.md`, `game-state-ui.md`; the comments in `FaintEffect.h`, `OneShotEffect.h` and `BattleAftermath.h`; the skill's recipe *Add a system*.

### SC04: An overlay says how much it freezes ⚑ `[S]`

- Engine: `IGameState::stillsBelow()`, and `updateBlocked` gets the answer of the state that blocks. `StateMachine::update` asks it right after `blocksUpdateBelow()`.
- `PauseState` and `InventoryState` answer true. The dialogue, the choice and the evolution keep false.
- `BattleState` answers true in the frame it opens a menu, as it blocks then and the menu isn't on the stack yet.
- `GameplayState::updateBlocked`: the shake runs out either way (D191), and the effects play only if `stilled` is false. `menuOpen_` goes.
- It is a parameter and not a skipped call, because the shake has to run out under a menu too.
- Tests. Engine: the answer reaches every state below, and it is that of the state that blocks, not of one above it that lets updates through. RPG: popups and effects hold under Pause and Inventory, and play under a dialogue.
- Docs: `engine-core.md`, `game-state-ui.md`.
- **What differs:** a menu opened in the one frame between a map change that ended a battle and the end of `BattleState` holds the effects too; before, they played on under it. Flappy doesn't override `updateBlocked`, so it isn't touched.

### SC05: `ExplorationState` ⚑ `[M]`

**Ask the owner before starting:** SC01 to SC04 are worth having without it.

- Engine: `StateMachine::replace(which, state)`.
- `ExplorationState`: the exploration keys and, through `PlayerMenus`, the menus; steers by `PlayerInput`. It lets updates through, but not in a frame in which it opened a menu, and then it stills what is below. It draws nothing: the player's HUD
  is seen in a battle too, so it stays with `GameplayRenderer`.
- `GameplayState::onEnter` pushes it, so it is there after the same update. `followBattle` becomes `followMode`: if the state in control doesn't match `isRunning()`, it is replaced where it stands.
- `GameplayState` keeps the session, the tick, the world's drawing, popups, shake, the level-up line and the debug keys. Those need nearly the whole session, and work in both modes.
- The handover keeps its timing: the state in control is updated before `GameplayState`, so the frame in which the stack is behind has the old mode's keys, as today (D182). No press is lost or used twice.
- **What differs:** Escape in the one frame between a battle's start and its state opens the menu over `[Gameplay, Exploration]`. The battle's HUD then shows only after the menu is closed. The battle waits, as today.
- Tests. Engine: `replace` at the top, in the middle (the one above stays, without `onEnter` or `onExit`), with one that isn't there, after a push in the same update, and dropped by `clear`.
  `BattleStateTests`: the stacks become `{"Gameplay", "Exploration"}`; a loss leaves `{"Gameplay", "Exploration", "Dialogue"}`, **written first**; never two states in control, and one after each of the ways a battle starts and ends.
- Docs: `engine-core.md`, `game-state-ui.md`, `game-battle.md`, `project-overview.md`, ARCHITECTURE.md (the states, §7, §9), `docs/16_battle_state/README.md`, the skill's recipe *Add a state*.

### Order

SC02 needs SC01. SC03 stands alone. SC04 needs SC03 only in that both change `updateBlocked`. SC05 needs SC02 and SC04.

**EI08** (dropped items bounce, [effect improvements](../17_effect_improvements/PLAN.md)) is best built after SC03: its system is then one line, `RunsIn::World | RunsIn::Overlay`. If it is built first, SC03 takes its system over.

## Left alone

| What | Why |
|---|---|
| The systems that look redundant: `VelocityIntegration`, `TouchDetect` beside `ProximityDetect`, the renderer `WaveRenderer` | The owner keeps them (D200) |
| `PlayerIntent`, `ItemPickup` and `Camera` ask about the battle | A small check in each. Splitting them would double the code |
| `Warp`, `TouchDetect` and `ProximityDetect` run in a battle | They go on tracking where the player stands; else one fires at the battle's end |
| `SessionContext` is wide | Only the table sees it: the systems themselves take what they need |

## Risks

- **The dialogue after a loss** (invariant 4) goes wrong first in SC05. Its test comes before the code.
- **The overlay's mode is left on** after an exception or an early return: the world would stand still. SC03 clears it by RAII, as `SystemScheduler` does with `running_`.
- **A system in the wrong mode** shows only in some moment. The test that names every system's modes guards it.
- **References in callbacks** (SC01): a dialogue's `onDone` may run after the presenter's call is over, so it must hold a copy of the `UiContext`, not a reference to one.

## Alternatives considered

| Alternative | Why not |
|---|---|
| Each state owns and runs its own systems | The order inside a fixed step matters across them: `BattleAI` runs between `CreatureAI` and `AIMovement` (D180) |
| A base class for systems | More code, and no problem that it solves. They stay free functions |
| A second scheduler for the overlay | Two lists again, which is what SC03 removes |
| `updateBlocked` isn't called at all under a menu | The shake would stay, and the picture with it (D191) |
| `remove` and `push` for the swap in SC05 | The push lands above a dialogue of the same tick |
| `ExplorationControls`, a plain class in `GameplayState`, in place of a state | Needs no change of the engine, and is the fallback if SC05 turns out too risky. But `GameplayState` still has to ask who is in control |

## Smoke test

Run `build-debug\PokemonRPG.exe`:

1. (Every step) Walk, sprint, jump, talk with E, open and close Pause and the inventory, use a potion. Fight a wild Pokemon; win, lose and flee.
2. (SC01) The text of every screen is there: a dialogue, a choice, Pause, the inventory.
3. (SC02) Attack towards the mouse in all directions. Open both menus in a battle.
4. (SC03) Flee with a move in the air, into the dialogue: it ends, and the numbers rise and fade under it at their usual speed. F7 until an evolution: the popups fade under it.
5. (SC04) The same popups stand still under Pause and go on after it.
6. (SC05) Lose a battle: the dialogue opens and closes, and you can walk. F5 in a battle: the new map, and you can walk. Keys 1–4 outside a battle do nothing.
7. `game.log`: no `ERROR` or `FATAL`. From SC05 on, every `BattleState` enter has an `ExplorationState` exit, and the other way round.
