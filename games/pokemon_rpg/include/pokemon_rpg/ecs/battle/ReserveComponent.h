#pragma once

namespace pokemon_rpg
{
// An opponent of the running battle that hasn't joined yet (D137). It isn't a
// combatant: it can't be hit and can't use a move. BattleAISystem keeps it
// circling farther out than the fight. Runtime only: added and removed only by
// BattleDirector.
struct ReserveComponent {};

} // namespace pokemon_rpg
