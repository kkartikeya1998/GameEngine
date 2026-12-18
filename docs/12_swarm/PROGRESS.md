# Swarm progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Decisions: [DECISIONS.md](../02_refactor/DECISIONS.md) (D118–D126; D118, D121, D124 and D125
accepted 2026-12-18, the others proposed).
Before this: the [actor state plan](../11_actor_state/PROGRESS.md) (M01–M07d), finished.

## Next step

None: W01–W05 are done. Open: how the player gets to fight the Fearow (*Discovered issues*, W05 smoke test), the
owner's call. Taken up by the [group battle plan](../13_group_battle/PROGRESS.md) (D127, D128).

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → WNNa/WNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| W01 | A swarm in content ⚑ | done | 59bfdcb | 2026-12-18 | `SwarmComponent`, `SwarmMemberComponent` (`ecs/npc/SwarmComponent.h`); `"swarm"` (`SwarmDef`); `SceneParser`'s `checkSwarms`, after everything else in the scene is right; `SceneSpawner`'s `joinSwarm`; the template `swarms/flock`, placed nowhere yet. The leaderless rest timer moved to W03. No behaviour change |
| W02 | A led swarm | done | 68c656a | 2026-12-18 | `SwarmSystem` (`update`, `placeOf`, `clampToTerritory`) and the `Swarm` stage before `CreatureAI`; succession (D121); `CreatureAISystem`: called creatures, targets around the focus with spacing, the leader kept to the territory, `WanderAIComponent::giveUpAfter`. Beyond the plan: the focus is kept in the territory, a leader outside it is called back like a member, `allowedTiles` on a swarm's creature is a load error. No shipped scene has a swarm yet, so no change in the game |
| W03 | A leaderless swarm | done | e47a171 | 2026-12-18 | `SwarmComponent::rest`; `SwarmSystem::update` gets the config, `Random` and dt, and moves a leaderless swarm's focus every 6–10 s; `SwarmSystem::tileInTerritory`, taken from `CreatureAISystem` (its leader's targets, same draws). The plan was wrong that all members arrive before the next focus: the rest stays 6–10 s, and members turn in flight. No shipped scene has a swarm yet, so no change in the game |
| W04 | The swarm of viridian_forest ⚑ | done | 197fc6b | 2026-12-18 | `maps/viridian_forest.tmj`: `forest_swarm`; the Spearow lose `wander.allowedTiles`; the Fearow moves from (1.5, 2) to them and leads (D125). Then moved down and right, to (8, 2.75) with `roam` [2, 0.75]: hovering birds were drawn over the top edge. No C++ outside the tests. New: [README.md](README.md). Behaviour change (intended): the birds move as one group and the Fearow is among the Spearow |
| W05 | Landing and taking off together | done | af28536 | 2026-12-18 | `SwarmComponent::mode`, written by `SwarmSystem` (the leader's, or a 1-in-4 roll when a leaderless swarm goes on); `CreatureAISystem`: members ask for it within 0.4 s and roll no more; `LocomotionRules::goalOf`. Beyond the plan: they don't wait for the end of their idle, and a called member lands only once it has arrived. Behaviour change (intended): the birds of viridian_forest land and take off together |

## Discovered issues

| Found in | Issue | Proposed step |
|---|---|---|
| Planning | A wanderer with `allowedTiles` that ends a battle more than 2 tiles outside them never goes back: none of its 8 tries finds an allowed tile, so it stays (`CreatureAISystem::pickNewTarget`) | Fixed for swarm members by W02. After W04 no shipped creature uses `allowedTiles`; fix it if one does |
| Planning | Most 2-tile walks of a wanderer can't finish: at 60 px/s they need 4.3 s and give up after 2 s | Swarm walks get their own limit (D123). Changing it for all wild Pokemon is the owner's call |
| Planning | FORMAT §7 still explained `traversal.modes`, which actor_state M06 removed | fixed in W01 |
| Planning | The `rpg-engine-dev` skill's table still points to `docs/actor_state/`, `docs/refactor/` and the other folders by their names before `78403bb` numbered them, and names actor_state as the active plan. `.claude` isn't in the repository | With W01, if the owner agrees |
| W05 | A member called away while it is landing walks on as it comes down, so it could touch down over water. Possible since W02. No shipped swarm is near water | With the first swarm near water: call the landing off when it is called |
| W05 smoke test | The player can't get to the Fearow: the Spearow ambush one after another (a battle has one opponent), so it is always fought last. A press also needs the player's box within 8 px of the Fearow's small box, at its shadow, while it flies | The owner's call: a change of who ambushes (the map only), or battles with several opponents (a plan of its own, D126) |

## Session log

Newest first. One entry per session.

| Date | Step | What happened |
|---|---|---|
| 2026-12-18 | W05 | Looks good (owner); no `ERROR`/`FATAL` in the log. W05 marked done. Found: the Fearow can only be fought after the Spearow |
| 2026-12-18 | W05 | Landing and taking off together. Tests: LocomotionRules (`goalOf`), SwarmSystem (the leader's mode, the leaderless roll, no mode without a bird that can do both), SwarmMembers (land and take off with the leader, no roll of their own, a walker, over water, called members, leaderless). Debug and Release build; tests and the game not run (the owner's) |
| 2026-12-18 | W04 | Fix: the swarm moved to x 6–10, y 2–3.5, where a hovering Fearow stays inside the map. Tests: ShippedContent (the territory, and that each bird's hover frame at its top edge is inside the map); not run (the owner's) |
| 2026-12-18 | W04 | The game looks good (owner), except that flying birds are drawn over the map's top edge: fixed next. W04 marked done |
| 2026-12-18 | W04 | The swarm of viridian_forest. Tests: ShippedContent (14 entities; the flock test of M07d rewritten: the Fearow leads the four, the territory, everyone starts in it, the arrival from route_1 is out of the Spearow's reach). `import_tiled.py --check` passes. Debug and Release build; tests and the game not run (the owner's) |
| 2026-12-18 | W03 | Tests passed (owner). W03 marked done |
| 2026-12-18 | W03 | A leaderless swarm. Tests: SwarmSystem (the rest and the territory, a territory without a tile's centre, the same seed, no draws for a led or an empty swarm), SwarmMembers (members head for each new focus, the last one alone). Debug and Release build; tests not run (the owner's) |
| 2026-12-18 | W02 | Tests passed (owner). W02 marked done |
| 2026-12-18 | W02 | A led swarm. Tests: the new `SwarmSystemTests.cpp` (suites SwarmSystem and SwarmMembers), SceneParser (`allowedTiles`), SessionSchedule (the stage). Debug and Release build; tests not run (the owner's) |
| 2026-12-18 | W01 | Tests and the game passed (owner), no errors in the log. W01 marked done |
| 2026-12-18 | W01 | A swarm in content. Tests: GameComponents (defaults, distances in world px, each bad value), SceneParser (unknown id, not a wanderer, listed twice, in two swarms, the territory, no follow-up error for a creature that doesn't compile), SceneSpawner (ids in order, placed before or after its creatures, led and leaderless, the focus). Debug and Release build; tests not run (the owner's) |
| 2026-12-18 | Plan | The owner accepted D118, D124 and D125 as recommended and changed D121: the next bird leads. That part moved from W03 to W02 |
| 2026-12-18 | Plan | Read the wander AI, the intents, the battle and scene code; wrote the plan and proposed D118–D126. The tuning was checked in a throwaway simulation (PLAN *The numbers*). No code change |
