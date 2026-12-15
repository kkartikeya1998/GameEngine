# Experience and evolution progress

Shared state across sessions. **Read this first** in every session, and **update it last**.
Plan: [PLAN.md](PLAN.md) · Target: [ARCHITECTURE.md](ARCHITECTURE.md) ·
Decisions: [DECISIONS.md](../refactor/DECISIONS.md) (D64 onwards), shared with the refactor, asset and battle plans.
Before this: the [battle plan](../battle/PROGRESS.md) (B01–B12), finished.

## Next step

**E01: The starters' art: forms from the importer.** Needs D70 Q4 (the stray `AnimData.xml`) from the owner; E02 needs
Q1, E03 Q2, E09 Q3.
**The owner runs the tests**: see *How to use this plan* in the plan.

## Status

Legend: `todo` · `in progress` · `done, tests pending` · `done` · `blocked (reason)` · `split → ENNa/ENNb`

| Step | Title | Status | Commit | Date | Notes |
|---|---|---|---|---|---|
| E01 | The starters' art: forms from the importer ⚑ | todo | | | |
| E02 | The player is a starter | todo | | | |
| E03 | Species: growth, yield, evolution; the curves ⚑ | todo | | | |
| E04 | `HealthService`: one writer of HP | todo | | | |
| E05 | Experience and levels | todo | | | |
| E06 | The player HUD | todo | | | |
| E07 | Sprite flash (engine) ⚑ | todo | | | |
| E08 | Evolution: the domain ⚑ | todo | | | |
| E09 | Evolution: the screen | todo | | | |
| E10 | Content, and the docs refresh | todo | | | |

## Discovered issues (not yet assigned to a step)

| Found in | Issue | Proposed step |
|---|---|---|
| planning | A defeated wild Pokemon is destroyed, and only re-entering its scene brings it back, so the shipped maps have two Pokemon to level on. Real evolution levels (16, 32/36) are out of reach without many more wild Pokemon (D70 Q2) | E10 |
| planning | An evolved form's collider may be larger than the old one and overlap a wall where it stands. `MovementSystem` then blocks moves into the wall only; check that the player can still walk out | E08 |
| planning | `BattleEnded` is published after a defeated wild opponent is destroyed, so its data is gone; `ProgressionService` records it at `BattleStarted` instead of changing the director | E05 (by design) |

## Session log

Newest first. One entry per session.

```
### YYYY-MM-DD — ENN <title> — <done | done, tests pending | partial | split>
- Changed: <files/areas, 1–3 bullets>
- Behaviour change: <none | describe>
- Tests: <command, new test names>
- Not verified: <what and why>
- Next: <step>
```

### 2026-12-16 — planning — done
- Changed: `docs/exp_evo/` (README, ARCHITECTURE, PLAN, PROGRESS); D64–D70 in DECISIONS.md; the `rpg-engine-dev`
  skill points at this plan.
- Behaviour change: none.
- Tests: none (docs only).
- Not verified: nothing built; the plan was checked against the code (BattleDirector::finish, PlayerCarryOver,
  SessionContent, SpawnContext::add replacing, SFMLRenderer::drawSprite).
- Next: E01, after the owner answers D70.
