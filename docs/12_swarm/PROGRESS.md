# Swarm progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D118–D126; D118, D121, D124 and D125
accepted 2026-12-18, the others proposed).
Before this: the [actor state plan](../11_actor_state/PROGRESS.md) (M01–M07d), finished.

## Next step

W01.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → WNNa/WNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| W01 | A swarm in content ⚑ | in progress | | | |
| W02 | A led swarm | todo | | | |
| W03 | A leaderless swarm | todo | | | |
| W04 | The swarm of viridian_forest ⚑ | todo | | | |
| W05 | Landing and taking off together | todo | | | |

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | A wanderer with `allowedTiles` that ends a battle more than 2 tiles outside them never goes back: none of its 8 tries finds an allowed tile, so it stays (`CreatureAISystem::pickNewTarget`) | Fixed for swarm members by W02. After W04 no shipped creature uses `allowedTiles`; fix it if one does |
| Planning | Most 2-tile walks of a wanderer can't finish: at 60 px/s they need 4.3 s and give up after 2 s | Swarm walks get their own limit (D123). Changing it for all wild Pokemon is the owner's call |
| Planning | FORMAT §7 still explains `traversal.modes`, which actor_state M06 removed | W01, which edits that section |
| Planning | The `rpg-engine-dev` skill's table still points to `docs/actor_state/`, `docs/refactor/` and the other folders by their names before `78403bb` numbered them, and names actor_state as the active plan. `.claude` isn't in the repository | With W01, if the owner agrees |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-18 | Plan | The owner accepted D118, D124 and D125 as recommended and changed D121: the next bird leads. That part moved from W03 to W02 |
| 2026-12-18 | Plan | Read the wander AI, the intents, the battle and scene code; wrote the plan and proposed D118–D126. The tuning was checked in a throwaway simulation (PLAN *The numbers*). No code change |
