# Interactions: scripts, steps and branches

[← Asset docs](../README.md)

## 1. Overview

An interaction script (`interactions/<id>.interaction.json`) is a list of typed steps. The code is split into three
parts, which keeps data and behaviour apart (D31):

| Part | Layer | Keyed by | Classes |
|---|---|---|---|
| **Data**: read and check a step | `pokemon_rpg/content` | the `"type"` string | `TypeRegistry<TBase>`, `StepRegistry`, step structs in `InteractionSteps.h` |
| **Behaviour**: run a step | `pokemon_rpg/domain` | the C++ type (`typeid`) | `StepHandlers`, `StepContext` |
| **Control**: run a script | `pokemon_rpg/domain` | – | `InteractionDirector`, `InteractionFlags`, `IInteractionPresenter` |

A06 moved scripts to one file each. A11 added `take_item` and the branching steps `choice` and `if`. With the branches,
a step can hold step lists, so the director runs a **stack of lists** instead of one index (D46).

## 2. Build structure

- All in the `pokemon_rpg` library. `content/metadata` (parsing) doesn't include `domain`. `domain/interaction` doesn't
  include `state` or UI: it talks to them through the `IInteractionPresenter` port, which `state/StateStackPresenter`
  implements.
- `TypeRegistry` reads through the engine's `JsonReader` and reports through `ValidationContext`.

## 3. Important classes

| Class | Role |
|---|---|
| `TypeRegistry<TBase>` | Generic "type string → parser + validator" table, for steps and item effects. `add<T>` registers a plain type. `addNested<T>` registers a type whose parser and validator receive the registry itself, to read and check nested lists. Unknown types and unread keys are errors |
| `TypeCheck` | A validator's view: reports at `"<list>[i].<field>"` and extends the path into nested lists (`at("then")`). Resolves asset ids through `ValidationContext::require<T>` |
| `StepRegistry` | `TypeRegistry<InteractionStep>` named `{"step", "steps"}`. `withBuiltinSteps()` registers `dialogue`, `animation`, `battle`, `wait`, `grant_item`, `take_item`, and the nested `choice`, `if` and `battle` |
| `InteractionStep` and subtypes | Immutable data, held as `shared_ptr<const InteractionStep>` in a `StepList`. `ChoiceStep` holds one `StepList` per option, `IfStep` holds its one condition (`HasItemCondition` or `BeatenCondition`, a `std::variant`), `thenSteps` and `elseSteps`, and `BattleStep` (nested since battle B06) `won`, `lost` and `fled` |
| `InteractionAssetMetadata` | One script: `repeatable` and `steps`. Stored in the `AssetDatabase` like any other kind |
| `StepHandlers` | `type_index → handler`. A handler returns `Done` or `Running` |
| `StepContext` | What a handler may use: actor, target, inventory, battles (`BattleDirector`, B06), presenter, `done()`, `finishAfter()`, `enter(list)`, `enterOnDone()`, `targetBeaten()`, `onTargetBeaten()` (trainer_battle T07). `InteractionDirector` implements it privately |
| `InteractionDirector` | Runs one script at a time on `InteractionRequested`. Aborts on `MapLoaded`. Marks one-shots completed in `InteractionFlags`, and for a step its target as beaten |
| `InteractionFlags` | What the session remembers by target key: the one-shots completed, and the leaders beaten (D154) |
| `IInteractionPresenter` | The UI port: `showDialogue`, `showChoice` (`startBattle` was removed in battle B06) |
| `StateStackPresenter`, `ChoiceState` | The implementation: pushes a dialogue or choice state onto the engine's state stack |

## 4. Class relationships

