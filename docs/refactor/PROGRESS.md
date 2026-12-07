# Refactor progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Target: [ARCHITECTURE.md](../../ARCHITECTURE.md) · Decisions: [DECISIONS.md](DECISIONS.md)

## Next step

**S01: Engine test harness.** No blockers.

## Status

Legend: `todo` · `in progress` · `done` · `blocked (reason)` · `split → SNNa/SNNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| S01 | Engine test harness | todo | | | |
| S02 | Game library + game tests | todo | | | |
| S03 | Hardening: nodiscard, hangs, JSON UB | todo | | | |
| S04 | InventoryService ⚑ | todo | | | D1 (Proposed) |
| S05 | GameConfig + Random | todo | | | D2 accepted: 16:9, 1024×576 |
| S06 | FrameTime + fixed step ⚑ | todo | | | D4 |
| S07 | Application owns game, hooks, shutdown ⚑ | todo | | | D5, D9 |
| S08 | SystemScheduler | todo | | | |
| S09 | EventBus | todo | | | |
| S10 | GameSession | todo | | | L |
| S11 | Session schedule + fixed step | todo | | | |
| S12 | Events → EventBus ⚑ | todo | | | |
| S13 | Map change flow | todo | | | |
| S14 | Interaction port + director | todo | | | |
| S15 | Navigation port + Traversal | todo | | | |
| S16 | MapParser / MapSpawner | todo | | | L |
| S17 | check_layers + header diet | todo | | | |
| S18 | Asset validation phase | todo | | | |
| S19 | AssetHandle + link phase | todo | | | L |
| S20 | Manifest + asset resolver ⚑ | todo | | | D10 |
| S21 | Interaction steps as types | todo | | | D6 accepted: once by default, `repeatable` opt-in |
| S22 | Item effects registry | todo | | | |
| S23 | ResourceCache | todo | | | |
| S24 | Engine render value types ⚑ | todo | | | L |
| S25 | Event-driven input ⚑ | todo | | | |
| S26 | Sort keys + culling | todo | | | |
| S27 | ECS API cleanup | todo | | | |
| S28 | Sparse-set storage | todo | | | L |
| S29 | Spatial index | todo | | | |
| S30 | Docs refresh + cleanup | todo | | | |

## Discovered issues (not yet assigned to a step)

Add anything you find that is out of scope for the current step. Assign it to a step, or create one, when you plan.

| Found in | Issue | Proposed step |
|---|---|---|
| analysis | `drawDebugRect` draws 2 of 4 rings (`SFMLRenderer.cpp` loop bound) | S24 |
| analysis | Overlays `LOG_INFO` every frame in `Update`/`Render` | S03 (downgrade to TRACE) |
| analysis | `Wait` steps count time while paused (`GameClock::TotalTime`) | S21 (use session time) |
| analysis | `steam_caves.json` references archetypes/tiles not in loaded metadata | S20 (manifest decides) |
| analysis | Existing skills are named `SKILLS.md` and are not loaded by Claude Code (must be `SKILL.md`) | owner |
| setup | `/assets/` is gitignored, so tests must not depend on it. Use `tests/game/fixtures/`. `assets/manifest.json` (S20) will be untracked unless the rule changes | S02, S20 |
| setup | `.claude/` is gitignored, so the `rpg-engine-dev` skill exists only on this machine | owner |

## Session log

Newest first. One entry per session.

```
### YYYY-MM-DD — SNN <title> — <done | partial | split>
- Changed: <files/areas, 1–3 bullets>
- Behaviour change: <none | describe>
- Tests: <added/changed>
- Follow-ups: <items added to "Discovered issues" or next step notes>
```

<!-- entries go below this line -->

### 2026-12-07 — Planning — done
- Changed: rewrote `ARCHITECTURE.md` as the target architecture. Added `docs/refactor/{PLAN,PROGRESS,DECISIONS}.md` and the
  `rpg-engine-dev` skill (`.claude/skills/`, local only).
- Decisions: D2 accepted (16:9, 1024×576), D6 accepted (once by default, `repeatable` opt-in). The rest are Proposed.
- Baseline: `build-debug` and `build-release` build cleanly at `8c8e9d2`, and the boundary check passes. No tests exist yet.
- Follow-ups: start S01.
