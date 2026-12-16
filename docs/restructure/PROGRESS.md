# Restructure progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Target: [ARCHITECTURE.md](ARCHITECTURE.md) ·
Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D71 onwards).
Before this: the [experience and evolution plan](../exp_evo/PROGRESS.md) (E01–E10), finished.

## Next step

**R01** (Repo hygiene), on the branch `restructure`. **The owner runs the tests**: see *How to use this plan* in the plan.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → RNNa/RNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| R01 | Repo hygiene | todo | | | |
| R02 | Engine owns its tests | todo | | | |
| R03 | The RPG becomes `games/pokemon_rpg` ⚑ | todo | | | split a/b |
| R04 | Flappy becomes `games/flappy` | todo | | | |
| R05 | Namespaces ⚑ | todo | | | split a/b |
| R06 | Names ⚑ | todo | | | skipped if D73 is declined |
| R07 | Headers: bodies out, events split | todo | | | |
| R08 | `engine::System` concept ⚑ | todo | | | |
| R09 | The schedules use descriptors | todo | | | |
| R10 | `TypeDispatcher` | todo | | | |
| R11 | `LifetimeToken`, `SubscriptionSet`, `engine::Random` | todo | | | |
| R12 | Render passes | todo | | | split a/b |
| R13 | `GameplayState` split | todo | | | |
| R14 | `GameSession` composition ⚑ | todo | | | |
| R15 | Headless platform ⚑ | todo | | | |
| R16 | The comment standard | todo | | | |
| R17 | Engine reference | todo | | | split a/b |
| R18 | `pokemon_rpg` reference | todo | | | split a–d |
| R19 | Flappy reference, narrative docs | todo | | | |
| R20 | Close-out | todo | | | |

## Discovered issues (not yet assigned to a step)

| Found in | Issue | Proposed step |
|---|---|---|
| planning | Both games define a global `class Random` (`include/game/core/Random.h`, `include/flappy/core/Random.h`). It is safe only because they never link into one binary | R05 (namespaces), R11 (merged) |
| planning | Conditions inside kernels that could be `shouldRun` (battle-only systems, Flappy's alive checks) | after R09, one per system |

## Session log

| Date | Step | Summary |
|---|---|---|
| 2026-12-16 | — | Draft plan written (README, ARCHITECTURE, PLAN, PROGRESS), D71–D77 added as Open. Nothing built or changed in code |
| 2026-12-16 | — | The owner accepted the recommended answers of D71–D77 (D7 superseded by D73). Branch `restructure` from `main` |