```mermaid
classDiagram
    namespace content {
        class TypeRegistry~TBase~ {
            -map~string, Entry~ entries_
            +add~T~(type, parse, validate)
            +addNested~T~(type, parse, validate)
            +parseList(in, key) List
            +validateList(list, check)
        }
        class StepRegistry {
            +withBuiltinSteps()$ StepRegistry
        }
        class InteractionAssetMetadata {
            +bool repeatable
            +StepList steps
        }
        class InteractionStep {
            <<abstract>>
            +string type
        }
        class HasItemCondition {
            +string itemId
            +int quantity
        }
        class BeatenCondition {
            +bool beaten
        }
        class DialogueStep
        class GrantItemStep
        class TakeItemStep
        class WaitStep
        class ChoiceStep {
            +string text
            +vector~Option~ options
        }
        class IfStep {
            +variant condition
            +StepList thenSteps
            +StepList elseSteps
        }
    }
    namespace domain {
        class StepHandlers {
            -unordered_map~type_index, AnyHandler~ handlers_
            +add~TStep~(handler)
            +find(step) const AnyHandler*
        }
        class StepContext {
            <<interface>>
            +actor() EntityID
            +done() DoneFn
            +finishAfter(seconds)
            +enter(steps)
            +enterOnDone() EnterFn
            +targetBeaten() bool
            +onTargetBeaten() BeatenFn
        }
        class InteractionDirector {
            -StepHandlers handlers_
            -vector~Frame~ frames_
            -AssetHandle active_
            -shared_ptr~int~ alive_
            +update(dt)
            +isRunning() bool
        }
        class IInteractionPresenter {
            <<interface>>
            +showDialogue(text, onDone)
            +showChoice(text, labels, onChosen)
        }
        class InteractionFlags {
            +completed(target, id) bool
            +beaten(target) bool
        }
        class InventoryService
    }
    namespace ui {
        class StateStackPresenter
        class ChoiceState
    }

    StepRegistry --|> TypeRegistry~TBase~ : TBase = InteractionStep
    DialogueStep --|> InteractionStep
    GrantItemStep --|> InteractionStep
    TakeItemStep --|> InteractionStep
    WaitStep --|> InteractionStep
    ChoiceStep --|> InteractionStep
    IfStep --|> InteractionStep
    InteractionAssetMetadata "1" o-- "0..*" InteractionStep : shared_ptr const
    ChoiceStep "1" o-- "0..*" InteractionStep : per option, shared_ptr
    IfStep "1" o-- "1..*" InteractionStep : then / else, shared_ptr
    IfStep *-- HasItemCondition : one of the two
    IfStep *-- BeatenCondition : one of the two
    TypeRegistry~TBase~ ..> InteractionStep : creates in parseList

    InteractionDirector ..|> StepContext : private inheritance
    InteractionDirector "1" *-- "1" StepHandlers : value
    InteractionDirector --> IInteractionPresenter : reference
    InteractionDirector --> InteractionFlags : reference
    InteractionDirector --> InventoryService : reference
    InteractionDirector ..> InteractionAssetMetadata : AssetHandle + const StepList*
    StateStackPresenter ..|> IInteractionPresenter
    StateStackPresenter ..> ChoiceState : pushes via StateFactory::MakeChoice
```

## 5. Ownership model

```mermaid
flowchart TD
    GA["GameAssets::registerSections"] -->|"make_shared&lt;const StepRegistry&gt;"| SR["StepRegistry"]
    DBc["AssetDatabase reader + validator closures"] -->|"shared_ptr: shares ownership"| SR
    DB["AssetDatabase"] -->|"ComponentAssetRepository by value"| Meta["InteractionAssetMetadata"]
    Meta -->|"StepList: shared_ptr&lt;const&gt;"| Step["InteractionStep objects"]
    Step -->|"ChoiceStep / IfStep: nested StepList"| Step

    GS["GameSession"] -->|"value member"| Dir["InteractionDirector"]
    GS -->|"value member"| Flags["InteractionFlags"]
    GS -->|"value member"| Inv["InventoryService"]
    Dir -->|"value"| H["StepHandlers"]
    Dir -.->|"const StepList* per Frame: non-owning"| Meta
    Dir -.->|"reference"| Flags
    Dir -.->|"reference"| Inv
    Dir -.->|"reference"| Pres["StateStackPresenter (GameplayState member)"]
    Dir -->|"shared_ptr&lt;int&gt; alive_"| Tok["liveness token"]
    Cb["done() / enterOnDone() callbacks"] -.->|"weak_ptr: non-owning"| Tok
    Pres -->|"push unique_ptr onto the state stack"| CS["ChoiceState / DialogueState (owned by the engine's state stack)"]
    CS -->|"value: std::function onChosen"| Cb
    Cb -.->|"const ChoiceStep&: asset data"| Step
```

