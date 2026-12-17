# Actor state progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D89–D100, accepted 2026-12-17).
Before this: the [height plan](../height/PROGRESS.md) (H01–H09), finished.

## Next step

M01 (`ActorRules` over today's data).

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → MNNa/MNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| M01 | `ActorRules` over today's data | todo | | | |
| M02 | `ActionComponent` replaces `DashComponent` ⚑ | todo | | | |
| M03a | The intent for move, sprint and jump ⚑ | todo | | | |
| M03b | The intent for attack and interact | todo | | | |
| M04 | The kept attack press ⚑ | todo | | | |
| M05 | Hurt and interruption | later | | | with hit reactions |
| M06 | Locomotion and surfing | later | | | with surfing |
| M07 | Flying | later | | | with flying |

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|

## Session log

Newest first. One entry per session.

| Date | Step | Summary |
|---|---|---|
| 2026-12-17 | — | Plan drafted from the owner's architecture review and accepted as recommended (D89–D100); branch `actor_state` from `height` (`b360fde`) |
