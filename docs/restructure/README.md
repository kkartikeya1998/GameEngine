# Restructure

A refactor of the whole repository with no change in behaviour: a uniform folder layout (`engine/`,
`games/pokemon_rpg/`, `games/flappy/`), namespaces, uniform names, one way to register systems, shared abstractions
for patterns that are now written out several times (render passes, type-keyed handlers, lifetime tokens,
subscriptions, `Random`), smaller `GameplayState` and `GameSession`, a headless platform for tests, and reference
documentation for the public APIs.

| File | Contents |
|---|---|
| [ARCHITECTURE.md](ARCHITECTURE.md) | The discussion and the target design, with old and new class diagrams |
| [PLAN.md](PLAN.md) | Steps R01–R20; after R07: R11, R10, R12, R13, R15, R19 (*Scope*; R14 rejected) |
| [PROGRESS.md](PROGRESS.md) | Status, discovered issues, session log |

Status: **running**, on the branch `restructure`. Decisions D71–D77 are accepted ([DECISIONS.md](../refactor/DECISIONS.md)).
Scope (owner, 2026-12-17): no schedule interface (D74), no engine render-pass interface, a smaller `GameplayState` split and no
reference-documentation pass (D75: the comment format only); see *Scope* in the plan.