- **Steps are shared only while loading.** `StepList` uses `shared_ptr<const InteractionStep>` because metadata is
  copied while the database is built ([InteractionSteps.h:21-24](../../../games/pokemon_rpg/include/pokemon_rpg/content/metadata/InteractionSteps.h#L21-L24)).
  After `finalize()`, the repository is the only owner in practice, and every step is immutable.
- **The director borrows its lists.** `Frame::steps` is a raw `const StepList *`, either the script's own list or a
  branch inside one of its steps. This is safe because the asset database is immutable and outlives every session
  ([InteractionDirector.h:76-81](../../../games/pokemon_rpg/include/pokemon_rpg/domain/interaction/InteractionDirector.h#L76-L81)).
- **Callbacks outlive what they point to**: a `ChoiceState` may still be on the stack when the session ends, or when a
  map change aborts the script. Each callback carries a `weak_ptr` to `alive_` and the `serial_` of its step.
  `stepDone` ignores a callback whose director is gone, whose serial is stale, or that has already been called
  ([InteractionDirector.cpp:159-190](../../../games/pokemon_rpg/src/domain/interaction/InteractionDirector.cpp#L159-L190)).
- **Destruction order**: `GameplayState` declares `presenter_` before `session_`, so the session (and its director,
  which references the presenter) is destroyed first
  ([GameplayState.h:34-37](../../../games/pokemon_rpg/include/pokemon_rpg/state/GameplayState.h#L34-L37)). Inside the director, `subs_` is
  declared last, so the event subscriptions are released before the members they reach.

## 6. Lifecycle

### 6.1 Loading a script (stage 1)

```mermaid
flowchart LR
    F["interaction.json"] --> R["InteractionAssetMetadata::read:<br/>StepRegistry::parseList('steps')"]
    R --> P{"type known?"}
    P -->|"no"| E1["error 'steps[i].type: unknown step type'"]
    P -->|"yes"| Q["entry parser, nested types call<br/>registry.parseList(in, 'then') etc."]
    Q --> FI["JsonReader::finish: unread keys are errors"]
    FI --> V["finalize: validateList → each validator<br/>(item ids exist, 2–4 options, quantity ≥ 1, ...)"]
    V --> OK["immutable StepList in the repository"]
```

A nested error names its full path, for example `steps[0].options[1].steps[0].item`
([TypeRegistry.h:130-158](../../../games/pokemon_rpg/include/pokemon_rpg/content/metadata/TypeRegistry.h#L130-L158)). A copy of the registry
with extra types also reads them inside nested lists, because a nested parser receives the registry that is parsing.

### 6.2 Running a script

```mermaid
flowchart TD
    Req["InteractionRequested (dispatched in PokemonGame::OnFrameEnd)"]
    G1{"a script running?<br/>actor dead?<br/>unknown or empty script?<br/>one-shot already done for targetKey?"}
    Ign["ignored"]
    Start["active_ = script, frames_ = [script.steps @ 0]"]
    Loop{"top frame exhausted?"}
    Pop["pop frame, the one below continues<br/>after the step that entered it"]
    Empty{"frames_ empty?"}
    Step["startStep: ++serial_, handler(step, *this)"]
    W{"waiting?"}
    Wait["wait: done() callback (dialogue, choice, battle)<br/>or update(dt) timer (wait)"]
    Comp["completeStep: ++next, if enter(list) was called,<br/>push Frame{list, 0}"]
    Fin["finished: if !repeatable and targetKey set →<br/>flags.markCompleted(targetKey, id)"]
    Abort["MapLoaded → abort(): frames cleared, ++serial_,<br/>not marked completed"]

    Req --> G1
    G1 -->|"yes"| Ign
    G1 -->|"no"| Start --> Loop
    Loop -->|"yes"| Pop --> Empty
    Loop -->|"no"| Step --> W
    Empty -->|"no"| Loop
    Empty -->|"yes"| Fin
    W -->|"no (Done)"| Comp --> Loop
    W -->|"yes (Running)"| Wait --> Comp
    Wait -.->|"map change"| Abort
```

- **`if`** decides at once: its handler calls `ctx.enter(thenSteps or elseSteps)` and returns `Done`. **`choice`**
  waits: it calls `presenter.showChoice(..., onChosen)`, and `onChosen(index)` calls the `EnterFn` from
  `enterOnDone()`, which enters the option's list and finishes the step
  ([StepHandlers.cpp:50-73](../../../games/pokemon_rpg/src/domain/interaction/StepHandlers.cpp#L50-L73)).
- **No recursion**: a `done()` that fires inside its own handler (the battle stub) only clears `waiting_`, and the
  `runSteps` loop already on the stack moves on (`inRunSteps_`)
  ([InteractionDirector.cpp:82-111](../../../games/pokemon_rpg/src/domain/interaction/InteractionDirector.cpp#L82-L111)).
- **Timers use gameplay time**: `update(dt)` runs in the session's Update stage, so a `wait` doesn't advance while an
  overlay freezes the session.
- **Completion** is per `(targetKey, interactionId)`, and a script that branched still counts as completed. Requests
  without a `targetKey` (not placed by a scene) are never tracked.
- **Beaten** is per `targetKey` alone (trainer_battle T07, D154). The `battle` handler takes a callback from
  `onTargetBeaten()` as it begins, and calls it on `Won` against a team before it enters the `won` list. Like `done()` it is
  guarded by the token and the serial, so it does nothing after an abort. A script's end doesn't matter: the mark is there at once.

## 7. Other architectural considerations

- **Adding a step type** never changes `InteractionDirector`: one struct, one parser and validator, and one handler
  ([FORMAT.md §8.4](../FORMAT.md#84-add-a-new-step-type-in-c)). A step that shows UI adds a method to
  `IInteractionPresenter`. A11 did that for `showChoice`, which changed a public interface (⚑ in PROGRESS).
- **Step types without a handler** are skipped with one warning per type, not treated as errors. So a registry can know
  a type the runtime doesn't run yet.
- **Ports and adapters**: the director knows only `IInteractionPresenter`. Tests substitute `TestPresenter`, which
  records the choices.
- **`InventoryService::take`** is all or nothing (error `NotEnough`). `take_item` logs a refusal and goes on. Trades
  stay correct because the script guards them with `if` + `hasItem`, not because `take_item` stops.
- **Observed risk (PROGRESS, A10)**: the player can still move while a script runs without an overlay (`wait`, the
  battle stub).

## 8. Source references

| What | Where |
|---|---|
| `TypeRegistry`, `TypeCheck` | [TypeRegistry.h](../../../games/pokemon_rpg/include/pokemon_rpg/content/metadata/TypeRegistry.h) |
| Step structs | [InteractionSteps.h](../../../games/pokemon_rpg/include/pokemon_rpg/content/metadata/InteractionSteps.h) |
| Built-in step parsers (`choice` at 103, `if` at 132) | [StepRegistry.cpp](../../../games/pokemon_rpg/src/content/metadata/StepRegistry.cpp#L103) |
| Handlers, `StepContext` | [StepHandlers.h](../../../games/pokemon_rpg/include/pokemon_rpg/domain/interaction/StepHandlers.h), [StepHandlers.cpp](../../../games/pokemon_rpg/src/domain/interaction/StepHandlers.cpp) |
| Director | [InteractionDirector.h:22-125](../../../games/pokemon_rpg/include/pokemon_rpg/domain/interaction/InteractionDirector.h#L22-L125), [InteractionDirector.cpp](../../../games/pokemon_rpg/src/domain/interaction/InteractionDirector.cpp) |
| Presenter port | [IInteractionPresenter.h](../../../games/pokemon_rpg/include/pokemon_rpg/domain/interaction/IInteractionPresenter.h) |
| Choice UI | [ChoiceState.h](../../../games/pokemon_rpg/include/pokemon_rpg/state/ChoiceState.h), [StateStackPresenter.cpp:12-15](../../../games/pokemon_rpg/src/state/StateStackPresenter.cpp#L12-L15) |
| Registration in the database | [GameAssets.cpp:12-36](../../../games/pokemon_rpg/src/content/GameAssets.cpp#L12-L36) |

## 9. Unknowns and limitations

- `ItemEffectRegistry` and the item `interaction` effect (an item starting a script) use the same machinery. They aren't
  traced here.
- The `battle` and `animation` steps are stubs: their handlers log and finish.
- How `DialogueState` is created isn't described. It follows the same presenter → `StateFactory` → state stack path
  as `ChoiceState`.
