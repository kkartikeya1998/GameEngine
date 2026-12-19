# Battle state

A battle gets a screen state of its own, `BattleState`, on the stack above `GameplayState`. It doesn't freeze the world: `GameplayState` goes on
running it below. `BattleState` has the player's controls, the menus and the battle's HUD for as long as the battle lasts. Who isn't in the battle
goes on living, but leaves the battle's circle and stays out of it.

| Document | Role |
|---|---|
| [PLAN.md](PLAN.md) | Why, what is there today, the model, steps BS01–BS07, risks, smoke test |
| [PROGRESS.md](PROGRESS.md) | Status of each step, next step, discovered issues, session log |
| [DECISIONS.md](../02_refactor/DECISIONS.md) | D179–D186 (shared log); D179 replaces D146 and part of D50 |

Status: BS01, BS02, BS02b, BS03 and BS04 done, tested and seen; BS05 done, its tests not run yet (2026-12-19).
