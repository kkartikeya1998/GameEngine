# Battle system

Real-time battles in the world: a creature can be fought when the player presses E next to it (choosing from a menu when
several interactions are in reach) or walks into its proximity radius. Combatants show health bars, the player attacks
with the keys 1–4 (one per move slot, Tackle on 1) towards the mouse, and damage comes from stats, move category (physical/special) and types.

| Document | Role |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | The **target** design: layers, content format, components, the `BattleDirector`, events, frame schedule, diagrams, extension points for special attacks |
| [PLAN.md](PLAN.md) | Steps B01–B12: goal, *Do* list and *Done when* of each, the smoke test |
| [PROGRESS.md](PROGRESS.md) | Status of each step, discovered issues, session log, **next step** |
| [DECISIONS.md](../refactor/DECISIONS.md) | D50–D56 (shared log). D56 records the owner's answers |

Related: the whole-game target [ARCHITECTURE.md](../../ARCHITECTURE.md), the content format
[FORMAT.md](../assets/FORMAT.md), and how interactions work today
[interactions.md](../assets/architecture/interactions.md).

## The big picture

```mermaid
flowchart LR
    subgraph start["Starting"]
        E["E in reach"] --> C{"several<br/>candidates?"}
        C -->|yes| M["pick menu<br/>(ChoiceState)"]
        C -->|no| S
        M --> S["interaction script"]
        PX["proximity radius<br/>entered"] --> S
    end
    S -->|"battle step"| BD["BattleDirector<br/>(domain, owned by GameSession)"]
    subgraph fight["Fighting (each fixed step)"]
        IN["key 1–4 → slot, mouse → aim"] --> CMD["BattleCommands:<br/>useMove"]
        AI["BattleAISystem"] --> CMD
        CMD --> DASH["MoveMotionSystem:<br/>dash out / back"]
        DASH -->|"MoveHit buffer"| RES["resolveHits:<br/>DamageCalc → HP"]
    end
    BD --> fight
    RES -->|"CombatantDamaged"| HUD["health bars,<br/>damage numbers"]
    RES -->|"a side at 0 HP"| END["BattleEnded → won / lost / fled<br/>steps of the script"]
```

## What changed

| Step | Commit | What the code gained |
|---|---|---|
| — | — | Nothing yet: the plan was written on 2026-12-15 |
